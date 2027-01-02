#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFStructure.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/** What a builder put down. Each type has its own cost and footprint. */
UENUM()
enum class ELFStructureType : uint8
{
	/** The default hut: a wide, low shelter. */
	Habitat,
	/** A tall, narrow beacon: cheaper, shorter reach, visibly different silhouette. */
	Beacon
};

/**
 * A player-built structure: the "build" verb of the gather -> craft -> build loop.
 *
 * Phase 2 rules, matching the rest of the codebase:
 *  - The server alone decides whether a placement is legal and who owns the result. A client
 *    cannot spawn one, cannot choose its own arbitrary location, and cannot rename the owner.
 *  - Construction cost is spent through ALivingFrontierCharacter::RemoveResource, which is
 *    already server-only, so an under-resourced or client-driven attempt is refused by the
 *    same path that guards harvesting and crafting.
 *  - The actor replicates so every client sees what was built.
 *
 * Deliberately not a general building framework yet: one structure class with data-driven cost
 * and size proves the loop end to end, which is the prerequisite for persisting it.
 */
UCLASS()
class LFGAMEPLAY_API ALFStructure : public AActor
{
	GENERATED_BODY()

public:
	ALFStructure();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** What kind of structure this is; set before construction and restored from the saved id. */
	UFUNCTION(BlueprintPure, Category = "LF|Build")
	ELFStructureType GetStructureType() const { return StructureType; }

	/**
	 * Server-only. Applies the beacon footprint/cost to a structure spawned by the build verb,
	 * before TryCompleteConstruction charges for it. The habitat is the constructor default.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	void ConfigureAsBeacon();

	/** Display name of the type, for the HUD/prompt text. */
	UFUNCTION(BlueprintPure, Category = "LF|Build")
	FString GetTypeDisplayName() const;

	/**
	 * Price of one structure of the given type, in Ferrite Shard. Static and side-effect free so
	 * the build verb can gate affordability before it spawns anything; the structure re-reads the
	 * same number when it charges, so the two can never disagree.
	 */
	UFUNCTION(BlueprintPure, Category = "LF|Build")
	static int32 GetCostForType(ELFStructureType Type);

	/** One resource requirement for a structure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Build")
	FName CostResourceId = TEXT("FerriteShard");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Build")
	int32 CostAmount = 8;

	/** XP granted once when the structure is completed. Building rewards converting, not hoarding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Build")
	int32 XpPerBuild = 200;

	/**
	 * Server-only. Charges the builder, stamps ownership and reports success.
	 * Returns false with no mutation (and no spawned actor) when the builder cannot pay.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool TryCompleteConstruction(ALivingFrontierCharacter* Builder);

	/** Name of the character that paid for this structure. Replicated: clients display it. */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FString GetOwnerCharacterName() const { return OwnerCharacterName; }

	/**
	 * Stable settlement permission key of the builder. This, not the display name, is what the
	 * world document stores and what a restored structure is attributed to.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FString GetOwnerId() const { return OwnerId; }

	/**
	 * Stable identity for persistence. Assigned once when the structure is created and reused
	 * when it is restored, so a rebuild from the world document does not fork a second copy of
	 * the same building on every restart.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FString GetStructureId() const { return StructureId; }

	/**
	 * Server-only. Re-applies ownership when a structure is rebuilt from the world document, so
	 * a restored building keeps its original owner instead of becoming unowned debris.
	 * The id is re-applied too: falling back to a freshly derived one would let a rounding
	 * difference fork the same building into two records across restarts.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	void RestoreOwnership(const FString& InOwnerId, const FString& InOwnerName, const FString& InStructureId);

	/**
	 * Server-only. True when DemolisherOwnerId is allowed to remove this structure.
	 *
	 * Only the owner may demolish. Without this the persistent world could only grow: the world
	 * document is rewritten in full on every save, so there was no way to remove a building and a
	 * misplacement was permanent for the life of the world.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool CanBeDemolishedBy(const FString& DemolisherOwnerId) const;

	/**
	 * Server-only. Removes the structure and asks the registry to persist the new world.
	 * Returns false (and destroys nothing) when the caller is not the owner.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool Demolish(const FString& DemolisherOwnerId);

	/** True once the server has charged a builder. A structure exists only after this. */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool IsConstructionComplete() const { return bConstructionComplete; }

	/** What this structure costs, as a display string ("8 x FerriteShard"). */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FString GetCostDescription() const;

protected:
	UFUNCTION()
	void OnRep_ConstructionComplete();

	UFUNCTION()
	void OnRep_StructureType();

private:
	void ApplyVisualForType();

	UPROPERTY(VisibleAnywhere, Category = "LF|Build")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> HabitatMeshAsset;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BeaconMeshAsset;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FallbackCubeMesh;

	UPROPERTY(ReplicatedUsing = OnRep_StructureType)
	ELFStructureType StructureType = ELFStructureType::Habitat;

	UPROPERTY(ReplicatedUsing = OnRep_ConstructionComplete)
	bool bConstructionComplete = false;

	UPROPERTY(Replicated)
	FString OwnerCharacterName;

	/**
	 * Stable permission key of the builder. Stored alongside the name because the two answer
	 * different questions: the name is shown to players, the id decides who may extend the
	 * settlement (KI-026). Replicated so a client can tell whose settlement it is walking through
	 * without a second lookup.
	 */
	UPROPERTY(Replicated)
	FString OwnerId;

	/**
	 * Persistence identity. Unique per building and stable across restarts, so the world document
	 * can be rewritten without duplicating or losing entries.
	 */
	UPROPERTY(Replicated)
	FString StructureId;
};
