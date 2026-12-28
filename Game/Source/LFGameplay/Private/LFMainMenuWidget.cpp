#include "LFMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LFGameplay.h"
#include "LFPlayerController.h"

namespace
{
	const TCHAR* LFMenuDefaultMap = TEXT("LandingBasin");
	const TCHAR* LFMenuJoinAddress = TEXT("127.0.0.1:7777");
}

void ULFMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MainMenuRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MainMenuPanel"));
	Panel->SetBrushColor(FLinearColor(0.015f, 0.03f, 0.05f, 0.96f));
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

	auto AddText = [this, Box](const FString& Text, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Box->AddChildToVerticalBox(Block);
		return Block;
	};

	auto AddButton = [this, Box](const FString& Label) -> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* LabelBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelBlock->SetText(FText::FromString(Label));
		FSlateFontInfo Font = LabelBlock->GetFont();
		Font.Size = 14;
		LabelBlock->SetFont(Font);
		LabelBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.03f, 0.04f)));
		Button->AddChild(LabelBlock);
		Box->AddChildToVerticalBox(Button);
		return Button;
	};

	AddText(TEXT("THE LIVING FRONTIER"), 30, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("Landing Basin - an alien frontier that remembers"), 12, FLinearColor(0.95f, 0.9f, 0.55f));
	AddText(TEXT("Host a co-op world on this machine, or join the local server."), 11, FLinearColor(0.8f, 0.86f, 0.9f));
	AddText(TEXT(""), 6, FLinearColor::White);

	UButton* HostButton = AddButton(TEXT("Host world (listen server)"));
	HostButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnHostClicked);
	UButton* JoinButton = AddButton(FString::Printf(TEXT("Join local server (%s)"), LFMenuJoinAddress));
	JoinButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnJoinClicked);
	UButton* OfflineButton = AddButton(TEXT("Continue offline (single player)"));
	OfflineButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnOfflineClicked);
	UButton* QuitButton = AddButton(TEXT("Quit to desktop"));
	QuitButton->OnClicked.AddDynamic(this, &ULFMainMenuWidget::OnQuitClicked);

	AddText(TEXT("WASD move | Mouse look | Shift sprint | E interact | F scan | B build | X demolish"), 10, FLinearColor(0.6f, 0.68f, 0.74f));
	AddText(TEXT("I inventory | M map | J archive | T trade | Enter chat | Esc settings"), 10, FLinearColor(0.6f, 0.68f, 0.74f));

	// Start closed; ALFPlayerController::OpenMainMenu calls SetMenuOpen(true) once it has set
	// the input mode and cursor.
	SetVisibility(ESlateVisibility::Collapsed);
	UE_LOG(LogLFGameplay, Log, TEXT("LF MainMenu: constructed (Host / Join / Offline / Quit)"));
}

void ULFMainMenuWidget::SetMenuOpen(bool bOpen)
{
	bMenuOpen = bOpen;
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	UE_LOG(LogLFGameplay, Log, TEXT("LF MainMenu: %s"), bOpen ? TEXT("open") : TEXT("closed"));
}

void ULFMainMenuWidget::OnHostClicked()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// Re-enter the basin as a listen server. Net mode becomes NM_ListenServer so the menu is
	// not re-shown by the new PlayerController.
	UGameplayStatics::OpenLevel(World, FName(LFMenuDefaultMap), true, TEXT("listen"));
}

void ULFMainMenuWidget::OnJoinClicked()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		// Same route the console 'open <host>:<port>' command uses. The menu does not reappear:
		// after the travel this world is NM_Client.
		PC->ClientTravel(LFMenuJoinAddress, TRAVEL_Absolute);
	}
}

void ULFMainMenuWidget::OnOfflineClicked()
{
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->CloseMainMenu();
	}
}

void ULFMainMenuWidget::OnQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
