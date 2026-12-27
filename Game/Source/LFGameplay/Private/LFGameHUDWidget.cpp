#include "LFGameHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "LFAutoTestReporter.h"
#include "LFDiscoverySite.h"
#include "LFPersistenceComponent.h"
#include "LFResourceNode.h"
#include "LFWorkbench.h"
#include "LivingFrontierCharacter.h"

namespace
{
	UTextBlock* MakeLabel(UWidgetTree* Tree, UVerticalBox* Parent, const FString& InitialText)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(FText::FromString(InitialText));
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = 22;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
		Parent->AddChild(Text);
		return Text;
	}
}

void ULFGameHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Root;

	UVerticalBox* Stats = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatsBox"));
	if (UCanvasPanelSlot* StatsSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Stats)))
	{
		StatsSlot->SetAnchors(FAnchors(0.f, 0.f));
		StatsSlot->SetOffsets(FMargin(24.f, 20.f, 0.f, 0.f));
		StatsSlot->SetAutoSize(true);
	}

	FerriteText = MakeLabel(WidgetTree, Stats, TEXT("Ferrite Shard: 0"));
	HealthText = MakeLabel(WidgetTree, Stats, TEXT("Health: 100 / 100"));
	HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.55f, 0.5f)));
	LevelText = MakeLabel(WidgetTree, Stats, TEXT("Level 1 (0 XP)"));
	LevelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.9f, 1.f)));
	CreditsText = MakeLabel(WidgetTree, Stats, TEXT("Credits: 0"));
	CreditsText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.92f, 0.55f)));
	ScannerText = MakeLabel(WidgetTree, Stats, TEXT("Survey Scanner: not crafted"));

	// Journal progress. Shown even at 0/4 so a new player can see there is something to chart
	// before they own the scanner - the objective should be visible before the tool exists.
	JournalText = MakeLabel(WidgetTree, Stats, TEXT("Sites charted: 0"));
	JournalText->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.85f)));

	// Shows where the character's state came from, so a player (or QA) can tell at a glance
	// whether this session is backed by the server or running purely in memory.
	PersistText = MakeLabel(WidgetTree, Stats, FString());
	PersistText->SetColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.75f, 0.8f)));

	// Hidden until -lfautotest spawns the reporter; shows the replicated server counters.
	NetTestText = MakeLabel(WidgetTree, Stats, FString());
	NetTestText->SetColorAndOpacity(FSlateColor(FLinearColor(0.4f, 0.9f, 1.f)));
	NetTestText->SetVisibility(ESlateVisibility::Collapsed);

	UTextBlock* Controls = MakeLabel(WidgetTree, Stats, TEXT("WASD move | Mouse look | Shift sprint | Space jump | E interact"));
	Controls->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.8f, 0.85f)));

	PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptText"));
	{
		FSlateFontInfo Font = PromptText->GetFont();
		Font.Size = 26;
		PromptText->SetFont(Font);
	}
	PromptText->SetColorAndOpacity(FSlateColor(FLinearColor::Yellow));
	PromptText->SetShadowOffset(FVector2D(2.f, 2.f));
	PromptText->SetVisibility(ESlateVisibility::Hidden);
	if (UCanvasPanelSlot* PromptSlot = Cast<UCanvasPanelSlot>(Root->AddChild(PromptText)))
	{
		PromptSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		PromptSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PromptSlot->SetOffsets(FMargin(-250.f, -110.f, 250.f, -70.f));
		PromptSlot->SetAutoSize(false);
	}
}

void ULFGameHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (!Character)
	{
		return;
	}

	FerriteText->SetText(FText::FromString(
		FString::Printf(TEXT("Ferrite Shard: %d"), Character->GetResourceCount(TEXT("FerriteShard")))));
	if (HealthText)
	{
		HealthText->SetText(FText::FromString(
			FString::Printf(TEXT("Health: %d / %d"), Character->GetHealth(), Character->GetMaxHealth())));
	}
	if (CreditsText)
	{
		CreditsText->SetText(FText::FromString(
			FString::Printf(TEXT("Credits: %d"), Character->GetCredits())));
	}
	if (LevelText)
	{
		const int32 ToNext = Character->GetXpToNextLevel();
		LevelText->SetText(FText::FromString(ToNext > 0
			? FString::Printf(TEXT("Level %d  (%d XP to go)"), Character->GetProgressionLevel(), ToNext)
			: FString::Printf(TEXT("Level %d  (max)"), Character->GetProgressionLevel())));
	}
	if (PersistText)
	{
		// The component only exists on the server; clients show the replicated result instead of
		// a status, so hide the line rather than printing a misleading "disabled".
		const ULFPersistenceComponent* Persistence = Character->GetPersistence();
		if (Persistence && Persistence->GetState() != ELFPersistenceState::Disabled)
		{
			PersistText->SetVisibility(ESlateVisibility::HitTestInvisible);
			PersistText->SetText(FText::FromString(
				FString::Printf(TEXT("%s"), *Persistence->GetStatusText())));
		}
		else
		{
			PersistText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	ScannerText->SetText(FText::FromString(Character->HasScanner()
		? TEXT("Survey Scanner: ONLINE (extended interact range)")
		: TEXT("Survey Scanner: not crafted — Workbench needs 3x Ferrite")));

	if (JournalText)
	{
		// Count the sites actually present in the level rather than hard-coding 4, so the
		// denominator stays correct when the basin gains or loses discovery sites.
		int32 TotalSites = 0;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
			{
				++TotalSites;
			}
		}
		JournalText->SetText(FText::FromString(TotalSites > 0
			? FString::Printf(TEXT("Sites charted: %d / %d"), Character->GetDiscoveryCount(), TotalSites)
			: FString::Printf(TEXT("Sites charted: %d"), Character->GetDiscoveryCount())));
	}

	AActor* Target = Character->TraceInteractTarget();
	FString Prompt;
	if (Cast<ALFResourceNode>(Target))
	{
		Prompt = TEXT("[E] Harvest Ferrite");
	}
	else if (Cast<ALFWorkbench>(Target))
	{
		Prompt = Character->HasScanner() ? TEXT("Survey Scanner already crafted") : TEXT("[E] Craft Survey Scanner (3x Ferrite)");
	}

	// Survey prompt takes precedence over the hand-interact prompt: if the player is looking at
	// something chartable that is the more interesting verb, and the two traces run over
	// different ranges so both can be true at once.
	if (Character->HasScanner())
	{
		if (ALFDiscoverySite* Site = Cast<ALFDiscoverySite>(Character->TraceScannableTarget()))
		{
			Prompt = Character->HasDiscovered(Site->SiteId)
				? FString::Printf(TEXT("%s — already charted"), *Site->DisplayName.ToString())
				: FString::Printf(TEXT("[F] Survey: %s"), *Site->DisplayName.ToString());
		}
	}

	PromptText->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	if (!Prompt.IsEmpty())
	{
		PromptText->SetText(FText::FromString(Prompt));
	}

	// -lfautotest: display the server-authored counters. A client shows values it cannot write.
	if (NetTestText)
	{
		const ALFAutoTestReporter* Reporter = Cast<ALFAutoTestReporter>(
			UGameplayStatics::GetActorOfClass(GetWorld(), ALFAutoTestReporter::StaticClass()));
		if (Reporter)
		{
			NetTestText->SetVisibility(ESlateVisibility::HitTestInvisible);
			NetTestText->SetText(FText::FromString(FString::Printf(
				TEXT("NET TEST | server ticks: %d | harvests: %d | authority: %d pass / %d fail"),
				Reporter->ServerTicks, Reporter->ServerHarvests,
				Reporter->AuthorityChecksPassed, Reporter->AuthorityChecksFailed)));
		}
	}
}
