#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "LFLocalPlayer.generated.h"

/**
 * Local player with a persistent nickname.
 *
 * Why: the engine gives every client connection a machine-generated nickname
 * ("<ComputerName>-<GUID>") because ULocalPlayer::GetNickname() falls back to the platform
 * nickname. ULocalPlayer::SpawnPlayActor / UPendingNetGame put that nickname into the login URL
 * as ?Name=<nickname>, the server makes it the PlayerState display name, and the game's dev
 * account bridge (KI-018) keys the Nakama account and the character on that name. A reconnecting
 * client therefore got a brand-new identity and a brand-new character (KI-030, 2026-12-28).
 *
 * This override returns a single stable id for this installation, stored in the per-user
 * GameUserSettings ini on first use ("Pilot-<8 hex>", <= 20 chars because the server truncates
 * the Name option to 20 characters). The host and every client on this machine share that id;
 * a reconnect - same process or a new one - presents the same identity and loads the same
 * character.
 *
 * This is a dev-grade fix: the id lives in local user settings and is not authenticated. The
 * production fix is an account-backed identity (KI-018) - the nickname hook is the seam where
 * that would be replaced.
 */
UCLASS()
class LFGAMEPLAY_API ULFLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetNickname() const override;

	/** The stable nickname this installation uses (reads or creates the stored value). */
	static FString GetOrCreateIdentity();
};
