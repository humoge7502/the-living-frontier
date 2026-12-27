#include "LFSettlementRegistry.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "LFStructure.h"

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

bool ALFSettlementRegistry::CanBuildAt(const FVector& Site, const FString& BuilderName, FString& OutSettlementId) const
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
	return Existing.FounderName.Equals(BuilderName, ESearchCase::CaseSensitive);
}

void ALFSettlementRegistry::RegisterStructure(ALFStructure* Structure, const FString& BuilderName)
{
	if (!HasAuthority() || !Structure)
	{
		return;
	}

	const FVector Site = Structure->GetActorLocation();
	const int32 Index = FindSettlementAt(Site);

	if (Index != INDEX_NONE)
	{
		// CanBuildAt has already enforced that the builder is the founder, so joining is safe.
		++Settlements[Index].StructureCount;
		return;
	}

	FLFSettlement NewSettlement;
	// Deterministic id from the anchor rather than a GUID: two servers replaying the same
	// building sequence derive the same identity, which keeps later persistence debuggable.
	NewSettlement.SettlementId = FString::Printf(TEXT("settlement_%d_%d"),
		FMath::RoundToInt(Site.X / 100.f), FMath::RoundToInt(Site.Y / 100.f));
	NewSettlement.Anchor = Site;
	NewSettlement.FounderName = BuilderName;
	NewSettlement.StructureCount = 1;
	Settlements.Add(NewSettlement);

	UE_LOG(LogTemp, Log, TEXT("LF Settlement: '%s' founded by '%s' at %s."),
		*NewSettlement.SettlementId, *BuilderName, *Site.ToCompactString());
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
