#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFGameHUDWidget.generated.h"

class UBorder;
class UCanvasPanelSlot;
class UTextBlock;
class UVerticalBox;

/**
 * Phase 1 HUD (all-C++ UMG).
 *
 * Layout (T-246 redesign, after the T-245 image review called the old HUD "a wall of text"):
 *   - top-left column: a VITALS panel (level / XP bar, credits, health bar, stamina bar,
 *     carried resources, scanner state), a NAV panel (heading + two nearest bearings +
 *     charted-sites count), an OBJECTIVES panel (progress header + the next two incomplete
 *     steps + the next contract) and a one-line shortcut hint. Every panel is a dark
 *     translucent border so the text no longer fights bright terrain and sky.
 *   - top-centre: the world-event banner (amber while an event runs, dim countdown between).
 *   - bottom-centre: the contextual interact prompt.
 *   - centre: the survey archive (J) and the controls overlay (F1).
 *   All screen-anchored widgets are positioned by UpdateAnchoredLayout() in logical pixels,
 *   so the accessibility HUD scale (1.3x) keeps them on screen instead of pushing them off
 *   the bottom/right edges the way fixed anchors did.
 */
UCLASS()
class LFGAMEPLAY_API ULFGameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** True while the discovery archive is open. Toggled by the Journal input action. */
	void ToggleArchive();

	/** F1: the full controls overlay. Collapsed by default so the HUD stays uncluttered. */
	void ToggleControlsHelp();
	bool IsControlsHelpOpen() const { return bControlsHelpOpen; }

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

	/** Geometry + scale the anchored widgets were last positioned for. */
	FVector2D LastLayoutSize = FVector2D::ZeroVector;
	float LastLayoutScale = -1.f;

	/**
	 * Positions the screen-anchored widgets (prompt, world-event banner, toast, controls
	 * overlay, survey archive) in logical pixels for the current widget size and HUD scale.
	 * The whole widget is render-scaled around its top-left corner, so a widget placed with
	 * anchors at the bottom/centre drifts off screen at 1.3x; computing its logical position
	 * as screenPosition / scale keeps it where it belongs at any scale.
	 */
	void UpdateAnchoredLayout(const FVector2D& LocalSize, bool bForce);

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

	/** Discovery / respawn / private-message toast text. */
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

	/** Smoothed bar fractions so health/stamina/XP changes ease instead of snapping. */
	float DisplayHealthFraction = 1.f;
	float DisplayStaminaFraction = 1.f;
	float DisplayXpFraction = 0.f;
	bool bBarFractionsInitialized = false;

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

	/** Total lifetime of the active toast, used to drive its fade/slide envelope. */
	float DiscoveryToastDuration = 6.f;

	/** Journal size on the previous tick; a rise is a new discovery. -1 until first tick. */
	int32 DiscoveryCountSeen = -1;

	UPROPERTY()
	TObjectPtr<UBorder> ArchivePanel;

	/** One line per charted site: title, then its lore. Rebuilt by RefreshArchive. */
	UPROPERTY()
	TObjectPtr<UVerticalBox> ArchiveEntries;

	UPROPERTY()
	TObjectPtr<UTextBlock> ArchiveHeader;

	bool bArchiveOpen = false;

	/** Journal size at the last rebuild, so a new discovery refreshes an open panel. */
	int32 ArchiveCachedCount = -1;

	/** Controls overlay (F1). */
	UPROPERTY()
	TObjectPtr<UBorder> ControlsPanel;

	UPROPERTY()
	TObjectPtr<UTextBlock> ControlsBodyText;

	bool bControlsHelpOpen = false;

	/** --- Vitals panel ------------------------------------------------------------- */

	/** "LV 2  |  XP 35 / 100" (the left half of the panel header row). */
	UPROPERTY()
	TObjectPtr<UTextBlock> LevelText;

	/** "CR 120" (the right half of the panel header row). */
	UPROPERTY()
	TObjectPtr<UTextBlock> CreditsText;

	/** "HEALTH 100 / 100". */
	UPROPERTY()
	TObjectPtr<UTextBlock> HealthText;

	/** "STAMINA 100 / 100". */
	UPROPERTY()
	TObjectPtr<UTextBlock> StaminaText;

	/** "Ferrite 4   |   Medkit 0" (the [H] hint appears only when a medkit is carried). */
	UPROPERTY()
	TObjectPtr<UTextBlock> FerriteText;

	/** "Scanner ONLINE - [F] survey" / "Scanner: craft at the Workbench (3 Ferrite)". */
	UPROPERTY()
	TObjectPtr<UTextBlock> ScannerText;

	/** Fill bars: width is HealthBarFill.W * fraction on the health row. */
	UPROPERTY()
	TObjectPtr<UBorder> HealthBarFill;

	UPROPERTY()
	TObjectPtr<UBorder> StaminaBarFill;

	UPROPERTY()
	TObjectPtr<UBorder> XpBarFill;

	/** --- Navigation panel --------------------------------------------------------- */

	/** "HEADING  NE 041". */
	UPROPERTY()
	TObjectPtr<UTextBlock> HeadingText;

	/** Up to two nearest bearings, one per hint ("uncharted signal NE 32m | supply kiosk NE 5m"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> CompassText;

	/** "SITES  2 / 9 charted" (says "(all charted)" when every site is charted). */
	UPROPERTY()
	TObjectPtr<UTextBlock> JournalText;

	/** --- Objectives panel --------------------------------------------------------- */

	/** "OBJECTIVES  2 / 8" plus the next two incomplete steps. */
	UPROPERTY()
	TObjectPtr<UTextBlock> ObjectivesText;

	/** "CONTRACT  First Light - Survey 1 discovery site" (hidden when no contract is available). */
	UPROPERTY()
	TObjectPtr<UTextBlock> ContractText;

	/** --- World event banner (top-centre) ------------------------------------------ */

	UPROPERTY()
	TObjectPtr<UBorder> WorldEventPanel;

	/** "WORLD EVENT: Aether Bloom - Ferrite yield x2  (32 s left)" / "NEXT WORLD EVENT in 17 s". */
	UPROPERTY()
	TObjectPtr<UTextBlock> WorldEventText;

	/** --- Diagnostic + prompt ------------------------------------------------------ */

	/** Persistence status. Hidden for normal play while persistence is Ready (no "loaded seq" wall). */
	UPROPERTY()
	TObjectPtr<UTextBlock> PersistText;

	/** Contextual interact prompt, bottom-centre above the shortcut hint. */
	UPROPERTY()
	TObjectPtr<UTextBlock> PromptText;

	/** Small centre reticle dot; tinted amber while an interactable is under the aim (T-247). */
	UPROPERTY()
	TObjectPtr<UBorder> ReticleDot;

	/** Dark backing square behind the reticle dot so it reads on bright ground (T-247). */
	UPROPERTY()
	TObjectPtr<UBorder> ReticleBack;

	/** Dark pill that floats over the traced interactable and names it (T-247). */
	UPROPERTY()
	TObjectPtr<UBorder> TargetMarkerPanel;

	UPROPERTY()
	TObjectPtr<UTextBlock> TargetMarkerText;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> ReticleSlot;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> ReticleBackSlot;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> TargetMarkerSlot;

	/** One-line shortcut hint at the foot of the left column ("[F1] Controls | [Esc] Settings ..."). */
	UPROPERTY()
	TObjectPtr<UTextBlock> HintText;

	/** Replicated server counters; only visible when the run uses -lfautotest. */
	UPROPERTY()
	TObjectPtr<UTextBlock> NetTestText;

	/** Canvas slots of the screen-anchored widgets (positioned by UpdateAnchoredLayout). */
	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> PromptSlot;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> BannerSlot;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> ToastSlot;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> ControlsSlot;

	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> ArchiveSlot;
};
