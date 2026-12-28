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
 * One kiosk sells one item at one fixed price. There are two kiosks by the workbench: the
 * Medkit kiosk (default) and the Ferrite cache kiosk (`bSellsFerrite`, set by the generator
 * before the actor is registered). That is deliberately not a catalogue/listing model - it is
 * the smallest thing that gives credits a second sink and a reason to spend on something other
 * than healing.
 */
UCLASS()
class LFGAMEPLAY_API ALFVendorTerminal : public AActor
{
	GENERATED_BODY()

public:
	ALFVendorTerminal();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Server-only. Spends MedkitPrice credits for one Field Medkit, refusing at the carried
	 * cap or when the buyer cannot pay (no mutation on refusal). Returns true on the purchase.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Vendor")
	bool TryBuyMedkit(ALivingFrontierCharacter* Buyer);

	/**
	 * Server-only. Spends FerritePrice credits for FerriteAmount Ferrite Shard. Refuses with no
	 * mutation when the buyer cannot pay.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Vendor")
	bool TryBuyFerrite(ALivingFrontierCharacter* Buyer);

	/**
	 * Server-only. Buys whatever this kiosk sells: the Ferrite cache when bSellsFerrite is set,
	 * otherwise one Field Medkit. The interaction path calls this, not the item method directly.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Vendor")
	bool TryBuy(ALivingFrontierCharacter* Buyer);

	/** Credits charged for one Field Medkit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	int32 MedkitPrice = 30;

	/** How many Field Medkits one character may carry (matches the workbench cap). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	int32 MaxMedkits = 5;

	/** True on the second kiosk: it sells a Ferrite cache instead of a Field Medkit. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	bool bSellsFerrite = false;

	/** Credits charged for one Ferrite cache (the bSellsFerrite kiosk). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	int32 FerritePrice = 20;

	/** Ferrite Shard granted per cache. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Vendor")
	int32 FerriteAmount = 5;

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Vendor")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Vendor")
	TObjectPtr<UStaticMeshComponent> SignMesh;
};
