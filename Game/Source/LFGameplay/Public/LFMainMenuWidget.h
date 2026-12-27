#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFMainMenuWidget.generated.h"

class UBorder;

/**
 * Front-end overlay for a standalone launch of THE LIVING FRONTIER.
 *
 * The packaged game boots straight into LandingBasin as a standalone world. That is fine for a
 * solo session but gives a new player no way to host a co-op world or connect to one. This
 * overlay offers exactly those three verbs: Host (listen server on this machine), Join the
 * local server (127.0.0.1:7777, the address the harness and the docs use), or continue offline;
 * plus Quit.
 *
 * It is shown by ALFPlayerController::BeginPlay only when the local controller's world is
 * NM_Standalone and the process was not started with -lfautotest: harness runs (listen server +
 * clients) and the in-game probes must never be blocked by a menu. Hosting reloads the level
 * with ?listen (net mode becomes NM_ListenServer) and joining makes the world NM_Client, so the
 * menu does not reappear after either transition.
 */
UCLASS()
class LFGAMEPLAY_API ULFMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	bool IsMenuOpen() const { return bMenuOpen; }
	void SetMenuOpen(bool bOpen);

private:
	UFUNCTION() void OnHostClicked();
	UFUNCTION() void OnJoinClicked();
	UFUNCTION() void OnOfflineClicked();
	UFUNCTION() void OnQuitClicked();

	UPROPERTY()
	TObjectPtr<UBorder> Panel;

	bool bMenuOpen = false;
};
