#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFSettlementRegistry.generated.h"

class ALFStructure;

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

	/** Character name of the founder. Only this player may build inside the territory. */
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
	bool CanBuildAt(const FVector& Site, const FString& BuilderName, FString& OutSettlementId) const;

	/**
	 * Server-only. Records a completed structure: joins the nearest settlement in range, or
	 * founds a new one when there is none.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	void RegisterStructure(ALFStructure* Structure, const FString& BuilderName);

	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	int32 GetSettlementCount() const { return Settlements.Num(); }

	/** Founder of the settlement containing Site, or empty when the site is unclaimed. */
	UFUNCTION(BlueprintCallable, Category = "LF|Settlement")
	FString GetFounderAt(const FVector& Site) const;

	/**
	 * Returns the world's registry, spawning one on demand on the server.
	 *
	 * A lazy singleton rather than something the game mode must remember to create: the registry
	 * is consulted from ALFStructure, and a build that silently skipped the permission check
	 * because nobody had spawned the registry would be worse than the cost of this lookup.
	 * Returns null on clients, which never enforce settlement rules.
	 */
	static ALFSettlementRegistry* GetOrCreate(UWorld* World);

private:
	/** Index of the settlement whose territory contains Site, or INDEX_NONE. */
	int32 FindSettlementAt(const FVector& Site) const;

	UPROPERTY()
	TArray<FLFSettlement> Settlements;
};
