#include "LFCharacterSheetWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "LFStructure.h"
#include "LFDiscoverySite.h"
#include "LFMissionComponent.h"
#include "LFPersistenceComponent.h"
#include "LivingFrontierCharacter.h"

void ULFCharacterSheetWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SheetRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SheetPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SheetBox"));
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

	AddText(TEXT("CHARACTER SHEET"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("K closes this panel. Every value is replicated server state."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	AddText(TEXT("STATS"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	StatsText = AddText(FString(), 13, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("EQUIPMENT"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	EquipmentText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("CONSUMABLES"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	ConsumablesText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("RESPAWN"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	RespawnText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFCharacterSheetWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFCharacterSheetWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFCharacterSheetWidget::Refresh(ALivingFrontierCharacter* Character)
{
	if (!StatsText || !EquipmentText || !ConsumablesText || !RespawnText)
	{
		return;
	}

	if (!Character)
	{
		StatsText->SetText(FText::FromString(TEXT("No local character yet.")));
		EquipmentText->SetText(FText::FromString(TEXT("-")));
		ConsumablesText->SetText(FText::FromString(TEXT("-")));
		RespawnText->SetText(FText::FromString(TEXT("-")));
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	const FString Pilot = PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : Character->GetName();
	const int32 ToNext = Character->GetXpToNextLevel();

	FString Stats;
	Stats += FString::Printf(TEXT("Pilot: %s\n"), *Pilot);
	Stats += FString::Printf(TEXT("Health: %d / %d\n"), Character->GetHealth(), Character->GetMaxHealth());
	Stats += FString::Printf(TEXT("Stamina: %.0f / %.0f\n"), Character->GetStamina(), Character->GetMaxStamina());
	Stats += FString::Printf(TEXT("Level: %d  (%d XP to next)\n"), Character->GetProgressionLevel(), ToNext);
	Stats += FString::Printf(TEXT("Credits: %d\n"), Character->GetCredits());
	Stats += FString::Printf(TEXT("Structures built: %d\n"), Character->GetStructuresBuilt());
	Stats += FString::Printf(TEXT("Contracts completed: %d / %d\n"),
		Character->GetCompletedMissions().Num(), ULFMissionComponent::GetMissionDefs().Num());
	// Show the denominator like the HUD does, so the sheet says how much is left to chart.
	int32 SheetTotalSites = 0;
	if (UWorld* SheetWorld = Character->GetWorld())
	{
		for (TActorIterator<ALFDiscoverySite> It(SheetWorld); It; ++It)
		{
			++SheetTotalSites;
		}
	}
	Stats += SheetTotalSites > 0
		? FString::Printf(TEXT("Sites charted: %d / %d\n"), Character->GetDiscoveryCount(), SheetTotalSites)
		: FString::Printf(TEXT("Sites charted: %d\n"), Character->GetDiscoveryCount());
	StatsText->SetText(FText::FromString(Stats));

	EquipmentText->SetText(FText::FromString(Character->HasScanner()
		? TEXT("Survey Scanner  -  extends interact / scan reach to 6.5 m")
		: TEXT("(no equipment crafted yet - the Survey Scanner needs 3 Ferrite Shard at a workbench)")));

	ConsumablesText->SetText(FText::FromString(FString::Printf(
		TEXT("Field Medkit: %d / 5  -  press H to heal 40 health (craft: 2 Ferrite Shard at a workbench)"),
		Character->GetResourceCount(FName(TEXT("Medkit"))))));

	// Respawn anchor readout: the same selection DieAndRespawn makes on the server - the nearest
	// standing Aether Beacon owned by this character, else the basin spawn. Read from the
	// replicated ALFStructure state (OwnerId / type / construction-complete), presentation only.
	const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(
		Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
	int32 OwnedBeacons = 0;
	float NearestBeaconDist = -1.f;
	if (UWorld* World = Character->GetWorld())
	{
		for (TActorIterator<ALFStructure> It(World); It; ++It)
		{
			const ALFStructure* Beacon = *It;
			if (!Beacon || !Beacon->IsConstructionComplete() || Beacon->GetStructureType() != ELFStructureType::Beacon
				|| Beacon->GetOwnerId() != OwnerId)
			{
				continue;
			}
			++OwnedBeacons;
			const float Dist = FVector::Dist2D(Beacon->GetActorLocation(), Character->GetActorLocation());
			if (NearestBeaconDist < 0.f || Dist < NearestBeaconDist)
			{
				NearestBeaconDist = Dist;
			}
		}
	}
	if (OwnedBeacons > 0)
	{
		RespawnText->SetText(FText::FromString(FString::Printf(
			TEXT("Aether Beacon: you respawn beside your nearest one (%d standing; closest %.0f m away)."),
			OwnedBeacons, NearestBeaconDist / 100.f)));
	}
	else
	{
		RespawnText->SetText(FText::FromString(
			TEXT("Basin spawn: no Aether Beacon of yours stands. Shift+B builds one for 5 Ferrite Shard.")));
	}
}
