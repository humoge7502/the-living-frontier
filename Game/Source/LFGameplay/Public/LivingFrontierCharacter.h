#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LivingFrontierCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;

/**
 * Phase 1 player character: third-person movement/camera, sprint, jump, and a
 * server-ready interaction verb (currently local slice; Phase 2 moves authority
 * to the dedicated server — see Documentation/NETWORKING.md).
 * Placeholder cube mesh: replaced by the character-artist pipeline in Phase 1 art tasks.
 */
UCLASS()
class LFGAMEPLAY_API ALivingFrontierCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALivingFrontierCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Server-ready inventory mutations (single source of truth moves server-side in Phase 2). */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	void AddResource(FName ResourceId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	int32 GetResourceCount(FName ResourceId) const;

	/** Spends resources if affordable. Returns false (no mutation) when short. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	bool RemoveResource(FName ResourceId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	bool HasScanner() const { return bHasScanner; }

	/** Crafting reward: extends interact range (Survey Scanner). */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	void GrantScanner();

	/** Shared camera trace used by Interact() and the HUD prompt. Null when nothing in range. */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	AActor* TraceInteractTarget() const;

protected:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnAtRate(float Value);
	void LookUpAtRate(float Value);
	void BeginSprint();
	void EndSprint();
	void Interact();

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "LF|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY()
	TMap<FName, int32> Inventory;

	static constexpr float WalkSpeed = 600.f;
	static constexpr float SprintSpeed = 950.f;

	bool bHasScanner = false;
	float InteractRangeCm = 350.f; // extended to 650 by the Survey Scanner
};
