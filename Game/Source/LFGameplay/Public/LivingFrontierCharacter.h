#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LFNakamaTypes.h"
#include "LivingFrontierCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class ULFPersistenceComponent;

/** One inventory row. UnrealHeaderTool cannot replicate TMap, so stacks live in a TArray. */
USTRUCT()
struct FLFInventoryEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FName ResourceId;

	UPROPERTY()
	int32 Count = 0;
};

/**
 * Player character: third-person movement/camera, sprint, jump, and the interaction verbs.
 * Phase 2: inventory/scanner state is server-authoritative and replicated; interaction is a
 * server RPC that re-traces on the server (Documentation/NETWORKING.md §4/§7).
 * Placeholder cube mesh: replaced by the character-artist pipeline in Phase 1 art tasks.
 */
UCLASS()
class LFGAMEPLAY_API ALivingFrontierCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALivingFrontierCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Inventory mutations. Server-authoritative: these no-op on clients. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	void AddResource(FName ResourceId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	int32 GetResourceCount(FName ResourceId) const;

	/** Spends resources if affordable. Returns false (no mutation) when short. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	bool RemoveResource(FName ResourceId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	bool HasScanner() const { return bHasScanner; }

	/** Server-authoritative credit balance. Clients read the replicated value only. */
	UFUNCTION(BlueprintCallable, Category = "LF|Economy")
	int32 GetCredits() const { return Credits; }

	/** Server-only. Credits a character from an authoritative source (harvest bounty, transfer). */
	UFUNCTION(BlueprintCallable, Category = "LF|Economy")
	void AddCredits(int32 Amount);

	/** Server-only. Spends credits if affordable; returns false with no mutation when short. */
	UFUNCTION(BlueprintCallable, Category = "LF|Economy")
	bool SpendCredits(int32 Amount);

	/** Crafting reward: extends interact range (Survey Scanner). Server-only mutation. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	void GrantScanner();

	/** Shared camera trace used by Interact() and the HUD prompt. Null when nothing in range. */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	AActor* TraceInteractTarget() const;

	/** Server-side harvest/craft entry point (re-validates range against the given target). */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	bool TryInteractWith(AActor* Target);

	/**
	 * The interact verb, bound to the Interact input action. Public so the multiplayer harness can
	 * drive the *same* path a player does — including the client -> ServerInteract RPC — instead of
	 * calling server-side functions directly, which would leave the RPC wire path unproven (KI-008).
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	void Interact();

	/**
	 * Persistence support. Export returns every inventory stack in the wire DTO shape; Restore
	 * replaces authoritative state with what came back from the backend and replicates it.
	 * Both are server-only (clients receive the result through normal replication).
	 */
	TArray<FLFNakamaItemStack> ExportInventoryForPersistence() const;
	void RestorePersistedState(bool bInHasScanner, const TArray<FLFNakamaItemStack>& Stacks, const FVector& Position);

	/** Server-only. Applies a loaded credit balance, clamped to the backend's ceiling. */
	void RestoreCredits(int32 InCredits);

	/** Wired by the game mode; friendships live in the game mode, not the pawn. */
	ULFPersistenceComponent* GetPersistence() const { return PersistenceComponent; }

protected:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnAtRate(float Value);
	void LookUpAtRate(float Value);
	void BeginSprint();
	void EndSprint();

	/**
	 * Client -> server interaction request. The server re-runs the trace itself, so a client
	 * cannot name an arbitrary actor as the target (NETWORKING.md: never trust the client).
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerInteract();

	UFUNCTION()
	void OnRep_Inventory();

	UFUNCTION()
	void OnRep_HasScanner();

	UFUNCTION()
	void OnRep_Credits();

private:
	void ApplyScannerState(bool bNewHasScanner);

	UPROPERTY(VisibleAnywhere, Category = "LF|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "LF|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Server-only save/load of authoritative state (Backend/nakama). */
	UPROPERTY(VisibleAnywhere, Category = "LF|Persistence")
	TObjectPtr<ULFPersistenceComponent> PersistenceComponent;

	/** Server-owned source of truth; clients receive replicas. */
	UPROPERTY(ReplicatedUsing = OnRep_Inventory)
	TArray<FLFInventoryEntry> Inventory;

	UPROPERTY(ReplicatedUsing = OnRep_HasScanner)
	bool bHasScanner = false;

	/**
	 * Replicated currency. Bounded by the same ceiling the backend enforces so a bug here cannot
	 * produce a balance the server-side validator would then reject on the next save.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_Credits)
	int32 Credits = 0;

	static constexpr int32 MaxCredits = 1000000000;

	static constexpr float WalkSpeed = 600.f;
	static constexpr float SprintSpeed = 950.f;
	static constexpr float BaseInteractRangeCm = 350.f;
	static constexpr float ScannerInteractRangeCm = 650.f;

	/** Returns the stack for ResourceId, or nullptr when absent. */
	FLFInventoryEntry* FindInventoryEntry(FName ResourceId);
	const FLFInventoryEntry* FindInventoryEntry(FName ResourceId) const;

	float InteractRangeCm = BaseInteractRangeCm; // extended to 650 by the Survey Scanner
};
