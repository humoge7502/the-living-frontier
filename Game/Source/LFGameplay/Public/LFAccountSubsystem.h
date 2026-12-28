#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LFAccountSubsystem.generated.h"

class ULFNakamaClient;

/** One entry of the character-selection list (summary only; the save document is loaded by the server). */
USTRUCT()
struct LFGAMEPLAY_API FLFCharacterSummary
{
	GENERATED_BODY()

	UPROPERTY()
	FString CharacterId;

	UPROPERTY()
	FString Name;

	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	int32 Xp = 0;

	UPROPERTY()
	int32 Seq = 0;
};

/**
 * Per-process account session for the front-end (menu) and for handing the session to the game.
 *
 * Lives on the GameInstance so it survives the level travel from the menu into the basin. The
 * front-end signs in against Nakama over HTTP (create-or-login by email + password, KI-018); the
 * Nakama session token is then kept in memory only. The server-side persistence component joins
 * that same session with ULFNakamaClient::AuthenticateWithSession and stores the character under
 * the real account instead of the dev name bridge. Tokens are never written to disk.
 */
UCLASS()
class LFGAMEPLAY_API ULFAccountSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Game-instance subsystem for the world context's game instance, or null. */
	static ULFAccountSubsystem* Get(const UObject* WorldContextObject);

	bool IsSignedIn() const { return bSignedIn && !AuthToken.IsEmpty(); }
	const FString& GetEmail() const { return Email; }
	const FString& GetUserId() const { return UserId; }
	const FString& GetAuthToken() const { return AuthToken; }

	const TArray<FLFCharacterSummary>& GetCharacters() const { return Characters; }
	const FString& GetSelectedCharacterId() const { return SelectedCharacterId; }
	const FString& GetSelectedCharacterName() const { return SelectedCharacterName; }
	bool HasSelectedCharacter() const { return !SelectedCharacterId.IsEmpty(); }

	/** Creates the account if needed and opens the session. OnDone runs on the game thread. */
	void SignIn(const FString& InEmail, const FString& InPassword, TFunction<void(bool, const FString&)> OnDone);

	/** Reloads lf_list_characters for the signed-in account. */
	void RefreshCharacters(TFunction<void(bool, const FString&)> OnDone);

	/** lf_create_character with a validated display name; selects the new character on success. */
	void CreateCharacter(const FString& Name, TFunction<void(bool, const FString&)> OnDone);

	/** Picks one of the listed characters (the id must be one the backend returned). */
	void SelectCharacter(const FString& InCharacterId, const FString& InName);

	void SignOut();

	virtual void Deinitialize() override;

private:
	UPROPERTY()
	TObjectPtr<ULFNakamaClient> Client;

	FString Email;
	FString UserId;
	FString AuthToken;
	bool bSignedIn = false;

	TArray<FLFCharacterSummary> Characters;
	FString SelectedCharacterId;
	FString SelectedCharacterName;
};
