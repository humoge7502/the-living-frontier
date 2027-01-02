#include "LFMapWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "EngineUtils.h"
#include "LFDiscoverySite.h"
#include "LFStructure.h"
#include "LFVendorTerminal.h"
#include "GameFramework/PlayerController.h"
#include "LivingFrontierCharacter.h"

namespace
{
	/** Side of the square plan, in slate units. */
	constexpr float LFMapSize = 440.f;
	/** The map covers radius +/- this many cm around the basin origin (seeded sites reach 17,500). */
	constexpr float LFMapWorldRadius = 18000.f;
	/** Number of numbered site markers the plan can show (the basin seeds nine sites). */
	constexpr int32 LFMapMaxMarkers = 16;

	/** World X/Y -> plan pixels (north = +Y up). Positions beyond the basin are clamped. */
	FVector2D ProjectToMap(const FVector& WorldPos)
	{
		const float Half = LFMapSize * 0.5f;
		const float Scale = Half / LFMapWorldRadius;
		const FVector2D P(Half + WorldPos.X * Scale, Half - WorldPos.Y * Scale);
		return FVector2D(FMath::Clamp(P.X, 8.f, LFMapSize - 8.f), FMath::Clamp(P.Y, 8.f, LFMapSize - 8.f));
	}
}

void ULFMapWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MapRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MapPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MapBox"));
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

	AddText(TEXT("SURVEY MAP"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("M closes this panel. Numbered markers are sites you charted; ? = nearest uncharted signal; S = structure, B = Aether Beacon, V = supply kiosk, P = other player; YOU is your position."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	SummaryText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));

	// Fixed-size plan: SizeBox gives the CanvasPanel a size, the Border paints the basin field.
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MapSize"));
	SizeBox->SetWidthOverride(LFMapSize);
	SizeBox->SetHeightOverride(LFMapSize);
	Box->AddChildToVerticalBox(SizeBox);

	UBorder* MapFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MapFrame"));
	MapFrame->SetBrushColor(FLinearColor(0.05f, 0.09f, 0.11f, 1.f));
	MapFrame->SetPadding(FMargin(2.f));
	SizeBox->SetContent(MapFrame);

	MapCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MapCanvas"));
	MapFrame->SetContent(MapCanvas);

	auto MakeMarker = [this](const FString& Text, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		if (UCanvasPanelSlot* MarkerSlot = MapCanvas->AddChildToCanvas(Label))
		{
			MarkerSlot->SetAnchors(FAnchors(0.f, 0.f));
			MarkerSlot->SetAlignment(FVector2D(0.f, 0.f));
			MarkerSlot->SetAutoSize(true);
			MarkerSlot->SetPosition(FVector2D(0.f, 0.f));
		}
		Label->SetVisibility(ESlateVisibility::Collapsed);
		return Label;
	};

	// Player first, so site markers sit above it if they overlap.
	PlayerLabel = MakeMarker(TEXT("YOU"), 12, FLinearColor(0.45f, 0.95f, 1.f));

	for (int32 i = 0; i < LFMapMaxMarkers; ++i)
	{
		SiteLabels.Add(MakeMarker(FString::FromInt(i + 1), 11, FLinearColor(1.f, 0.9f, 0.45f)));
	}

	UnchartedLabel = MakeMarker(TEXT("?"), 12, FLinearColor(1.f, 0.55f, 0.2f));

	// Structures (S) and other players (P): small markers, built at construct time and only repositioned.
	for (int32 i = 0; i < 24; ++i)
	{
		ObjectLabels.Add(MakeMarker(FString(), 11, FLinearColor(0.6f, 1.f, 0.6f)));
	}

	UTextBlock* LegendTitle = AddText(TEXT("SITES & SIGNALS"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	(void)LegendTitle;
	LegendText = AddText(FString(), 11, FLinearColor(0.86f, 0.92f, 0.96f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFMapWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFMapWidget::Refresh(ALivingFrontierCharacter* Character)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!MapCanvas || !Character || !World)
	{
		return;
	}

	const FVector PawnLoc = Character->GetActorLocation();
	TArray<ALFDiscoverySite*> Sites;
	int32 TotalSites = 0;
	float BestUncharted = TNumericLimits<float>::Max();
	ALFDiscoverySite* NearestUncharted = nullptr;
	for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
	{
		++TotalSites;
		if (Character->HasDiscovered(It->SiteId))
		{
			Sites.Add(*It);
		}
		else
		{
			const float Dist = FVector::Dist2D(PawnLoc, It->GetActorLocation());
			if (Dist < BestUncharted)
			{
				BestUncharted = Dist;
				NearestUncharted = *It;
			}
		}
	}

	FString Legend;
	for (int32 i = 0; i < SiteLabels.Num(); ++i)
	{
		UTextBlock* Label = SiteLabels[i];
		if (!Label)
		{
			continue;
		}
		if (i < Sites.Num())
		{
			Label->SetText(FText::FromString(FString::FromInt(i + 1)));
			Label->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(Label->Slot))
			{
				MarkerSlot->SetPosition(ProjectToMap(Sites[i]->GetActorLocation()));
			}
			const int32 Metres = FMath::RoundToInt(FVector::Dist2D(PawnLoc, Sites[i]->GetActorLocation()) / 100.f);
			Legend += FString::Printf(TEXT("%d  %s  -  %d m\n"), i + 1, *Sites[i]->DisplayName.ToString(), Metres);
		}
		else
		{
			Label->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (UnchartedLabel)
	{
		if (NearestUncharted)
		{
			UnchartedLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(UnchartedLabel->Slot))
			{
				MarkerSlot->SetPosition(ProjectToMap(NearestUncharted->GetActorLocation()));
			}
			Legend += FString::Printf(TEXT("?  Nearest uncharted signal  -  %d m\n"),
				FMath::RoundToInt(BestUncharted / 100.f));
		}
		else
		{
			UnchartedLabel->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (LegendText)
	{
		LegendText->SetText(FText::FromString(Legend.IsEmpty()
			? TEXT("No sites charted yet. Craft the Survey Scanner, then scan a beacon.")
			: Legend));
	}

	if (PlayerLabel)
	{
		PlayerLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(PlayerLabel->Slot))
		{
			MarkerSlot->SetPosition(ProjectToMap(PawnLoc));
		}
	}

	// Structures (S) and other players (P): replicated actors only, no server query.
	int32 ObjectIndex = 0;
	int32 StructureCount = 0;
	int32 BeaconCount = 0;
	int32 PlayerCount = 0;
	for (TActorIterator<ALFStructure> It(World); It; ++It)
	{
		if (ObjectIndex >= ObjectLabels.Num()) break;
		UTextBlock* L = ObjectLabels[ObjectIndex];
		if (!L) continue;
		// Aether Beacons get their own marker (B, cyan) so the respawn anchors stand out from the
		// habitats (S, green). Both are replicated ALFStructure state, read-only here.
		const bool bBeacon = It->GetStructureType() == ELFStructureType::Beacon;
		if (bBeacon)
		{
			++BeaconCount;
		}
		L->SetText(FText::FromString(bBeacon ? TEXT("B") : TEXT("S")));
		L->SetColorAndOpacity(FSlateColor(bBeacon ? FLinearColor(0.35f, 0.85f, 1.f) : FLinearColor(0.6f, 1.f, 0.6f)));
		L->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* ObjSlot = Cast<UCanvasPanelSlot>(L->Slot)) { ObjSlot->SetPosition(ProjectToMap(It->GetActorLocation())); }
		++ObjectIndex; ++StructureCount;
	}
	for (FConstPlayerControllerIterator PCIt = World->GetPlayerControllerIterator(); PCIt; ++PCIt)
	{
		APlayerController* PC = PCIt->Get();
		ALivingFrontierCharacter* Other = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
		if (!Other || Other == Character) continue;
		if (ObjectIndex >= ObjectLabels.Num()) break;
		UTextBlock* L = ObjectLabels[ObjectIndex];
		if (!L) continue;
		L->SetText(FText::FromString(TEXT("P")));
		L->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.6f, 1.f)));
		L->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* ObjSlot = Cast<UCanvasPanelSlot>(L->Slot)) { ObjSlot->SetPosition(ProjectToMap(Other->GetActorLocation())); }
		++ObjectIndex; ++PlayerCount;
	}
	// Supply kiosks (V, amber): the two ALFVendorTerminal actors by the workbench (medkit and
	// Ferrite cache), so the map agrees with the HUD compass "supply kiosk N m" fragment.
	for (TActorIterator<ALFVendorTerminal> It(World); It; ++It)
	{
		if (ObjectIndex >= ObjectLabels.Num()) break;
		UTextBlock* L = ObjectLabels[ObjectIndex];
		if (!L) continue;
		L->SetText(FText::FromString(TEXT("V")));
		L->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.75f, 0.25f)));
		L->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* ObjSlot = Cast<UCanvasPanelSlot>(L->Slot)) { ObjSlot->SetPosition(ProjectToMap(It->GetActorLocation())); }
		++ObjectIndex;
	}

	for (int32 i = ObjectIndex; i < ObjectLabels.Num(); ++i)
	{
		if (ObjectLabels[i]) { ObjectLabels[i]->SetVisibility(ESlateVisibility::Collapsed); }
	}
	if (SummaryText)
	{
		SummaryText->SetText(FText::FromString(FString::Printf(TEXT("Charted: %d of %d sites   |   S structures: %d   |   B beacons: %d   |   P other players: %d"), Sites.Num(), TotalSites, StructureCount, BeaconCount, PlayerCount)));
	}
}
