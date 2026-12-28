#include "LFLocalPlayer.h"

#include "Engine/GameInstance.h"
#include "LFAccountSubsystem.h"
#include "LFGameplay.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Guid.h"

namespace
{
	const TCHAR* LFIdentitySection = TEXT("LFIdentity");
	const TCHAR* LFIdentityKey = TEXT("Nickname");
	const TCHAR* LFIdentityPrefix = TEXT("Pilot-");
}

FString ULFLocalPlayer::GetOrCreateIdentity()
{
	FString Stored;
	if (GConfig && GConfig->GetString(LFIdentitySection, LFIdentityKey, Stored, GGameUserSettingsIni))
	{
		// Accept only what we generate: 14 chars, safe identifier, <= 20 (the server truncates
		// the login Name option to 20 characters).
		if (Stored.StartsWith(LFIdentityPrefix) && Stored.Len() <= 20)
		{
			bool bSafe = true;
			for (const TCHAR Ch : Stored)
			{
				if (!FChar::IsAlnum(Ch) && Ch != TEXT('-'))
				{
					bSafe = false;
					break;
				}
			}
			if (bSafe)
			{
				return Stored;
			}
		}
		UE_LOG(LogLFGameplay, Warning, TEXT("LF identity: stored nickname '%s' is not a valid Pilot- id; creating a new one."), *Stored);
	}

	const FString Created = FString::Printf(TEXT("%s%s"), LFIdentityPrefix,
		*FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8));
	if (GConfig)
	{
		GConfig->SetString(LFIdentitySection, LFIdentityKey, *Created, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LF identity: created persistent nickname '%s' (stored in the per-user GameUserSettings)."), *Created);
	return Created;
}

FString ULFLocalPlayer::GetNickname() const
{
	// Automated runs (the two-client harness, probes) start several processes on one machine and
	// need them to be distinct players, exactly as before: the engine's per-connection nickname
	// gives each of them a different identity. Real sessions use the stable stored identity so a
	// reconnect loads the same character.
	if (FParse::Param(FCommandLine::Get(), TEXT("lfephemeralidentity")))
	{
		return Super::GetNickname();
	}
	// A signed-in account presents a stable identity derived from its Nakama user id. The "Acct-"
	// prefix tells the server's persistence component that the real account session is on its
	// way (ServerProvideAccountSession) and that the dev name bridge must not be used. The
	// account-scoped character id is chosen separately on the menu; this is only the login name.
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const ULFAccountSubsystem* Account = GameInstance->GetSubsystem<ULFAccountSubsystem>())
		{
			if (Account->IsSignedIn())
			{
				FString CompactUid = Account->GetUserId();
				CompactUid.ReplaceInline(TEXT("-"), TEXT(""));
				if (CompactUid.Len() >= 8)
				{
					const FString AccountIdentity = FString::Printf(TEXT("Acct-%s"), *CompactUid.Left(8).ToUpper());
					UE_LOG(LogLFGameplay, Log, TEXT("LF identity: signing in as %s (account %s)."), *AccountIdentity, *Account->GetEmail());
					return AccountIdentity;
				}
			}
		}
	}
	// ULocalPlayer::SpawnPlayActor / UPendingNetGame place this in the login URL's Name= option.
	const FString Identity = GetOrCreateIdentity();
	UE_LOG(LogLFGameplay, Log, TEXT("LF identity: login nickname '%s'."), *Identity);
	return Identity;
}
