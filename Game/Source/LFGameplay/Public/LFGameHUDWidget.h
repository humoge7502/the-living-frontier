#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFGameHUDWidget.generated.h"

class UTextBlock;

/** Phase 1 HUD (all-C++ UMG): ferrite count, scanner state, interact prompt, controls reminder. */
UCLASS()
class LFGAMEPLAY_API ULFGameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** True while the discovery archive is open. Toggled by the Journal input action. */
	void ToggleArchive();

	/** Accessibility: HUD scale stored in GameUserSettings.ini under [LFAccessibility] HudScale. */
	static float GetHudScale();
	static void SetHudScale(float NewScale);
	/** The scale last applied to this widget's render transform (accessibility probe). */
	float GetAppliedHudScale() const { return AppliedHudScale; }
	/** Reads the stored scale and applies it to this widget's render transform (settings + probe). */
	void ApplyHudScaleNow();

	/** Re-applies the stored sound volume to the looping ambience (called from the settings panel). */
	void ApplySfxVolumeNow();

	/**
	 * Shows a short HUD notice when a private message arrives while the chat panel is closed.
	 * Uses the existing transient discovery/respawn toast area.
	 */
	void ShowPrivateMessageToast(const FString& FromName, const FString& Text);

	/** Pure formatter for the private-message HUD toast (exercised by the automation test). */
	static FString FormatPrivateMessageToast(const FString& FromName, const FString& Text);

private:
	/** Render scale currently applied to the HUD (1.0 = normal, 1.3 = large). */
	float AppliedHudScale = 1.f;
	void ApplyHudScaleIfChanged();
	/**
	 * Rebuilds the archive body from the character's persisted journal.
	 *
	 * Only called when the archive is open or the journal changed: the entries involve a text
	 * rebuild per site, and doing that every frame for a panel nobody is reading would be a
	 * per-frame cost with no visible benefit.
	 */
	void RefreshArchive(class ALivingFrontierCharacter* Character);

	/**
	 * Shows the "surveyed" toast for one site: its title, its lore and the reward paid.
	 *
	 * Fired when the replicated journal grows, so the feedback arrives on the same frame the
	 * discovery lands regardless of whether the pawn is the listen-server host or a remote client.
	 */
	void ShowDiscoveryToast(const FString& SiteId);

	/** Transient "respawned at ..." notice, shown in the discovery toast widget (T-179). */
	void ShowRespawnToast(bool bAtBeacon);

	UPROPERTY()
	TObjectPtr<UTextBlock> DiscoveryToastText;

	/** Original synthesized sounds (Art/Source/import_audio.py), loaded in NativeOnInitialized. */
	UPROPERTY()
	TObjectPtr<class USoundBase> DiscoveryChimeSound;

	/** Harvest tick, played when the replicated Ferrite count rises (works on host and clients). */
	UPROPERTY()
	TObjectPtr<class USoundBase> HarvestSound;

	/** Build tick, played when the replicated structures-built count rises (S_Build). */
	UPROPERTY()
	TObjectPtr<class USoundBase> BuildSound;

	/** Damage thud, played when the replicated health falls (S_Hurt). */
	UPROPERTY()
	TObjectPtr<class USoundBase> HurtSound;

	/** Craft confirmation, played when a Field Medkit is crafted or the Survey Scanner comes online (S_Craft). */
	UPROPERTY()
	TObjectPtr<class USoundBase> CraftSound;

	/** Ferrite count on the previous tick; a rise is a successful harvest. -1 until first tick. */
	int32 FerriteCountSeen = -1;

	/** Structures-built count on the previous tick; a rise is a completed structure. -1 until first tick. */
	int32 StructuresBuiltSeen = -1;

	/** Medkit stack on the previous tick; a rise while Ferrite fell is the workbench craft. -1 until first tick. */
	int32 MedkitCountSeen = -1;

	/** Scanner state on the previous tick (0/1); 0 -> 1 is the Survey Scanner being crafted. -1 until first tick. */
	int32 ScannerSeen = -1;

	/** Health on the previous tick; a fall is damage. -1 until first tick. */
	int32 HealthSeen = -1;

	/** Seconds remaining on the red damage flash behind the health readout. */
	float HealthFlashRemaining = 0.f;

	/** Deaths on the previous tick (replicated RespawnCount); a rise is a respawn. -1 until first tick. */
	int32 RespawnCountSeen = -1;

	UPROPERTY()
	TObjectPtr<class USoundBase> AmbienceSound;

	/** Looping ambience component so a single drone runs for the life of the HUD. */
	UPROPERTY()
	TObjectPtr<class UAudioComponent> AmbienceComponent;

	/** Original synthesized music loop (S_Music, 32 s pad chords) loaded in NativeOnInitialized. */
	UPROPERTY()
	TObjectPtr<class USoundBase> MusicSound;

	/** Looping music component so the bed runs for the life of the HUD (volume follows SfxVolume). */
	UPROPERTY()
	TObjectPtr<class UAudioComponent> MusicComponent;

	/** Seconds the toast stays on screen; counts down in NativeTick. */
	float DiscoveryToastRemaining = 0.f;

	/** Journal size on the previous tick; a rise is a new discovery. -1 until first tick. */
	int32 DiscoveryCountSeen = -1;

	UPROPERTY()
	TObjectPtr<class UBorder> ArchivePanel;

	/** One line per charted site: title, then its lore. Rebuilt by RefreshArchive. */
	UPROPERTY()
	TObjectPtr<class UVerticalBox> ArchiveEntries;

	UPROPERTY()
	TObjectPtr<UTextBlock> ArchiveHeader;

	bool bArchiveOpen = false;

	/** Journal size at the last rebuild, so a new discovery refreshes an open panel. */
	int32 ArchiveCachedCount = -1;

	UPROPERTY()
	TObjectPtr<UTextBlock> FerriteText;

	/** Server-replicated health ("Health: 88 / 100"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> HealthText;

	/** Server-replicated sprint reserve ("Stamina: 62 / 100"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> StaminaText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ScannerText;

	UPROPERTY()
	TObjectPtr<UTextBlock> CreditsText;

	/** Level and XP toward the next level ("Level 2 (35 / 400 XP)"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> LevelText;

	/** Dynamic world-event banner: "Aether Bloom - Ferrite yield x2" while the replicated event is on. */
	UPROPERTY()
	TObjectPtr<UTextBlock> WorldEventText;

	/** Persistence status ("loaded seq 3" / "offline: ...") or hidden when persistence is off. */
	UPROPERTY()
	TObjectPtr<UTextBlock> PersistText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PromptText;

	/** Survey journal progress ("Sites charted: 2 / 4"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> JournalText;

	/** Heading and nearest-site bearings ("Heading NE 041 | Meridian Spire 210m +23 deg"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> CompassText;

	/** Onboarding checklist derived from the pawn's own state ("[x] Craft the Survey Scanner"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> ObjectivesText;

	/** Replicated server counters; only visible when the run uses -lfautotest. */
	UPROPERTY()
	TObjectPtr<UTextBlock> NetTestText;
};
