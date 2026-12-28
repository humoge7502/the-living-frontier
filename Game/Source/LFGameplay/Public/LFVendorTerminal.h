#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFVendorTerminal.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/**
 * Frontier Supply Terminal: the basin's first currency sink.
 *
 * Interacting (E) while aiming at the terminal buys one Field Medkit for credits. The
 * transaction is server-authoritative in the same shape as the workbench: the client only
 * sends the existing ServerInteract request, the server re-traces the target, range-checks it
 * and charges. There is no client-authored price, quantity or target.
 *
 * Deliberately one item at one fixed price: it proves the credits -> item direction of the
 * economy (every other transaction so far pays credits to the player) without inventing a
 * catalogue, stock or listing model.
 */
UCLASS()
class LFGAMEPLAY_API ALFVendorTerminal : public AActor
{
	GENERATED_BODY()

public:
	ALFVendorTerminal();

	/**
	 * Server-only. Spends MedkitPrice credits for one Field Medkit, refusing at the carried
	 * cap or when the buyer cannot pay (no mutation on refusal). Returns true on the purchase.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Vendor")
	bool TryBuyMedkit(ALivingFrontierCharacter* Buyer);

	/** Credits charged for one Field Medkit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	int32 MedkitPrice = 30;

	/** How many Field Medkits one character may carry (matches the workbench cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	int32 MaxMedkits = 5;

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Vendor")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Vendor")
	TObjectPtr<UStaticMeshComponent> SignMesh;
};
