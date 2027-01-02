#include "LFMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LFAccountSubsystem.h"
#include "LFGameplay.h"
#include "LFPlayerController.h"

namespace
{
	const TCHAR* LFMenuDefaultMap = TEXT("LandingBasin");
	const TCHAR* LFMenuJoinAddress = TEXT("127.0.0.1:7777");

	FString OptionLabel(const FString& Name, int32 Level)
	{
		return FString::Printf(TEXT("%s   -   Level %d"), *Name, Level);
	}
}

void ULFMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MainMenuRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MainMenuPanel"));
	Panel->SetBrushColor(FLinearColor(0.015f, 0.03f, 0.05f, 0.965f));
	Panel->SetPadding(FMargin(26.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MainMenuBox"));
	Panel->SetContent(Box);
	LFApplyFramedGlassPanel(WidgetTree, Root, Panel);

	auto AddText = [this](UVerticalBox* Parent, const FString& Text, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Parent->AddChildToVerticalBox(Block);
		return Block;
	};

	auto AddButton = [this](UVerticalBox* Parent, const FString& Label, int32 FontSize = 14) -> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* LabelBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelBlock->SetText(FText::FromString(Label));
		FSlateFontInfo Font = LabelBlock->GetFont();
		Font.Size = FontSize;
		LabelBlock->SetFont(Font);
		LabelBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.03f, 0.04f)));
		Button->AddChild(LabelBlock);
		Parent->AddChildToVerticalBox(Button);
		return Button;
	};

	AddText(Box, TEXT("THE LIVING FRONTIER"), 30, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(Box, TEXT("Landing Basin - an alien frontier that remembers"), 12, FLinearColor(0.95f, 0.9f, 0.55f));

	// --- Account section -------------------------------------------------------------
	AccountSummaryText = AddText(Box, TEXT(""), 11, FLinearColor(0.78f, 0.86f, 0.92f));

	SignInBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SignInBox"));
	Box->AddChildToVerticalBox(SignInBox);
	AddText(SignInBox, TEXT("Sign in to save pilots on a real account, or stay a guest."), 10, FLinearColor(0.62f, 0.72f, 0.8f));

	EmailBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("AccountEmailBox"));
	LFApplyDarkInputStyle(EmailBox);
	EmailBox->SetHintText(FText::FromString(TEXT("Email address")));
	SignInBox->AddChildToVerticalBox(EmailBox);

	PasswordBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("AccountPasswordBox"));
	LFApplyDarkInputStyle(PasswordBox);
	PasswordBox->SetHintText(FText::FromString(TEXT("Password (at least 8 characters)")));
	PasswordBox->SetIsPassword(true);
	SignInBox->AddChildToVerticalBox(PasswordBox);

	SignInButton = AddButton(SignInBox, TEXT("Sign in or create account"), 12);
	SignInButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnSignInClicked);

	AccountBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AccountBox"));
	Box->AddChildToVerticalBox(AccountBox);
	AddText(AccountBox, TEXT("Your pilots"), 11, FLinearColor(0.86f, 0.92f, 0.96f));

	CharacterCombo = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("CharacterCombo"));
	AccountBox->AddChildToVerticalBox(CharacterCombo);
	CharacterCombo->OnSelectionChanged.AddDynamic(this, &ULFMainMenuWidget::OnCharacterSelectionChanged);

	NewPilotBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("NewPilotNameBox"));
	LFApplyDarkInputStyle(NewPilotBox);
	NewPilotBox->SetHintText(FText::FromString(TEXT("New pilot name (1-32 characters)")));
	AccountBox->AddChildToVerticalBox(NewPilotBox);

	CreatePilotButton = AddButton(AccountBox, TEXT("Create pilot"), 12);
	CreatePilotButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnCreatePilotClicked);

	SignOutButton = AddButton(AccountBox, TEXT("Sign out"), 10);
	SignOutButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnSignOutClicked);

	AccountStatusText = AddText(Box, TEXT(""), 10, FLinearColor(0.95f, 0.75f, 0.45f));

	AddText(Box, TEXT(""), 6, FLinearColor::White);

	// --- World verbs -----------------------------------------------------------------
	AddText(Box, TEXT("Host a co-op world on this machine, join the local server, or play solo."), 11, FLinearColor(0.8f, 0.86f, 0.9f));
	UButton* HostButton = AddButton(Box, TEXT("Host world (listen server)"), 13);
	HostButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnHostClicked);
	UButton* JoinButton = AddButton(Box, FString::Printf(TEXT("Join local server (%s)"), LFMenuJoinAddress), 13);
	JoinButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnJoinClicked);
	UButton* OfflineButton = AddButton(Box, TEXT("Continue offline (single player)"), 13);
	OfflineButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnOfflineClicked);
	UButton* QuitButton = AddButton(Box, TEXT("Quit to desktop"), 13);
	QuitButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnQuitClicked);

	AddText(Box, TEXT("WASD move | Mouse look | Shift sprint | E interact | F scan | B build | X demolish"), 10, FLinearColor(0.6f, 0.68f, 0.74f));
AddText(Box, TEXT("I inventory | M map | C crafting | O social | K sheet | N settlements | J archive | T trade | Enter chat | Esc settings"), 10, FLinearColor(0.6f, 0.68f, 0.74f));

	// Start closed; ALFPlayerController::OpenMainMenu calls SetMenuOpen(true) once it has set
	// the input mode and cursor.
	SetVisibility(ESlateVisibility::Collapsed);
	RefreshAccountPanel();
	UE_LOG(LogLFGameplay, Log, TEXT("LF MainMenu: constructed (account/pilot + Host / Join / Offline / Quit)"));
}

void ULFMainMenuWidget::SetMenuOpen(bool bOpen)
{
	bMenuOpen = bOpen;
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bOpen)
	{
		RefreshAccountPanel();
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LF MainMenu: %s"), bOpen ? TEXT("open") : TEXT("closed"));
}

void ULFMainMenuWidget::SetAccountStatus(const FString& Text, bool bError)
{
	if (AccountStatusText)
	{
		AccountStatusText->SetText(FText::FromString(Text));
		AccountStatusText->SetColorAndOpacity(FSlateColor(bError
			? FLinearColor(0.98f, 0.45f, 0.38f)
			: FLinearColor(0.6f, 0.86f, 0.66f)));
	}
}

FString ULFMainMenuWidget::FriendlyAuthError(const FString& Error)
{
	if (Error.Contains(TEXT("401")))
	{
		return TEXT("Sign-in failed: the email or password is wrong.");
	}
	if (Error.Contains(TEXT("429")))
	{
		return TEXT("Sign-in failed: too many attempts - wait a moment and try again.");
	}
	if (Error.Contains(TEXT("no response")) || Error.Contains(TEXT("socket error")) || Error.Contains(TEXT("not connected")))
	{
		return TEXT("Cannot reach the account server. Is the local backend running?");
	}
	return Error.IsEmpty() ? FString(TEXT("Sign-in failed.")) : Error;
}

void ULFMainMenuWidget::RefreshAccountPanel()
{
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	const bool bSignedIn = Account && Account->IsSignedIn();

	if (SignInBox)
	{
		SignInBox->SetVisibility(bSignedIn ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (AccountBox)
	{
		AccountBox->SetVisibility(bSignedIn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (AccountSummaryText)
	{
		AccountSummaryText->SetText(FText::FromString(bSignedIn
			? FString::Printf(TEXT("Signed in as %s. Pick a pilot, then enter the frontier."), *Account->GetEmail())
			: FString(TEXT("Not signed in: Host / Join / Continue use a local guest pilot (dev bridge)."))));
	}
	if (SignInButton)
	{
		SignInButton->SetIsEnabled(!bBusy);
	}
	if (CreatePilotButton)
	{
		CreatePilotButton->SetIsEnabled(bSignedIn && !bBusy);
	}
	if (SignOutButton)
	{
		SignOutButton->SetIsEnabled(bSignedIn && !bBusy);
	}

	CharacterOptionIndex.Reset();
	if (CharacterCombo && bSignedIn)
	{
		CharacterCombo->ClearOptions();
		const TArray<FLFCharacterSummary>& Characters = Account->GetCharacters();
		FString SelectedLabel;
		for (int32 Index = 0; Index < Characters.Num(); ++Index)
		{
			const FLFCharacterSummary& Summary = Characters[Index];
			const FString Label = OptionLabel(Summary.Name, Summary.Level);
			CharacterCombo->AddOption(Label);
			CharacterOptionIndex.Add(Label, Index);
			if (Summary.CharacterId == Account->GetSelectedCharacterId())
			{
				SelectedLabel = Label;
			}
		}
		if (Characters.Num() == 0)
		{
			CharacterCombo->AddOption(TEXT("No pilots yet - create one below"));
			CharacterCombo->SetSelectedIndex(-1);
		}
		else if (!SelectedLabel.IsEmpty())
		{
			CharacterCombo->SetSelectedOption(SelectedLabel);
		}
		else
		{
			CharacterCombo->SetSelectedIndex(-1);
		}
	}
}

bool ULFMainMenuWidget::CanEnterWorld() const
{
	const ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account || !Account->IsSignedIn())
	{
		return true; // guest / dev bridge
	}
	return Account->HasSelectedCharacter();
}

void ULFMainMenuWidget::OnSignInClicked()
{
	if (bBusy)
	{
		return;
	}
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account)
	{
		SetAccountStatus(TEXT("Account services are unavailable."), true);
		return;
	}
	const FString Email = EmailBox ? EmailBox->GetText().ToString().TrimStartAndEnd() : FString();
	const FString Password = PasswordBox ? PasswordBox->GetText().ToString() : FString();

	bBusy = true;
	SetAccountStatus(TEXT("Signing in ..."), false);
	RefreshAccountPanel();

	TWeakObjectPtr<ULFMainMenuWidget> WeakThis(this);
	Account->SignIn(Email, Password, [WeakThis](bool bOk, const FString& Error)
	{
		ULFMainMenuWidget* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		if (!bOk)
		{
			Self->bBusy = false;
			Self->SetAccountStatus(FriendlyAuthError(Error), true);
			Self->RefreshAccountPanel();
			return;
		}
		if (Self->PasswordBox)
		{
			Self->PasswordBox->SetText(FText::GetEmpty());
		}
		Self->SetAccountStatus(TEXT("Signed in. Loading your pilots ..."), false);
		ULFAccountSubsystem* SignedIn = ULFAccountSubsystem::Get(Self);
		if (SignedIn)
		{
			SignedIn->RefreshCharacters([WeakThis](bool bListOk, const FString& ListError)
			{
				ULFMainMenuWidget* Inner = WeakThis.Get();
				if (!Inner)
				{
					return;
				}
				Inner->bBusy = false;
				if (!bListOk)
				{
					Inner->SetAccountStatus(FString::Printf(TEXT("Signed in, but the pilot list failed: %s"), *ListError), true);
				}
				else
				{
					ULFAccountSubsystem* Current = ULFAccountSubsystem::Get(Inner);
					Inner->SetAccountStatus(Current && Current->GetCharacters().Num() > 0
						? TEXT("Pick a pilot, or create a new one.")
						: TEXT("No pilots yet - enter a name and create your first pilot."), false);
				}
				Inner->RefreshAccountPanel();
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(Inner->GetOwningPlayer()))
				{
					PC->RefreshAccountSession();
				}
			});
		}
	});
}

void ULFMainMenuWidget::OnCreatePilotClicked()
{
	if (bBusy)
	{
		return;
	}
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account || !Account->IsSignedIn())
	{
		SetAccountStatus(TEXT("Sign in first."), true);
		return;
	}
	const FString Name = NewPilotBox ? NewPilotBox->GetText().ToString().TrimStartAndEnd() : FString();
	if (Name.IsEmpty() || Name.Len() > 32)
	{
		SetAccountStatus(TEXT("The pilot name must be 1-32 characters."), true);
		return;
	}

	bBusy = true;
	SetAccountStatus(TEXT("Creating pilot ..."), false);
	RefreshAccountPanel();

	TWeakObjectPtr<ULFMainMenuWidget> WeakThis(this);
	Account->CreateCharacter(Name, [WeakThis](bool bOk, const FString& Error)
	{
		ULFMainMenuWidget* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->bBusy = false;
		if (!bOk)
		{
			Self->SetAccountStatus(FString::Printf(TEXT("Could not create the pilot: %s"), *Error), true);
			Self->RefreshAccountPanel();
			return;
		}
		if (Self->NewPilotBox)
		{
			Self->NewPilotBox->SetText(FText::GetEmpty());
		}
		Self->SetAccountStatus(TEXT("Pilot created and selected."), false);
		Self->RefreshAccountPanel();
		if (ALFPlayerController* PC = Cast<ALFPlayerController>(Self->GetOwningPlayer()))
		{
			PC->RefreshAccountSession();
		}
	});
}

void ULFMainMenuWidget::OnSignOutClicked()
{
	if (bBusy)
	{
		return;
	}
	if (ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this))
	{
		Account->SignOut();
	}
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->ClearAccountSession();
	}
	SetAccountStatus(TEXT("Signed out. You are back on the local guest pilot."), false);
	RefreshAccountPanel();
}

void ULFMainMenuWidget::OnCharacterSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account || !Account->IsSignedIn())
	{
		return;
	}
	const int32* Found = CharacterOptionIndex.Find(SelectedItem);
	if (!Found)
	{
		return;
	}
	const TArray<FLFCharacterSummary>& Characters = Account->GetCharacters();
	if (!Characters.IsValidIndex(*Found))
	{
		return;
	}
	const FLFCharacterSummary& Summary = Characters[*Found];
	Account->SelectCharacter(Summary.CharacterId, Summary.Name);
	if (SelectionType != ESelectInfo::Direct)
	{
		SetAccountStatus(FString::Printf(TEXT("Selected pilot %s."), *Summary.Name), false);
		if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
		{
			PC->RefreshAccountSession();
		}
	}
}

void ULFMainMenuWidget::OnHostClicked()
{
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!CanEnterWorld())
	{
		SetAccountStatus(TEXT("Select or create a pilot before entering the world."), true);
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->RefreshAccountSession();
	}
	// Re-enter the basin as a listen server. Net mode becomes NM_ListenServer so the menu is
	// not re-shown by the new PlayerController. The account session lives on the GameInstance
	// subsystem and is handed to the new controller via the "Acct-" login name.
	UGameplayStatics::OpenLevel(World, FName(LFMenuDefaultMap), true, TEXT("listen"));
}

void ULFMainMenuWidget::OnJoinClicked()
{
	if (!CanEnterWorld())
	{
		SetAccountStatus(TEXT("Select or create a pilot before joining a world."), true);
		return;
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ALFPlayerController* LFPC = Cast<ALFPlayerController>(PC))
		{
			LFPC->RefreshAccountSession();
		}
		// Same route the console 'open <host>:<port>' command uses. The menu does not reappear:
		// after the travel this world is NM_Client.
		PC->ClientTravel(LFMenuJoinAddress, TRAVEL_Absolute);
	}
}

void ULFMainMenuWidget::OnOfflineClicked()
{
	if (!CanEnterWorld())
	{
		SetAccountStatus(TEXT("Select or create a pilot before entering the world."), true);
		return;
	}
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->RefreshAccountSession();
		PC->CloseMainMenu();
	}
}

void ULFMainMenuWidget::OnQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
