#include "LFSocialWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "LivingFrontierCharacter.h"

void ULFSocialWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SocialRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SocialPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SocialBox"));
	Panel->SetContent(Box);
	LFApplyFramedGlassPanel(WidgetTree, Root, Panel);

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

	AddText(TEXT("PLAYERS IN THIS WORLD"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("O closes this panel. Names, level and distance from the replicated player list."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	AddText(TEXT("SOCIAL"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	PlayersText = AddText(FString(), 13, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("Guilds: press G for the Frontier Guilds panel. Friends and parties are not implemented yet."), 10, FLinearColor(0.6f, 0.7f, 0.75f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFSocialWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFSocialWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFSocialWidget::Refresh(ALivingFrontierCharacter* LocalPawn)
{
	if (!PlayersText)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !LocalPawn)
	{
		PlayersText->SetText(FText::FromString(TEXT("No local character yet.")));
		return;
	}

	TArray<FString> Lines;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		const ALivingFrontierCharacter* Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
		if (!Pawn)
		{
			continue;
		}
		const FString Name = PC->PlayerState ? PC->PlayerState->GetPlayerName() : Pawn->GetName();
		const FString Where = (Pawn == LocalPawn)
			? FString(TEXT("you"))
			: FString::Printf(TEXT("%.0f m away"), FVector::Dist(Pawn->GetActorLocation(), LocalPawn->GetActorLocation()) / 100.f);
		Lines.Add(FString::Printf(TEXT("%s   -   level %d   -   %s"), *Name, Pawn->GetProgressionLevel(), *Where));
	}

	if (Lines.Num() == 0)
	{
		PlayersText->SetText(FText::FromString(TEXT("No players found.")));
		return;
	}
	PlayersText->SetText(FText::FromString(FString::Printf(TEXT("%d connected\n\n%s"), Lines.Num(), *FString::Join(Lines, TEXT("\n")))));
}
