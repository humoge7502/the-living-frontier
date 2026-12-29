#include "LFSettlementRegistry.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LFChatRelay.h"
#include "LFBackendConfig.h"
#include "LFNakamaClient.h"
#include "LFStructure.h"
#include "LFPersistenceComponent.h"
#include "LFWorldEventDirector.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

ALFSettlementRegistry::ALFSettlementRegistry()
{
	PrimaryActorTick.bCanEverTick = false;

	// Server-only authority record. It is not replicated: clients learn ownership from the
	// replicated ALFStructure actors they already receive, so replicating this too would send
	// the same information twice.
	bReplicates = false;
}

int32 ALFSettlementRegistry::FindSettlementAt(const FVector& Site) const
{
	int32 BestIndex = INDEX_NONE;
	float BestDistSq = TNumericLimits<float>::Max();

	for (int32 i = 0; i < Settlements.Num(); ++i)
	{
		// A settlement anchored far above the site cannot claim it. The old 2D-only test let a
		// legacy/probe structure at Z ~10,570 reserve building ground at Z ~298 inside its radius
		// (the packaged -lfautotest build self-check was refused by such a settlement). Keep the
		// 2D footprint within a generous vertical band so ledges above an anchor still count.
		if (FMath::Abs(Settlements[i].Anchor.Z - Site.Z) > SettlementVerticalToleranceCm)
		{
			continue;
		}
		// 2D distance: a structure on a ledge above the anchor is still inside the settlement,
		// and vertical offset would otherwise make territory edges behave unpredictably on slopes.
		const float DistSq = FVector::DistSquared2D(Settlements[i].Anchor, Site);
		const float RadiusSq = SettlementRadiusCm * SettlementRadiusCm;
		if (DistSq <= RadiusSq && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestIndex = i;
		}
	}
	return BestIndex;
}

FString ALFSettlementRegistry::GetFounderAt(const FVector& Site) const
{
	const int32 Index = FindSettlementAt(Site);
	return Index == INDEX_NONE ? FString() : Settlements[Index].FounderName;
}

FString ALFSettlementRegistry::GetOwnerIdAt(const FVector& Site) const
{
	const int32 Index = FindSettlementAt(Site);
	return Index == INDEX_NONE ? FString() : Settlements[Index].OwnerId;
}

bool ALFSettlementRegistry::CanBuildAt(const FVector& Site, const FString& BuilderOwnerId, FString& OutSettlementId) const
{
	OutSettlementId.Reset();

	const int32 Index = FindSettlementAt(Site);
	if (Index == INDEX_NONE)
	{
		// Unclaimed ground: anyone may found a settlement here.
		return true;
	}

	const FLFSettlement& Existing = Settlements[Index];
	OutSettlementId = Existing.SettlementId;

	// Inside an existing settlement only the founder may extend it. This is the anti-griefing
	// rule: before the registry existed, anybody could build inside another player's base.
	// A shared-permission model (orgs, invited members) is deliberately not faked here.
	//
	// Compared on the stable owner id, not the display name (KI-026). An empty id can never
	// match, so a pawn whose identity has not resolved yet is refused rather than being
	// mistaken for the owner.
	if (BuilderOwnerId.IsEmpty())
	{
		return false;
	}
	return Existing.OwnerId.Equals(BuilderOwnerId, ESearchCase::CaseSensitive);
}

void ALFSettlementRegistry::RegisterStructure(ALFStructure* Structure, const FString& BuilderOwnerId, const FString& BuilderDisplayName)
{
	if (!HasAuthority() || !Structure)
	{
		return;
	}

	// A settlement with no owner id would be unclaimable and could never be extended, so refuse
	// to create one rather than writing a record nobody can own.
	if (BuilderOwnerId.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("LF Settlement: refusing to register a structure for an empty owner id."));
		return;
	}

	const FVector Site = Structure->GetActorLocation();
	const int32 Index = FindSettlementAt(Site);

	if (Index != INDEX_NONE)
	{
		// CanBuildAt has already enforced that the builder is the founder, so joining is safe.
		++Settlements[Index].StructureCount;
		RequestWorldSave();
		return;
	}

	FLFSettlement NewSettlement;
	// Deterministic id from the anchor rather than a GUID: two servers replaying the same
	// building sequence derive the same identity, which keeps later persistence debuggable.
	NewSettlement.SettlementId = FString::Printf(TEXT("settlement_%d_%d"),
		FMath::RoundToInt(Site.X / 100.f), FMath::RoundToInt(Site.Y / 100.f));
	NewSettlement.Anchor = Site;
	NewSettlement.OwnerId = BuilderOwnerId;
	NewSettlement.FounderName = BuilderDisplayName;
	NewSettlement.StructureCount = 1;
	Settlements.Add(NewSettlement);

	UE_LOG(LogTemp, Log, TEXT("LF Settlement: '%s' founded by '%s' at %s."),
		*NewSettlement.SettlementId, *BuilderDisplayName, *Site.ToCompactString());
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->AnnounceSystem(FString::Printf(TEXT("%s founded a new settlement in the Basin."), *BuilderDisplayName));
	}

	RequestWorldSave();
}

void ALFSettlementRegistry::UnregisterStructure(const FVector& Site)
{
	if (!HasAuthority())
	{
		return;
	}

	const int32 Index = FindSettlementAt(Site);
	if (Index == INDEX_NONE)
	{
		// Nothing recorded here, which is the normal case for a structure built outside any
		// settlement. Still request a save: the actor is gone either way, so the world document
		// must be rewritten or the next load resurrects it.
		RequestWorldSave();
		return;
	}

	// Floor at zero rather than going negative: a restore that failed to re-register (or a
	// mismatch between this and an older world document) must not leave a settlement claiming
	// it contains minus one building.
	Settlements[Index].StructureCount = FMath::Max(0, Settlements[Index].StructureCount - 1);

	UE_LOG(LogTemp, Log, TEXT("LF Settlement: '%s' now holds %d structure(s)."),
		*Settlements[Index].SettlementId, Settlements[Index].StructureCount);

	RequestWorldSave();
}

void ALFSettlementRegistry::RequestWorldSave()
{
	// A save per placement would mean one storage write per keystroke of gameplay. Debouncing
	// collapses a burst of building into a single write, which matters because every save
	// rewrites the whole document under a compare-and-swap that a second concurrent writer loses.
	if (!HasAuthority() || !GetWorld() || bRestoringWorld)
	{
		return;
	}
	if (!bWorldLoaded)
	{
		// The world document is still in flight. The registry is spawned lazily and its
		// auth+load can finish after the first build (observed 2026-12-27: self-check build at
		// 8.4s, world load at 11.1s). A debounced SaveWorld would fire while !bWorldLoaded and
		// return without writing, losing this change; remember it and re-issue after the load.
		bSaveRequestedBeforeLoad = true;
		return;
	}
	GetWorld()->GetTimerManager().SetTimer(SaveDebounceTimer, this,
		&ALFSettlementRegistry::SaveWorld, SaveDebounceSeconds, false);
}

ALFSettlementRegistry* ALFSettlementRegistry::GetOrCreate(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	// One registry per world. Spawning a second would silently split the territory map in two,
	// so an existing instance always wins.
	for (TActorIterator<ALFSettlementRegistry> It(World); It; ++It)
	{
		return *It;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ALFSettlementRegistry>(
		ALFSettlementRegistry::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void ALFSettlementRegistry::BeginPlay()
{
	Super::BeginPlay();
	LoadWorld();
}

void ALFSettlementRegistry::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Clean shutdown (closing the window, Quit to desktop) used to lose any world change still
	// sitting in the 2 s debounce: the debounced SaveWorld never ran. Flush it here, best effort
	// (the RPC is asynchronous; a hard kill still cannot be caught, which is what the debounce is
	// for in the first place).
	if (HasAuthority() && bWorldLoaded && NakamaClient && GetWorld())
	{
		const bool bPendingDebounce = GetWorld()->GetTimerManager().IsTimerActive(SaveDebounceTimer);
		if (bPendingDebounce || bSaveRequestedBeforeLoad)
		{
			bSaveRequestedBeforeLoad = false;
			UE_LOG(LogTemp, Log, TEXT("LF World: EndPlay flush of a pending world save."));
			SaveWorld();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ALFSettlementRegistry::LoadWorld()
{
	// Clients never hold world authority, so they never read or write the world document.
	if (!HasAuthority())
	{
		return;
	}

	// Guard against a second load: re-authenticating would orphan the in-flight callback and
	// could apply the same structures twice, which the deterministic ids would not dedupe.
	if (bWorldLoaded || NakamaClient)
	{
		return;
	}

	const ULFBackendConfig* Config = GetDefault<ULFBackendConfig>();
	if (!Config || !Config->bEnablePersistence)
	{
		// Persistence off: the world behaves exactly as it did before this existed - in memory.
		return;
	}

	const FString BaseUrl = Config->BuildBaseUrl();
	if (BaseUrl.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("LF World: persistence misconfigured, world will not persist."));
		return;
	}

	if (!NakamaClient)
	{
		NakamaClient = NewObject<ULFNakamaClient>(this);
	}
	NakamaClient->Configure(BaseUrl, Config->NakamaServerKey);

	// A stable, server-owned identity for the world document. Each distinct server identity gets
	// its own account, which is what lets the backend store the world under the nil user id
	// without every player's save colliding on it.
	const FString WorldEmail = ULFPersistenceComponent::MakeAccountEmail(
		TEXT("world_main"), Config->DevEmailDomain);

	NakamaClient->AuthenticateAndConnect(WorldEmail, Config->DevPassword,
		FLFNakamaAuthDone::CreateUObject(this, &ALFSettlementRegistry::HandleAuthResult));
}

void ALFSettlementRegistry::HandleAuthResult(bool bSuccess, const FString& Error)
{
	if (!bSuccess)
	{
		// Not fatal: the game keeps running with an in-memory world, exactly as before.
		UE_LOG(LogTemp, Warning, TEXT("LF World: backend offline (%s); structures will not persist."), *Error);
		return;
	}

	NakamaClient->CallRpc(TEXT("lf_load_world"), TEXT("{}"),
		FLFNakamaRpcDone::CreateUObject(this, &ALFSettlementRegistry::HandleWorldLoaded));
}

void ALFSettlementRegistry::HandleWorldLoaded(bool bTransportOk, const FString& JsonPayload)
{
	if (!bTransportOk)
	{
		// Do NOT mark loaded: saving now would write an empty world over a real one.
		UE_LOG(LogTemp, Warning, TEXT("LF World: load failed; saving disabled to protect the stored world."));
		return;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonPayload);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("LF World: malformed load response; saving disabled."));
		return;
	}

	if (Root->HasField(TEXT("seq")))
	{
		WorldSaveSeq = FMath::Max(0, static_cast<int32>(Root->GetNumberField(TEXT("seq"))));
	}

	// Persisted world-event scheduler snapshot: a running Bloom / Salvage Rush resumes with its
	// remaining time, otherwise the countdown to the next event and its type continue from the
	// saved values. Older documents have no worldEvent field and keep the director's defaults.
	if (ALFWorldEventDirector* Events = ALFWorldEventDirector::Find(GetWorld()))
	{
		const TSharedPtr<FJsonObject>* EventObject = nullptr;
		if (Root->TryGetObjectField(TEXT("worldEvent"), EventObject) && EventObject && EventObject->IsValid())
		{
			FString EventKind = TEXT("none");
			double Remaining = 0.0;
			double NextIn = 0.0;
			bool bNextIsSalvage = false;
			(*EventObject)->TryGetStringField(TEXT("kind"), EventKind);
			(*EventObject)->TryGetNumberField(TEXT("remaining"), Remaining);
			(*EventObject)->TryGetNumberField(TEXT("nextIn"), NextIn);
			(*EventObject)->TryGetBoolField(TEXT("nextIsSalvage"), bNextIsSalvage);
			Events->RestorePersistentState(EventKind, static_cast<float>(Remaining), static_cast<float>(NextIn), bNextIsSalvage);
		}
	}

	// Settlements are stored as their own records (KI-020): an emptied settlement keeps its
	// claimed ground across a restart, and the anchor/id does not depend on the order in which
	// structures happen to be restored. They are read BEFORE the structures so each rebuilt
	// structure joins its stored settlement (RegisterStructure increments its count) instead of
	// founding a new one. Older documents have no settlements array: the structures loop below
	// then derives settlements from structure order exactly as before.
	const TArray<TSharedPtr<FJsonValue>>* StoredSettlements = nullptr;
	if (Root->TryGetArrayField(TEXT("settlements"), StoredSettlements) && StoredSettlements)
	{
		TSet<FString> SeenSettlementIds;
		for (const TSharedPtr<FJsonValue>& Entry : *StoredSettlements)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Entry.IsValid() || !Entry->TryGetObject(Object) || !Object)
			{
				continue;
			}
			const TSharedPtr<FJsonObject>& Obj = *Object;
			FLFSettlement Record;
			Record.SettlementId = Obj->GetStringField(TEXT("id"));
			Record.OwnerId = Obj->GetStringField(TEXT("ownerId"));
			Record.FounderName = Obj->GetStringField(TEXT("founderName"));
			const TSharedPtr<FJsonObject>* AnchorObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("anchor"), AnchorObj) && AnchorObj)
			{
				Record.Anchor.X = (*AnchorObj)->GetNumberField(TEXT("x"));
				Record.Anchor.Y = (*AnchorObj)->GetNumberField(TEXT("y"));
				Record.Anchor.Z = (*AnchorObj)->GetNumberField(TEXT("z"));
			}
			// Same rules as a structure: no id or owner id would be unclaimable debris. Merge
			// rather than reset: a settlement founded by a structure built before the document
			// arrived (see RequestWorldSave) must not be discarded by the load.
			if (Record.SettlementId.IsEmpty() || Record.OwnerId.IsEmpty()
				|| SeenSettlementIds.Contains(Record.SettlementId)
				|| Settlements.ContainsByPredicate([&Record](const FLFSettlement& Existing)
					{ return Existing.SettlementId == Record.SettlementId; }))
			{
				continue;
			}
			SeenSettlementIds.Add(Record.SettlementId);
			Record.StructureCount = 0;
			Settlements.Add(Record);
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Structures = nullptr;
	if (Root->TryGetArrayField(TEXT("structures"), Structures) && Structures)
	{
		// Suppress saves for the duration: RegisterStructure is how a rebuilt building rejoins
		// its settlement, and it requests a save. Without this, loading the world would
		// immediately write it back - and a partial or failed load would persist a truncated
		// world over a good one.
		bRestoringWorld = true;
		// Duplicate ids in the document are corruption from an earlier session: the developer
		// self-check builds a probe structure at a fixed site on every harness run and that
		// record was appended again and again (59 copies of struct_82_57_300 by 2026-12-27).
		// Rebuilding every copy piled overlapping structures around the PlayerStart until it
		// was fully encroached and ChoosePlayerStart returned null - no client could spawn.
		// Ids are the identity of a structure, so restore each id at most once; the next save
		// then writes the deduplicated set. Counted so the self-heal is visible in the log.
		TSet<FString> SeenRecordIds;
		int32 SkippedDuplicateRecords = 0;
		for (const TSharedPtr<FJsonValue>& Entry : *Structures)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Entry.IsValid() || !Entry->TryGetObject(Object) || !Object)
			{
				continue;
			}
			const TSharedPtr<FJsonObject>& Obj = *Object;

			FLFNakamaStructure Record;
			Record.Id = Obj->GetStringField(TEXT("id"));
			Record.OwnerId = Obj->GetStringField(TEXT("ownerId"));
			Record.FounderName = Obj->GetStringField(TEXT("founderName"));
			Record.Yaw = Obj->GetNumberField(TEXT("yaw"));

			const TSharedPtr<FJsonObject>* Pos = nullptr;
			if (Obj->TryGetObjectField(TEXT("position"), Pos) && Pos)
			{
				Record.Position.X = (*Pos)->GetNumberField(TEXT("x"));
				Record.Position.Y = (*Pos)->GetNumberField(TEXT("y"));
				Record.Position.Z = (*Pos)->GetNumberField(TEXT("z"));
			}

			// An empty owner id would produce a building nobody can extend or defend, and the
			// backend already refuses to store one - so skip rather than restore debris.
			if (Record.Id.IsEmpty() || Record.OwnerId.IsEmpty())
			{
				continue;
			}
			if (SeenRecordIds.Contains(Record.Id))
			{
				++SkippedDuplicateRecords;
				continue;
			}
			SeenRecordIds.Add(Record.Id);
			RestoreStructure(Record);
		}
		if (SkippedDuplicateRecords > 0)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("LF World: skipped %d duplicate structure record(s) by id while restoring; the next save writes the deduplicated set."),
				SkippedDuplicateRecords);
		}
		// Cleared even if the loop skipped every record: leaving it set would permanently
		// suppress saving, so the world would silently stop persisting after the first load.
		bRestoringWorld = false;
	}

	bWorldLoaded = true;
	UE_LOG(LogTemp, Log, TEXT("LF World: restored %d structure(s) and %d settlement(s) from the world document (seq %d)."),
		RestoredStructureCount, Settlements.Num(), WorldSaveSeq);

	if (bSaveRequestedBeforeLoad)
	{
		// Something was built/changed while the document was still in flight; write it now.
		bSaveRequestedBeforeLoad = false;
		RequestWorldSave();
	}
}

void ALFSettlementRegistry::RestoreStructure(const FLFNakamaStructure& Record)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALFStructure* Restored = World->SpawnActor<ALFStructure>(
		ALFStructure::StaticClass(), Record.Position, FRotator(0.f, Record.Yaw, 0.f), Params);
	if (!Restored)
	{
		return;
	}

	// SpawnActor adds the class default's root offset (the hut's mesh is lifted half its height)
	// to the requested site, but a saved record is an actor location already: without pinning it
	// back, every restart lifted each restored structure another 150 cm (seen in the world
	// document: a building's recorded z drifting upward across restores, and a beacon would land
	// 150 cm above where it was built). Setting the absolute position after spawn is the fix.
	Restored->SetActorLocation(Record.Position);

	// Restore, do not re-run the build transaction: the structure was already paid for in an
	// earlier session, and there is no builder pawn here to charge.
	Restored->RestoreOwnership(Record.OwnerId, Record.FounderName, Record.Id);

	// Re-register the territory so the founder-only rule applies to the restored world too.
	// Without this a restarted server would let anyone build inside every existing settlement.
	RegisterStructure(Restored, Record.OwnerId, Record.FounderName);

	++RestoredStructureCount;
}

void ALFSettlementRegistry::SaveWorld()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!bWorldLoaded || !NakamaClient)
	{
		bSaveRequestedBeforeLoad = true;
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// A write is already in flight. Returning here would silently drop this save: the debounce
	// timer that fired to get us here has already expired, so nothing would re-issue the write
	// until some unrelated change happened, losing whatever was built while the previous save was
	// travelling. Re-arm the same debounce and try again after the round trip completes.
	if (bSaveInFlight)
	{
		World->GetTimerManager().SetTimer(SaveDebounceTimer, this,
			&ALFSettlementRegistry::SaveWorld, SaveDebounceSeconds, false);
		return;
	}

	// Serialise the live structure set, not the registry's own records: the actors are the
	// authority on what exists, so a destroyed building cannot linger in the document.
	TArray<TSharedPtr<FJsonValue>> Entries;
	TSet<FString> WrittenIds;
	for (TActorIterator<ALFStructure> It(World); It; ++It)
	{
		ALFStructure* Structure = *It;
		if (!Structure || !Structure->IsConstructionComplete())
		{
			continue;
		}
		// One record per structure id: duplicates can never enter a new document even if a
		// restore or a probe left two actors sharing an id.
		if (WrittenIds.Contains(Structure->GetStructureId()))
		{
			continue;
		}
		WrittenIds.Add(Structure->GetStructureId());

		const FVector Location = Structure->GetActorLocation();
		TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("id"), Structure->GetStructureId());
		Entry->SetStringField(TEXT("ownerId"), Structure->GetOwnerId());
		Entry->SetStringField(TEXT("founderName"), Structure->GetOwnerCharacterName());
		Entry->SetNumberField(TEXT("yaw"), Structure->GetActorRotation().Yaw);

		TSharedPtr<FJsonObject> Position = MakeShared<FJsonObject>();
		Position->SetNumberField(TEXT("x"), Location.X);
		Position->SetNumberField(TEXT("y"), Location.Y);
		Position->SetNumberField(TEXT("z"), Location.Z);
		Entry->SetObjectField(TEXT("position"), Position);

		Entries.Add(MakeShared<FJsonValueObject>(Entry));
	}

	// Settlement records are the authority on claimed ground, independent of the structures
	// that founded them: a settlement whose last structure was demolished still claims its
	// ground after a restart, so persist every settlement, not only those with a live building.
	TArray<TSharedPtr<FJsonValue>> SettlementEntries;
	for (const FLFSettlement& Settlement : Settlements)
	{
		if (Settlement.SettlementId.IsEmpty() || Settlement.OwnerId.IsEmpty())
		{
			continue;
		}
		TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("id"), Settlement.SettlementId);
		Entry->SetStringField(TEXT("ownerId"), Settlement.OwnerId);
		Entry->SetStringField(TEXT("founderName"), Settlement.FounderName);
		TSharedPtr<FJsonObject> Anchor = MakeShared<FJsonObject>();
		Anchor->SetNumberField(TEXT("x"), Settlement.Anchor.X);
		Anchor->SetNumberField(TEXT("y"), Settlement.Anchor.Y);
		Anchor->SetNumberField(TEXT("z"), Settlement.Anchor.Z);
		Entry->SetObjectField(TEXT("anchor"), Anchor);
		SettlementEntries.Add(MakeShared<FJsonValueObject>(Entry));
	}

	const FString Key = FString::Printf(TEXT("world_%d_%d"), WorldSaveSeq + 1, FMath::RandRange(1000, 999999));
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("idempotencyKey"), Key);
	Payload->SetNumberField(TEXT("seq"), WorldSaveSeq + 1);
	Payload->SetArrayField(TEXT("structures"), Entries);
	Payload->SetArrayField(TEXT("settlements"), SettlementEntries);

	// World-event scheduler snapshot: active kind + seconds left, or the countdown to the next
	// event and which type it is. A restart resumes the cycle instead of resetting it.
	if (const ALFWorldEventDirector* Events = ALFWorldEventDirector::Find(World))
	{
		TSharedPtr<FJsonObject> EventObject = MakeShared<FJsonObject>();
		EventObject->SetStringField(TEXT("kind"), Events->GetPersistentKind());
		EventObject->SetNumberField(TEXT("remaining"), Events->GetPersistentRemaining());
		EventObject->SetNumberField(TEXT("nextIn"), Events->GetPersistentNextIn());
		EventObject->SetBoolField(TEXT("nextIsSalvage"), Events->IsNextEventSalvage());
		Payload->SetObjectField(TEXT("worldEvent"), EventObject);
	}

	FString Serialised;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Serialised);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

	// Advance the sequence only once the write is actually issued: a failed serialise must not
	// burn a sequence number, or the backend would reject the next real save as stale.
	++WorldSaveSeq;
	bSaveInFlight = true;

	// Report the number of entries actually written. This used to log RestoredStructureCount,
	// which is how many were rebuilt at load time - so a run that added a building still printed
	// the pre-existing count, and the one line an operator would read as proof of persistence
	// was wrong by exactly the thing being tested (2026-12-27).
	const int32 SavedCount = Entries.Num();

	NakamaClient->CallRpc(TEXT("lf_save_world"), Serialised,
		FLFNakamaRpcDone::CreateLambda([this](bool bTransportOk, const FString& Response)
		{
			bSaveInFlight = false;
			if (!bTransportOk)
			{
				UE_LOG(LogTemp, Warning, TEXT("LF World: save failed (transport); the stored world is unchanged."));
				return;
			}
			UE_LOG(LogTemp, Log, TEXT("LF World: save accepted by backend (seq %d)."), WorldSaveSeq);
		}));

	UE_LOG(LogTemp, Log, TEXT("LF World: saved %d structure(s), %d settlement(s)."), SavedCount, SettlementEntries.Num());
}
