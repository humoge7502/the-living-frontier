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
	/**
	 * Nakama host, without a scheme.
	 *
	 * Deliberately not a full URL: UE's config parser strips everything after "//" in a value,
	 * so "http://127.0.0.1:7350" reaches the game as "http:" and every request fails with the
	 * misleading libcurl error "Could not resolve host: v2". Host + port + scheme compose the
	 * URL in code, where nothing can silently truncate it.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	FString NakamaHost = TEXT("127.0.0.1");

	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	int32 NakamaPort = 7350;

	/** Plain http for local development; production must terminate TLS in front of Nakama. */
	UPROPERTY(Config, EditAnywhere, Category = "Backend")
	bool bUseTls = false;

	/** Returns the composed base URL the client expects. */
	FString BuildBaseUrl() const;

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
