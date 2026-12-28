#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFNakamaTypes.h"
#include "LFSettlementRegistry.generated.h"

class ALFStructure;
class ULFNakamaClient;

/** One player-founded settlement: an anchor, a radius, and who may build inside it. */
USTRUCT()
struct FLFSettlement
{
	GENERATED_BODY()

	UPROPERTY()
	FString SettlementId;

	/** World-space centre. The first structure founds it; later structures join by proximity. */
	UPROPERTY()
	FVector Anchor = FVector::ZeroVector;

	/**
	 * Stable owner key of the founder — the same derivation persistence uses
	 * (ULFPersistenceComponent::MakeCharacterId), NOT the display name.
	 *
	 * KI-026: this used to be the player's display name, so two players sharing a name were
	 * treated as one owner and a rename orphaned the settlement. Keeping the display name
	 * separate means a rename can no longer hand territory to a stranger, and there is now a
	 * single place to swap in a real Nakama user id when one is plumbed through.
	 */
	UPROPERTY()
	FString OwnerId;

	/** Founder's display name. Presentation only — never used for a permission decision. */
	UPROPERTY()
	FString FounderName;

	UPROPERTY()
	int32 StructureCount = 0;
};

/**
 * Server-side settlement registry: which structures belong to which settlement, and who is
 * allowed to build where.
 *
 * This is the territory/permission half of the settlement pillar. Before it existed, any player
 * could place a structure anywhere they could afford, including inside another player's base -
 * there was no notion of "someone else's settlement" at all, so anti-griefing was impossible.
 *
 * Design notes:
 *  - Server-only and authoritative. It holds no replicated state; clients learn about ownership
 *    from the replicated ALFStructure actors they already receive.
 *  - Membership is by proximity at completion time, not by an explicit invite flow. That keeps
 *    the first version honest: it enforces a real rule (you cannot build in someone else's
 *    territory) without pretending a full guild/permission system exists.
 *  - Structures register themselves (see ALFStructure::TryCompleteConstruction), so the build
 *    verb needed no change to the character class to gain permission checks.
 */
UCLASS()
class LFGAMEPLAY_API ALFSettlementRegistry : public AActor
{
	GENERATED_BODY()

public:
	ALFSettlementRegistry();

	/** How far a structure may be from a settlement anchor and still join it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Settlement")
	float SettlementRadiusCm = 2500.f;

	/**
	 * Vertical band of the territory footprint. The 2D footprint still lets a ledge above the anchor
	 * count as inside the settlement, but a structure far above the basin must not claim ground it
	 * can never reach (a floating probe/legacy structure at Z ~10,570 once blocked building at
	 * Z ~298 inside the 2.5 km radius). Generous enough for normal terrain relief.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Settlement")
	float SettlementVerticalToleranceCm = 3000.f;

	/**
	 * Server-only. Decides whether BuilderName may place a structure at Site.
	 * Out-params receive the settlement the site would join or found, for logging.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	bool CanBuildAt(const FVector& Site, const FString& BuilderOwnerId, FString& OutSettlementId) const;

	/**
	 * Server-only. Records a completed structure: joins the nearest settlement in range, or
	 * founds a new one when there is none.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	void RegisterStructure(ALFStructure* Structure, const FString& BuilderOwnerId, const FString& BuilderDisplayName);

	/**
	 * Server-only. Removes a structure from the settlement that contained Site and schedules a
	 * world save.
	 *
	 * Takes the site rather than the actor because ALFStructure::Demolish calls this immediately
	 * before Destroy(). The inverse of RegisterStructure, and needed for the same reason: without
	 * it, StructureCount was only ever incremented (on build and again on every restore), so the
	 * recorded size of a settlement grew monotonically even as buildings were removed.
	 *
	 * A settlement that loses its last structure is left in place rather than deleted: its anchor
	 * still marks claimed ground, and dropping it would silently let another player build over the
	 * founder's territory the moment the first building came down.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	void UnregisterStructure(const FVector& Site);

	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	int32 GetSettlementCount() const { return Settlements.Num(); }

	/** Founder of the settlement containing Site, or empty when the site is unclaimed. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	FString GetFounderAt(const FVector& Site) const;

	/** Owner id of the settlement containing Site, or empty when the site is unclaimed. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	FString GetOwnerIdAt(const FVector& Site) const;

	/**
	 * Returns the world's registry, spawning one on demand on the server.
	 *
	 * A lazy singleton rather than something the game mode must remember to create: the registry
	 * is consulted from ALFStructure, and a build that silently skipped the permission check
	 * because nobody had spawned the registry would be worse than the cost of this lookup.
	 * Returns null on clients, which never enforce settlement rules.
	 */
	static ALFSettlementRegistry* GetOrCreate(UWorld* World);

	/**
	 * Server-only. Pulls the world document and rebuilds every stored structure.
	 *
	 * Without this the backend's lf_load_world had no caller: structures were written by nothing
	 * and read by nothing, so a restart still lost the world. Called once on begin play.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	void LoadWorld();

	/** Server-only. Writes the current structure set back to the world document. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	void SaveWorld();

	/**
	 * Server-only. Schedules a debounced SaveWorld.
	 *
	 * Requesting rather than saving directly is what keeps a building session to one storage
	 * write instead of one per placement. A no-op while the world is being restored, so loading
	 * cannot write the world straight back.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	void RequestWorldSave();

	/** Number of structures the last successful load rebuilt. Zero before the first load. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	int32 GetRestoredStructureCount() const { return RestoredStructureCount; }

	/** True once a load has completed successfully, so a save cannot overwrite an unread world. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	bool HasLoadedWorld() const { return bWorldLoaded; }

	/**
	 * Monotonic sequence of world saves issued this session.
	 *
	 * Exposed so the build persistence self-check can assert that registering a structure
	 * actually scheduled and issued a write, rather than only that the actor was spawned.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	int32 GetWorldSaveSeq() const { return WorldSaveSeq; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Index of the settlement whose territory contains Site, or INDEX_NONE. */
	int32 FindSettlementAt(const FVector& Site) const;

	/** Server-only. Rebuilds one structure actor from a stored record. */
	void RestoreStructure(const FLFNakamaStructure& Record);

	void HandleAuthResult(bool bSuccess, const FString& Error);
	void HandleWorldLoaded(bool bTransportOk, const FString& JsonPayload);

	/** Lazily created; the world document is only touched on the server. */
	UPROPERTY()
	TObjectPtr<ULFNakamaClient> NakamaClient;

	/** Monotonic per-save sequence for the world document, matching the backend's contract. */
	int32 WorldSaveSeq = 0;

	int32 RestoredStructureCount = 0;

	/** Gates saving until a load has succeeded, so a failed read never truncates the world. */
	bool bWorldLoaded = false;

	/** Set between issuing a save and its callback, so two changes in flight cannot interleave. */
	bool bSaveInFlight = false;

	/**
	 * A save was requested (a structure built/demolished) while the world document was still
	 * being fetched. The debounced SaveWorld would run while !bWorldLoaded and return without
	 * writing, so the request is remembered and re-issued once the load completes.
	 */
	bool bSaveRequestedBeforeLoad = false;

	/**
	 * True while rebuild-from-document is running. RegisterStructure fires a save, and the restore
	 * path calls RegisterStructure for every rebuilt building - without this guard loading the
	 * world would immediately write it back, and a partial load would persist a truncated world.
	 */
	bool bRestoringWorld = false;

	/** Collapses a burst of placements into one storage write. */
	static constexpr float SaveDebounceSeconds = 2.0f;

	FTimerHandle SaveDebounceTimer;

	UPROPERTY()
	TArray<FLFSettlement> Settlements;
};
