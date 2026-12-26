#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LFBackendConfig.generated.h"

/**
 * Backend connection settings, read from Game/Config/DefaultGame.ini.
 *
 * Values are development defaults that match docker-compose.yml. The server key here is the
 * local dev key only; a shipped build must not carry a privileged key (Documentation/SECURITY.md).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Living Frontier Backend"))
class LFGAMEPLAY_API ULFBackendConfig : public UObject
{
	GENERATED_BODY()

public:
	/** Nakama base URL, scheme included. */
	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	FString NakamaBaseUrl = TEXT("http://127.0.0.1:7350");

	/** Nakama server key used for the dev authentication bridge. */
	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	FString NakamaServerKey = TEXT("defaultkey");

	/** Master switch. When false the game runs exactly as before, purely in memory. */
	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	bool bEnablePersistence = true;

	/** Seconds of quiet after a change before it is written. */
	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	float SaveDebounceSeconds = 2.0f;

	/**
	 * Dev-only account bridge: until the account UI exists, each player maps to a deterministic
	 * account derived from their player identity. Documented as temporary in CURRENT_STATUS.md.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Backend|Dev")
	FString DevEmailDomain = TEXT("livingfrontier.local");

	UPROPERTY(Config, EditAnywhere, Category = "Backend|Dev")
	FString DevPassword = TEXT("local-dev-password");
};
