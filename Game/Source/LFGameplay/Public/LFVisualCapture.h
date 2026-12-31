#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFVisualCapture.generated.h"

/**
 * Panel opened for a visual-QA shot. Before the T-212 fix every all-C++ widget rendered an empty
 * Slate spacer, so every panel gets at least one captured frame (UMG render regression guard).
 */
enum class ELFCapturePanel : uint8
{
	None = 0,
	Inventory,
	Map,
	Crafting,
	Social,
	CharacterSheet,
	Settlement,
	Mission,
	Settings,
	Trade,
	Chat,
	MainMenu,
	Guild,
	Market,
	ControlsHelp
};

/**
 * Development-only visual QA harness (PHASE 12/19: "inspect the game visually").
 *
 * Spawned by ALivingFrontierGameMode when the process runs with `-lfvisualqa`. It flies a
 * camera through a fixed set of vantage points over the landing basin, requests a screenshot
 * at each, and then exits, so visual quality can be checked from images instead of assumed
 * from a successful build.
 *
 * Requires a real renderer: launch WITHOUT -nullrhi or every shot comes back blank.
 * Inert without the switch: no actor, no ticking, nothing to strip before release.
 */
UCLASS()
class LFGAMEPLAY_API ALFVisualCapture : public AActor
{
	GENERATED_BODY()

public:
	ALFVisualCapture();

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	/** Directory for the PNGs, relative to Game/Saved/Screenshots/Windows. */
	UPROPERTY(EditAnywhere, Category = "LF|VisualQA")
	FString ShotPrefix = TEXT("LFQA");

	/** Seconds to wait at each vantage point before capturing (settles exposure/Lumen). */
	UPROPERTY(EditAnywhere, Category = "LF|VisualQA")
	float DwellSeconds = 2.5f;

	/**
	 * Extra delay before the very first capture. Auto-exposure and Lumen start from a black
	 * frame and ramp up over the first seconds of a session, so a shot taken too early comes
	 * back near-black and reads as a broken scene. Measured 2026-12-26: without this the first
	 * shot was 98% black (mean luma 1.9) while every later shot was correctly exposed.
	 */
	UPROPERTY(EditAnywhere, Category = "LF|VisualQA")
	float StartupDelaySeconds = 8.f;

private:
	/** One camera pose to inspect. */
	struct FShot
	{
		FVector Location;
		FRotator Rotation;
		const TCHAR* Name;
		/** true = composite the UMG HUD into the frame (RequestScreenshot bShowUI). */
		bool bShowUI = false;
		/** ELFCapturePanel value opened for this shot (0 = none; UMG render check). */
		uint8 Panel = 0;
	};

	void Advance();
	/** Closes the previous shot's panel and opens this shot's one (Index < 0 closes only). */
	void ApplyPanel(int32 Index);

	TArray<FShot> Shots;
	int32 ShotIndex = 0;
	float DwellTimer = 0.f;
	bool bShotRequested = false;
	int32 ShotsCaptured = 0;
	/** Elapsed time spent waiting out the exposure ramp before the first capture. */
	float StartupElapsed = 0.f;
	bool bStartupDelayElapsed = false;
};
