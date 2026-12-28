#pragma once

#include "CoreMinimal.h"

/**
 * Client-side presentation settings (never replicated, never gameplay state).
 *
 * Mouse-look sensitivity is stored in GGameUserSettingsIni under [LFAccessibility]
 * LookSensitivity - the same section the HUD scale uses. It only scales this client's look
 * input (ALivingFrontierCharacter::TurnAtRate / LookUpAtRate); it has no effect on
 * server-authoritative state.
 *
 * The pure helpers are static so Unreal automation tests can exercise them without a widget.
 */
struct LFGAMEPLAY_API FLFClientSettings
{
	/** Allowed range and default for LookSensitivity (a multiplier on the base look speed). */
	static constexpr float MinLookSensitivity = 0.25f;
	static constexpr float MaxLookSensitivity = 2.5f;
	static constexpr float DefaultLookSensitivity = 1.0f;

	/** Presets offered by the settings panel. */
	static constexpr float SlowLookSensitivity = 0.5f;
	static constexpr float FastLookSensitivity = 1.75f;

	/** Base multiplier applied to Turn / LookUp axis values before sensitivity. */
	static constexpr float BaseLookMultiplier = 2.2f;

	/** Clamps to [MinLookSensitivity, MaxLookSensitivity]; NaN becomes the default. */
	static float ClampLookSensitivity(float Value);

	/** Effective look multiplier for a sensitivity: BaseLookMultiplier * clamped value. */
	static float GetLookMultiplierFor(float Sensitivity);

	/** Human-readable label for the settings panel, e.g. "1.00x (default)", "0.50x (slow)". */
	static FString DescribeLookSensitivity(float Sensitivity);

	/** Reads [LFAccessibility] LookSensitivity from GGameUserSettingsIni (default 1.0, clamped). */
	static float GetLookSensitivity();

	/** Clamps, writes and flushes [LFAccessibility] LookSensitivity to GGameUserSettingsIni. */
	static void SetLookSensitivity(float NewSensitivity);

	/** Sound-volume range and presets (0 = muted .. 1 = full). Stored in [LFAudio] SfxVolume. */
	static constexpr float MinSfxVolume = 0.0f;
	static constexpr float MaxSfxVolume = 1.0f;
	static constexpr float DefaultSfxVolume = 1.0f;
	static constexpr float LowSfxVolume = 0.35f;

	/** Clamps to [MinSfxVolume, MaxSfxVolume]; NaN becomes the default. */
	static float ClampSfxVolume(float Value);

	/** "Muted", "35%", "100%": label for the settings panel. */
	static FString DescribeSfxVolume(float Volume);

	/** Reads [LFAudio] SfxVolume from GGameUserSettingsIni (default 1.0, clamped). */
	static float GetSfxVolume();

	/** Clamps, writes and flushes [LFAudio] SfxVolume to GGameUserSettingsIni. */
	static void SetSfxVolume(float NewVolume);
};
