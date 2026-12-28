#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFWorldEventDirector.generated.h"

/**
 * Server-authoritative dynamic world-event scheduler for the Landing Basin.
 *
 * Today there is one event: the Aether Bloom. For a fixed window, every Ferrite harvest yields
 * double. The flag is replicated so clients see the HUD line (ULFGameHUDWidget reads
 * Find(this)->IsBloomActive()); the timers live on the server only.
 *
 * A single replicated actor with one bool is deliberately small: a server-authoritative event
 * that every client can observe, without a per-frame network write (the flag only changes twice
 * per cycle).
 */
UCLASS()
class LFGAMEPLAY_API ALFWorldEventDirector : public AActor
{
	GENERATED_BODY()

public:
	ALFWorldEventDirector();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** True while the Aether Bloom is running (replicated). */
	UFUNCTION(BlueprintPure, Category = "LF|WorldEvent")
	bool IsBloomActive() const { return bBloomActive; }

	/** True while the Salvage Rush is running (replicated): harvest credits are doubled. */
	UFUNCTION(BlueprintPure, Category = "LF|WorldEvent")
	bool IsSalvageRushActive() const { return bSalvageRushActive; }

	/** Seconds left of the running event (server clock; clients only see the flag). */
	float GetBloomRemaining() const { return bBloomActive ? BloomRemaining : 0.f; }

	/** Finds the director in a world, or nullptr. */
	static ALFWorldEventDirector* Find(const UObject* WorldContextObject);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void OnRep_Bloom();
	UFUNCTION()
	void OnRep_Salvage();

private:
	void BeginBloom();
	void EndBloom();
	void BeginSalvage();
	void EndSalvage();

	UPROPERTY(ReplicatedUsing = OnRep_Bloom)
	bool bBloomActive = false;

	UPROPERTY(ReplicatedUsing = OnRep_Salvage)
	bool bSalvageRushActive = false;

	/** First bloom this long after the session starts, then one every NextBloomIntervalSeconds. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|WorldEvent")
	float FirstBloomDelaySeconds = 45.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|WorldEvent")
	float BloomDurationSeconds = 45.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|WorldEvent")
	float NextBloomIntervalSeconds = 150.f;

	float NextBloomInSeconds = 45.f;
	float SalvageRemaining = 0.f;
	/** The two event types alternate: Aether Bloom, then Salvage Rush, then Bloom again. */
	bool bNextEventIsSalvage = false;
	float BloomRemaining = 0.f;
};
