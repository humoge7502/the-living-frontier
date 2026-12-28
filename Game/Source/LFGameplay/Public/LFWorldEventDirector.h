#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFWorldEventDirector.generated.h"

/**
 * Server-authoritative dynamic world-event scheduler for the Landing Basin.
 *
 * Aether Bloom doubles Ferrite yield and Salvage Rush doubles harvest credits for a fixed window;
 * they alternate. The active flags and the remaining-time clocks are replicated so clients can
 * show the HUD countdown (ULFGameHUDWidget reads Find(this)->...). The schedule itself is still
 * advanced on the server only.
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

	/** Seconds left of the running Aether Bloom (replicated clock). */
	float GetBloomRemaining() const { return bBloomActive ? BloomRemaining : 0.f; }

	/** Seconds left of the running Salvage Rush (replicated clock). */
	float GetSalvageRemaining() const { return bSalvageRushActive ? SalvageRemaining : 0.f; }

	/** Seconds until the next event while none is running (replicated clock); 0 while one runs. */
	float GetNextEventIn() const { return (!bBloomActive && !bSalvageRushActive) ? FMath::Max(0.f, NextBloomInSeconds) : 0.f; }

	/** Persisted scheduler snapshot (server only): "bloom", "salvage" or "none". */
	FString GetPersistentKind() const;
	/** Seconds left of the running event (0 when none is active), for the world document. */
	float GetPersistentRemaining() const;
	/** Seconds until the next event when none is active (0 while one runs), for the world document. */
	float GetPersistentNextIn() const;
	bool IsNextEventSalvage() const { return bNextEventIsSalvage; }

	/**
	 * Applies a scheduler snapshot loaded from the world document, so a restart resumes the
	 * running event (or the countdown to the next one) instead of resetting the cycle.
	 * Ignored when a -lfeventdelay / -lfeventinterval / -lfeventstart test override was given,
	 * so verification hooks remain deterministic regardless of stored state.
	 */
	void RestorePersistentState(const FString& Kind, float Remaining, float NextIn, bool bNextIsSalvage);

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
	void RequestWorldSaveForEvent();

	/** True when a -lfevent* command-line override was given; persisted state is then ignored. */
	bool bTestOverride = false;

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

	UPROPERTY(Replicated)
	float NextBloomInSeconds = 45.f;
	UPROPERTY(Replicated)
	float SalvageRemaining = 0.f;
	/** The two event types alternate: Aether Bloom, then Salvage Rush, then Bloom again. */
	bool bNextEventIsSalvage = false;
	UPROPERTY(Replicated)
	float BloomRemaining = 0.f;
};
