#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "LFMainMenuWidget.generated.h"

class UBorder;
class UVerticalBox;
class UEditableTextBox;
class UComboBoxString;
class UTextBlock;
class UButton;

/**
 * Front-end overlay for a standalone launch of THE LIVING FRONTIER.
 *
 * The packaged game boots straight into LandingBasin as a standalone world. This overlay is the
 * front door: sign in to a real Nakama account (create-or-login by email + password, KI-018),
 * pick or create a pilot (character), then Host a co-op world, Join the local server or Continue
 * offline. A player who does not sign in still gets the original dev-bridge guest path.
 *
 * With an account signed in the Host/Join/Continue verbs require a selected pilot and the
 * server joins that account's Nakama session (ALFPlayerController::ServerProvideAccountSession).
 * The account session lives on the GameInstance subsystem and survives the level travel.
 *
 * It is shown by ALFPlayerController::BeginPlay only when the local controller's world is
 * NM_Standalone and the process was not started with -lfautotest: harness runs (listen server +
 * clients) and the in-game probes must never be blocked by a menu.
 */
UCLASS()
class LFGAMEPLAY_API ULFMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;

	bool IsMenuOpen() const { return bMenuOpen; }
	void SetMenuOpen(bool bOpen);

	/** Re-reads the account subsystem and updates the account/pilot controls. */
	void RefreshAccountPanel();

private:
	UFUNCTION() void OnHostClicked();
	UFUNCTION() void OnJoinClicked();
	UFUNCTION() void OnOfflineClicked();
	UFUNCTION() void OnQuitClicked();

	UFUNCTION() void OnSignInClicked();
	UFUNCTION() void OnCreatePilotClicked();
	UFUNCTION() void OnSignOutClicked();
	UFUNCTION() void OnCharacterSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	/** True when travel is allowed: guest, or signed in with a selected pilot. */
	bool CanEnterWorld() const;
	void SetAccountStatus(const FString& Text, bool bError);
	static FString FriendlyAuthError(const FString& Error);

	UPROPERTY()
	TObjectPtr<UBorder> Panel;

	UPROPERTY()
	TObjectPtr<UVerticalBox> SignInBox;

	UPROPERTY()
	TObjectPtr<UVerticalBox> AccountBox;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> EmailBox;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> PasswordBox;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> NewPilotBox;

	UPROPERTY()
	TObjectPtr<UButton> SignInButton;

	UPROPERTY()
	TObjectPtr<UButton> CreatePilotButton;

	UPROPERTY()
	TObjectPtr<UButton> SignOutButton;

	UPROPERTY()
	TObjectPtr<UComboBoxString> CharacterCombo;

	UPROPERTY()
	TObjectPtr<UTextBlock> AccountSummaryText;

	UPROPERTY()
	TObjectPtr<UTextBlock> AccountStatusText;

	/** Display label of each dropdown entry -> index into the subsystem's character list. */
	TMap<FString, int32> CharacterOptionIndex;

	bool bMenuOpen = false;
	bool bBusy = false;
};
