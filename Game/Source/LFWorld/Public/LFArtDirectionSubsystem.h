#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFArtDirectionSubsystem.generated.h"

class APostProcessVolume;
class ALFArtCapture;

/**
 * Additive, presentation-only art-direction layer for THE LIVING FRONTIER
 * visual-quality transformation (2026-12-31).
 *
 * Lane ownership: this subsystem owns the global post-process grade and is the
 * activation point for the LFART visual-regression capture. It deliberately does
 * NOT generate terrain, foliage, rocks or crystals and does NOT drive the sun /
 * day-night cycle - those stay with the code-generated art pipeline and
 * ALFDayCycle. It is a tickable WorldSubsystem so it activates with no edit to
 * GameMode, the map or any existing file, keeping it isolated from parallel art
 * work in the same tree.
 *
 * Safety: the rig is only built for real game worlds with a renderer. Editor /
 * asset worlds, commandlets and -nullrhi headless runs are skipped, so the
 * headless authority / 29-gate harness is unaffected.
 */
UCLASS()
class LFWORLD_API ULFArtDirectionSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ FTickableGameObject / UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { return TStatId(); }

	/** Restrained gameplay grade (readability first). Safe to call from tooling. */
	void ApplyGameplayGrade();

	/** True once the persistent gameplay post volume has been created. */
	bool IsRigReady() const { return bRigReady; }

private:
	/** Spawn the persistent, unbound post-process volume that carries the grade. */
	void EnsureRig();

	/** One persistent gameplay grade volume (never mutates another agent's actors). */
	UPROPERTY()
	TObjectPtr<APostProcessVolume> GradeVolume = nullptr;

	bool bRigReady = false;
	bool bArtCaptureSpawned = false;
};
