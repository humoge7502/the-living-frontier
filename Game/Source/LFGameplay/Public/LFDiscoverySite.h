#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFDiscoverySite.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class ALivingFrontierCharacter;

/**
 * A scannable point of interest in the frontier: an anomaly, a ruin, a crystal field.
 *
 * Why this exists: the Survey Scanner shipped as a passive interact-range bonus, so "scan and
 * discover" - a Phase 1 exit criterion and the exploration pillar's core verb - had nothing to
 * act on. This actor is the thing the scanner scans.
 *
 * Authority model (Documentation/NETWORKING.md): discovery is a *player* state change, so it is
 * decided on the server and replicated. The client sends only "I pressed scan"; the server runs
 * its own trace and range check, exactly as it does for harvesting (see
 * ALivingFrontierCharacter::ServerScan). A client that calls Discover() directly mutates nothing.
 */
UCLASS()
class LFGAMEPLAY_API ALFDiscoverySite : public AActor
{
	GENERATED_BODY()

public:
	ALFDiscoverySite();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Stable identifier used in the persisted journal. Must stay in sync with the site the world
	 * generator places, because this string is what survives a restart: renaming it would orphan
	 * every player's existing discoveries.
	 *
	 * Constrained to [A-Za-z0-9_-]{1,40} to match the backend's isSafeId validation.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	FName SiteId = TEXT("Site_Unknown");

	/** Journal title shown to the player once found. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	FText DisplayName;

	/** One or two sentences of environmental storytelling, surfaced in the journal entry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	FText Lore;

	/** XP paid to each character the first time that character surveys the site. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	int32 XpReward = 150;

	/** Credits paid alongside the XP the first time that character surveys the site. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	int32 CreditReward = 40;

	/** One-time bonus credits when this character charts every discovery site in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	int32 SurveyCompletionCreditReward = 200;

	/** One-time bonus XP when this character charts every discovery site in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Discovery")
	int32 SurveyCompletionXpReward = 500;

	/**
	 * Server-only. Records the site in the collector's journal and pays that character's
	 * first-survey reward. Returns false when this character has already charted the site, so a
	 * repeat scan cannot farm XP. A site already charted by someone else still pays a character
	 * who has not charted it before; bDiscovered only drives the shared world-known presentation.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	bool Discover(ALivingFrontierCharacter* Discoverer);

	/** True once any player has surveyed this site. Drives the "known" visual state. */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	bool IsDiscovered() const { return bDiscovered; }

	/** Drives the marker's idle breathing and the pulse that fires when the site is charted. */
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Applies the discovered presentation (colour/light) on every machine. */
	void ApplyDiscoveredState();

	UFUNCTION()
	void OnRep_Discovered();

private:
	/** Seconds left on the "just charted" pulse; zero when the pulse is finished. */
	float PulseRemaining = 0.f;

	/** Free-running clock for the slow idle breathing (per-actor, so sites drift out of step). */
	float IdleTime = 0.f;

	/** How long the charting pulse lasts, in seconds. */
	static constexpr float PulseDuration = 1.6f;

	UPROPERTY(VisibleAnywhere, Category = "LF|Discovery")
	TObjectPtr<UStaticMeshComponent> MarkerMesh;

	/**
	 * Upright light column so a site is legible from a distance. Deliberately a point light and
	 * not Niagara: this needs to read at 100 m on a laptop GPU and must not add a particle
	 * system to the landing basin before PERFORMANCE.md has a measured baseline.
	 */
	UPROPERTY(VisibleAnywhere, Category = "LF|Discovery")
	TObjectPtr<UPointLightComponent> Beacon;

	UPROPERTY(ReplicatedUsing = OnRep_Discovered)
	bool bDiscovered = false;

	/** Material applied before/after discovery; loaded in the constructor. */
	UPROPERTY()
	TObjectPtr<class UMaterialInterface> IdleMaterial;

	UPROPERTY()
	TObjectPtr<class UMaterialInterface> DiscoveredMaterial;
};
