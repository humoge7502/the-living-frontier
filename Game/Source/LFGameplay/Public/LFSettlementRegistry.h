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

	/** Number of structures the last successful load rebuilt. Zero before the first load. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	int32 GetRestoredStructureCount() const { return RestoredStructureCount; }

	/** True once a load has completed successfully, so a save cannot overwrite an unread world. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	bool HasLoadedWorld() const { return bWorldLoaded; }

protected:
	virtual void BeginPlay() override;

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

	UPROPERTY()
	TArray<FLFSettlement> Settlements;
};
