#include "LFGameHUDWidget.h"
#include "LFGameplay.h"

#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "LFAutoTestReporter.h"
#include "LFClientSettings.h"
#include "LFWidgetStyle.h"
#include "LFDiscoverySite.h"
#include "LFPersistenceComponent.h"
#include "LFMissionComponent.h"
#include "LFStructure.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "LFResourceNode.h"
#include "LFWorkbench.h"
#include "LFVendorTerminal.h"
#include "LFWorldEventDirector.h"
#include "LivingFrontierCharacter.h"
#include "Sound/SoundBase.h"

namespace
{
	/**
	 * Width of the left HUD column in UMG logical pixels: every panel body and every bar is
	 * this wide, and panel text wraps at this width, so the three panels share one right edge.
	 * 380 was chosen after the T-246 visual review: at 280 the font-16 lines wrapped every
	 * ~22 characters (Craft the Survey Scanner took four lines).
	 */
	constexpr float LFBarWidth = 380.f;

	/**
	 * Central premium survey-instrument palette for the all-C++ HUD.
	 * Tokens mirror Documentation/VISUAL_OVERHAUL/01_ART_DIRECTION.md §11 so the
	 * HUD, capture grade and art direction share one visual language.
	 */
	namespace LFUI
	{
		const FLinearColor PanelBg      = FLinearColor(0.024f, 0.040f, 0.056f, 0.84f); // deep teal-black glass
		const FLinearColor PanelFrame   = FLinearColor(0.38f, 0.85f, 1.00f, 0.80f);  // crisp cyan hairline
		const FLinearColor TextPrimary  = FLinearColor(0.91f, 0.96f, 0.98f, 1.0f);   // cool off-white
		const FLinearColor AccentCyan   = FLinearColor(0.34f, 0.86f, 1.00f, 1.0f);
		const FLinearColor Health       = FLinearColor(1.00f, 0.36f, 0.30f, 0.98f);
		const FLinearColor Stamina      = FLinearColor(0.42f, 0.85f, 0.60f, 0.98f);
		const FLinearColor Xp           = FLinearColor(0.34f, 0.86f, 1.00f, 0.98f);
		const FLinearColor Track        = FLinearColor(0.014f, 0.021f, 0.029f, 0.95f);
	}

	UFont* LoadHudFont()
	{
		static UFont* CachedFont = nullptr;
		static bool bTriedLoad = false;
		if (!bTriedLoad)
		{
			bTriedLoad = true;
			static const TCHAR* CandidatePaths[] = {
				TEXT("/Game/UI/Fonts/LF_HudFont.LF_HudFont"),
				TEXT("/Game/UI/Fonts/Rajdhani-SemiBold.Rajdhani-SemiBold"),
				TEXT("/Game/UI/Fonts/Rajdhani-Medium.Rajdhani-Medium"),
				TEXT("/Game/UI/Fonts/Rajdhani-Regular.Rajdhani-Regular"),
			};
			for (const TCHAR* Path : CandidatePaths)
			{
				CachedFont = LoadObject<UFont>(nullptr, Path);
				if (CachedFont)
				{
					break;
				}
			}
		}
		return CachedFont;
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FString& InitialText, int32 FontSize)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(FText::FromString(InitialText));
		FSlateFontInfo Font = Text->GetFont();
		if (UFont* HudFont = LoadHudFont())
		{
			Font.FontObject = HudFont;
		}
		Font.Size = FontSize;
		Font.LetterSpacing = 1;
		// 1px dark glyph outline: labels can sit over bright sky, pale props and lit terrain.
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.72f);
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(LFUITheme::TextPrimary));
		Text->SetShadowOffset(FVector2D(1.f, 1.f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.55f));
		return Text;
	}

	UImage* MakeIconImage(UWidgetTree* Tree, const TCHAR* IconName, float IconSize, const FLinearColor& Tint)
	{
		UTexture2D* IconTexture = LoadObject<UTexture2D>(
			nullptr, *FString::Printf(TEXT("/Game/Art/UI/Icons/%s.%s"), IconName, IconName));
		UImage* Icon = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		if (IconTexture)
		{
			Icon->SetBrushFromTexture(IconTexture, false);
		}
		FSlateBrush Brush = Icon->GetBrush();
		Brush.ImageSize = FVector2D(IconSize, IconSize);
		Icon->SetBrush(Brush);
		Icon->SetColorAndOpacity(Tint);
		Icon->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		return Icon;
	}

	/** Creates a top-aligned icon + text row and returns the text block for later updates. */
	UTextBlock* MakeIconLabel(UWidgetTree* Tree, UPanelWidget* Parent, const TCHAR* IconName,
		const FString& InitialText, int32 FontSize, const FLinearColor& Tint, float IconSize = 18.f)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();

		USizeBox* IconBox = Tree->ConstructWidget<USizeBox>();
		IconBox->SetWidthOverride(IconSize + 3.f);
		IconBox->SetHeightOverride(IconSize + 3.f);
		IconBox->SetContent(MakeIconImage(Tree, IconName, IconSize, Tint));
		if (UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(IconBox))
		{
			IconSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			IconSlot->SetVerticalAlignment(VAlign_Top);
			IconSlot->SetPadding(FMargin(0.f, 2.f, 7.f, 0.f));
		}

		UTextBlock* Text = MakeText(Tree, InitialText, FontSize);
		if (UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(Text))
		{
			TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TextSlot->SetVerticalAlignment(VAlign_Top);
		}

		Parent->AddChild(Row);
		return Text;
	}

	UTextBlock* MakeLabel(UWidgetTree* Tree, UPanelWidget* Parent, const FString& InitialText, int32 FontSize = 18)
	{
		UTextBlock* Text = MakeText(Tree, InitialText, FontSize);
		Parent->AddChild(Text);
		return Text;
	}

	/** Adds a child to a vertical box with a bottom gap and left alignment. */
	UVerticalBoxSlot* AddRow(UVerticalBox* Box, UWidget* Child, float BottomPad)
	{
		if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(Box->AddChild(Child)))
		{
			RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BottomPad));
			RowSlot->SetHorizontalAlignment(HAlign_Left);
			return RowSlot;
		}
		return nullptr;
	}

	/** Dark translucent panel with a vertical body; appended to the HUD column. */
	UBorder* MakePanel(UWidgetTree* Tree, UVerticalBox* Column, UVerticalBox*& OutBody)
	{
		UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(LFUITheme::CyanFrame);
		Panel->SetPadding(FMargin(1.5f));
		Panel->SetHorizontalAlignment(HAlign_Left);
		Panel->SetVerticalAlignment(VAlign_Top);
		if (UVerticalBoxSlot* PanelSlot = Cast<UVerticalBoxSlot>(Column->AddChild(Panel)))
		{
			PanelSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
			PanelSlot->SetHorizontalAlignment(HAlign_Left);
		}
		OutBody = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		// Fixed content width: without it each panel auto-sized to its own longest line and the
		// column had ragged right edges (T-246 visual review).
		USizeBox* BodyBox = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BodyBox->SetWidthOverride(LFBarWidth);
		BodyBox->SetContent(OutBody);
		UBorder* InnerPanel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	InnerPanel->SetBrushColor(LFUITheme::GlassBg);
	InnerPanel->SetPadding(FMargin(12.f, 8.f));
	InnerPanel->SetContent(BodyBox);
	Panel->SetContent(InnerPanel);
		return Panel;
	}

	/**
	 * A track + fill bar of fixed logical width. The fill is a UBorder inside a small canvas
	 * whose width is set fractionally each tick by SetBarFill - no dependence on the engine's
	 * default progress-bar style, which is a light gray brush that washed out on these panels.
	 * Returns the fill border.
	 */
	UBorder* MakeBar(UWidgetTree* Tree, UVerticalBox* Parent, float Height,
		const FLinearColor& TrackColor, const FLinearColor& FillColor)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(LFBarWidth);
		Box->SetHeightOverride(Height);
		AddRow(Parent, Box, 5.f);

		UCanvasPanel* Canvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Box->SetContent(Canvas);

		UBorder* Track = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Track->SetBrushColor(TrackColor);
		if (UCanvasPanelSlot* TrackSlot = Canvas->AddChildToCanvas(Track))
		{
			TrackSlot->SetAnchors(FAnchors(0.f, 0.f));
			TrackSlot->SetOffsets(FMargin(0.f, 0.f, LFBarWidth, Height));
		}

		UBorder* Fill = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Fill->SetBrushColor(FillColor);
		if (UCanvasPanelSlot* FillSlot = Canvas->AddChildToCanvas(Fill))
		{
			FillSlot->SetAnchors(FAnchors(0.f, 0.f));
			FillSlot->SetOffsets(FMargin(0.f, 0.f, LFBarWidth, Height));
			FillSlot->SetZOrder(1);
		}
		return Fill;
	}

	void SetBarFill(UBorder* Fill, float Height, float Fraction)
	{
		if (UCanvasPanelSlot* FillSlot = Fill ? Cast<UCanvasPanelSlot>(Fill->Slot) : nullptr)
		{
			const float Clamped = FMath::Clamp(Fraction, 0.f, 1.f);
			FillSlot->SetOffsets(FMargin(0.f, 0.f, LFBarWidth * Clamped, Height));
		}
	}
}

float ULFGameHUDWidget::GetHudScale()
{
	float Scale = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("LFAccessibility"), TEXT("HudScale"), Scale, GGameUserSettingsIni);
	}
	return FMath::Clamp(Scale, 0.75f, 2.f);
}

void ULFGameHUDWidget::SetHudScale(float NewScale)
{
	const float Clamped = FMath::Clamp(NewScale, 0.75f, 2.f);
	if (GConfig)
	{
		GConfig->SetFloat(TEXT("LFAccessibility"), TEXT("HudScale"), Clamped, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void ULFGameHUDWidget::ApplyHudScaleNow()
{
	AppliedHudScale = GetHudScale();
	SetRenderTransformPivot(FVector2D(0.f, 0.f));
	SetRenderScale(FVector2D(AppliedHudScale, AppliedHudScale));
	// Re-place the anchored widgets for the new scale right away (the probe reads state in the
	// same frame it applies the scale; waiting for the next tick would leave one frame off).
	UpdateAnchoredLayout(LastLayoutSize, true);
}

void ULFGameHUDWidget::ApplySfxVolumeNow()
{
	if (AmbienceComponent)
	{
		AmbienceComponent->SetVolumeMultiplier(0.35f * FLFClientSettings::GetSfxVolume());
	}
	if (MusicComponent)
	{
		MusicComponent->SetVolumeMultiplier(0.22f * FLFClientSettings::GetSfxVolume());
	}
}

void ULFGameHUDWidget::ApplyHudScaleIfChanged()
{
	const float Wanted = GetHudScale();
	if (!FMath::IsNearlyEqual(Wanted, AppliedHudScale))
	{
		AppliedHudScale = Wanted;
		SetRenderTransformPivot(FVector2D(0.f, 0.f));
		SetRenderScale(FVector2D(Wanted, Wanted));
	}
}

void ULFGameHUDWidget::UpdateAnchoredLayout(const FVector2D& LocalSize, bool bForce)
{
	if (LocalSize.X < 1.f || LocalSize.Y < 1.f)
	{
		return;
	}
	if (!bForce && LocalSize.Equals(LastLayoutSize, 0.5f) && FMath::IsNearlyEqual(LastLayoutScale, AppliedHudScale, 0.001f))
	{
		return;
	}
	LastLayoutSize = LocalSize;
	LastLayoutScale = AppliedHudScale;

	// The widget renders at AppliedHudScale around its top-left corner, so the logical canvas
	// is the screen divided by the scale. Placing the anchored widgets in those logical pixels
	// keeps them at the intended screen position for every scale (1.0 normal, 1.3 large).
	const float S = FMath::Max(0.25f, AppliedHudScale);
	const float LW = LocalSize.X / S;
	const float LH = LocalSize.Y / S;

	auto Place = [](UCanvasPanelSlot* Target, float X, float Y, float W, float H)
	{
		if (!Target)
		{
			return;
		}
		Target->SetAnchors(FAnchors(0.f, 0.f));
		Target->SetAlignment(FVector2D(0.f, 0.f));
		Target->SetAutoSize(false);
		// Non-stretched canvas slots (SConstraintCanvas): Offset.Right/Bottom are the widget's
		// SIZE in logical pixels and Offset.Left/Top is the position (minus alignment * size).
		// Passing far-edge coordinates here made the controls overlay 1080 px wide and pinned
		// to the bottom-right corner (T-246 second capture).
		Target->SetOffsets(FMargin(X, Y, W, H));
	};

	// Interact prompt: bottom-centre, just above the lower edge.
	Place(PromptSlot, (LW - 640.f) * 0.5f, LH - 100.f, 640.f, 44.f);
	// Centre reticle: dark 8x8 backing with the 4x4 dot centred on it.
	Place(ReticleBackSlot, (LW - 8.f) * 0.5f, (LH - 8.f) * 0.5f, 8.f, 8.f);
	Place(ReticleSlot, (LW - 4.f) * 0.5f, (LH - 4.f) * 0.5f, 4.f, 4.f);
	// World-event banner: top-centre.
	Place(BannerSlot, (LW - 600.f) * 0.5f, 10.f, 600.f, 34.f);
	// Discovery / respawn / private-message toast: upper-centre.
	Place(ToastSlot, (LW - 760.f) * 0.5f, LH * 0.16f, 760.f, 140.f);
	// Full-screen overlays: centred in the logical canvas.
	Place(ControlsSlot, (LW - 800.f) * 0.5f, FMath::Max(8.f, (LH - 540.f) * 0.5f), 800.f, 540.f);
	Place(ArchiveSlot, (LW - 820.f) * 0.5f, FMath::Max(8.f, (LH - 580.f) * 0.5f), 820.f, 580.f);
}

void ULFGameHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Root;

	// Left column: three compact dark panels + a shortcut hint. All top-left anchored, so the
	// accessibility HUD scale grows it down/right exactly like the old HUD did.
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HudColumn"));
	if (UCanvasPanelSlot* ColumnSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Column)))
	{
		ColumnSlot->SetAnchors(FAnchors(0.f, 0.f));
		ColumnSlot->SetOffsets(FMargin(20.f, 14.f, 0.f, 0.f));
		ColumnSlot->SetAutoSize(true);
	}

	// --- VITALS panel --------------------------------------------------------------
	UVerticalBox* VitalsBody = nullptr;
	MakePanel(WidgetTree, Column, VitalsBody);

	{
		UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		{
			USizeBox* HeaderBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			HeaderBox->SetWidthOverride(LFBarWidth);
			HeaderBox->SetContent(HeaderRow);
			AddRow(VitalsBody, HeaderBox, 2.f);
		}

		LevelText = MakeText(WidgetTree, TEXT("LV 1  |  XP 0 / 100"), 19);
		LevelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.9f, 1.f)));
		if (UHorizontalBoxSlot* SlotL = HeaderRow->AddChildToHorizontalBox(LevelText))
		{
			SlotL->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			SlotL->SetHorizontalAlignment(HAlign_Left);
		}
		UImage* CreditsIcon = MakeIconImage(WidgetTree, TEXT("T_Icon_Credits"), 18.f,
			FLinearColor(0.95f, 0.85f, 0.45f, 1.f));
		if (UHorizontalBoxSlot* CreditsIconSlot = HeaderRow->AddChildToHorizontalBox(CreditsIcon))
		{
			CreditsIconSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			CreditsIconSlot->SetVerticalAlignment(VAlign_Center);
			CreditsIconSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		}
		CreditsText = MakeText(WidgetTree, TEXT("CREDITS 0"), 19);
		CreditsText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.85f, 0.45f)));
		if (UHorizontalBoxSlot* SlotR = HeaderRow->AddChildToHorizontalBox(CreditsText))
		{
			SlotR->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			SlotR->SetHorizontalAlignment(HAlign_Right);
			SlotR->SetVerticalAlignment(VAlign_Center);
		}
	}

	// XP bar: thin cyan line under the header row.
	XpBarFill = MakeBar(WidgetTree, VitalsBody, 5.f,
		LFUI::Track, LFUI::Xp);

	HealthText = MakeIconLabel(WidgetTree, VitalsBody, TEXT("T_Icon_Health"),
		TEXT("HEALTH 100 / 100"), 16, FLinearColor(1.f, 0.42f, 0.36f, 1.f));
	HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.62f, 0.58f)));
	HealthBarFill = MakeBar(WidgetTree, VitalsBody, 12.f,
		LFUI::Track, LFUI::Health);

	StaminaText = MakeIconLabel(WidgetTree, VitalsBody, TEXT("T_Icon_Stamina"),
		TEXT("STAMINA 100 / 100"), 16, FLinearColor(0.50f, 0.95f, 0.68f, 1.f));
	StaminaText->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.9f, 0.6f)));
	StaminaBarFill = MakeBar(WidgetTree, VitalsBody, 8.f,
		LFUI::Track, LFUI::Stamina);

	FerriteText = MakeIconLabel(WidgetTree, VitalsBody, TEXT("T_Icon_Ferrite"),
		TEXT("Ferrite 0  |  Medkit 0"), 16, FLinearColor(0.72f, 0.92f, 1.0f, 1.f));
	FerriteText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.96f, 0.98f)));

	ScannerText = MakeIconLabel(WidgetTree, VitalsBody, TEXT("T_Icon_Scanner"),
		TEXT("Scanner: not crafted"), 15, FLinearColor(0.45f, 0.88f, 0.82f, 1.f), 17.f);
	ScannerText->SetColorAndOpacity(FSlateColor(FLinearColor(0.62f, 0.86f, 0.82f)));
	ScannerText->SetAutoWrapText(true);
	ScannerText->SetWrapTextAt(LFBarWidth - 34.f);

	// --- NAVIGATION panel ----------------------------------------------------------
	UVerticalBox* NavBody = nullptr;
	MakePanel(WidgetTree, Column, NavBody);

	HeadingText = MakeIconLabel(WidgetTree, NavBody, TEXT("T_Icon_Compass"),
		TEXT("HEADING  N 000"), 16, FLinearColor(0.55f, 0.86f, 1.0f, 1.f));
	HeadingText->SetColorAndOpacity(FSlateColor(FLinearColor(0.78f, 0.88f, 0.98f)));

	CompassText = MakeLabel(WidgetTree, NavBody, TEXT(""), 15);
	CompassText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.8f, 0.9f)));
	CompassText->SetAutoWrapText(true);
	CompassText->SetWrapTextAt(LFBarWidth);

	JournalText = MakeIconLabel(WidgetTree, NavBody, TEXT("T_Icon_Location"),
		TEXT("SITES  0 charted"), 15, FLinearColor(0.55f, 0.95f, 0.85f, 1.f), 17.f);
	JournalText->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.85f)));

	// --- OBJECTIVES panel ----------------------------------------------------------
	UVerticalBox* ObjectivesBody = nullptr;
	MakePanel(WidgetTree, Column, ObjectivesBody);

	ObjectivesText = MakeIconLabel(WidgetTree, ObjectivesBody, TEXT("T_Icon_Objective"),
		TEXT("OBJECTIVES"), 15, FLinearColor(0.72f, 1.0f, 0.78f, 1.f), 17.f);
	ObjectivesText->SetColorAndOpacity(FSlateColor(FLinearColor(0.78f, 0.92f, 0.74f)));
	ObjectivesText->SetAutoWrapText(true);
	ObjectivesText->SetWrapTextAt(LFBarWidth - 34.f);

	ContractText = MakeIconLabel(WidgetTree, ObjectivesBody, TEXT("T_Icon_Contract"),
		TEXT(""), 15, FLinearColor(0.96f, 0.86f, 0.55f, 1.f), 17.f);
	ContractText->SetColorAndOpacity(FSlateColor(FLinearColor(0.96f, 0.86f, 0.55f)));
	ContractText->SetAutoWrapText(true);
	ContractText->SetWrapTextAt(LFBarWidth - 34.f);
	ContractText->SetVisibility(ESlateVisibility::Collapsed);

	// --- Diagnostics + shortcut hint (no panel) -------------------------------------
	// Persistence status: only shown when it is NOT the normal Ready state (offline/failed),
	// or under -lfautotest (reporter present) where the sequence number is QA evidence. The old
	// always-on "loaded seq N" line was flagged as debug text on the player-facing HUD.
	PersistText = MakeLabel(WidgetTree, Column, FString(), 13);
	PersistText->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.72f, 0.78f)));
	PersistText->SetVisibility(ESlateVisibility::Collapsed);

	{
		UBorder* HintPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		HintPanel->SetBrushColor(FLinearColor(0.020f, 0.032f, 0.046f, 0.72f));
		HintPanel->SetPadding(FMargin(8.f, 3.f));
		HintPanel->SetHorizontalAlignment(HAlign_Left);
		HintPanel->SetVerticalAlignment(VAlign_Center);
		if (UVerticalBoxSlot* HintSlot = Cast<UVerticalBoxSlot>(Column->AddChild(HintPanel)))
		{
			HintSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			HintSlot->SetHorizontalAlignment(HAlign_Left);
		}
		HintText = MakeLabel(WidgetTree, HintPanel, TEXT("[F1] Controls  |  [Esc] Settings  |  [Enter] Chat"), 14);
		HintText->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.78f, 0.84f)));
	}

	// Hidden until -lfautotest spawns the reporter; shows the replicated server counters.
	NetTestText = MakeLabel(WidgetTree, Column, FString(), 18);
	NetTestText->SetColorAndOpacity(FSlateColor(FLinearColor(0.4f, 0.9f, 1.f)));
	NetTestText->SetVisibility(ESlateVisibility::Collapsed);

	// --- Interact prompt (bottom-centre; positioned by UpdateAnchoredLayout) --------
	PromptText = MakeText(WidgetTree, FString(), 26);
	PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.92f, 0.45f)));
	PromptText->SetShadowOffset(FVector2D(2.f, 2.f));
	PromptText->SetJustification(ETextJustify::Center);
	PromptText->SetVisibility(ESlateVisibility::Hidden);
	PromptSlot = Cast<UCanvasPanelSlot>(Root->AddChild(PromptText));

	// --- Centre reticle + target marker (T-247) -------------------------------------
	// The T-246 image review noted the player had no on-screen aim/affordance feedback: the
	// prompt named the verb but nothing marked WHICH object was targeted. The reticle is a
	// 4x4 dot at screen centre (tinted amber while a target is traced); the marker is a dark
	// pill whose text is placed each tick at the projected screen position of the target.
	// Dark 8x8 backing behind the 4x4 dot: a bare white dot at 0.6 alpha measured only +10 luma
	// on bright ground in the first capture (invisible in play). The back gives it contrast on
	// bright and dark surfaces alike.
	ReticleBack = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ReticleBack"));
	ReticleBack->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	ReticleBackSlot = Cast<UCanvasPanelSlot>(Root->AddChild(ReticleBack));
	ReticleDot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ReticleDot"));
	ReticleDot->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.9f));
	ReticleSlot = Cast<UCanvasPanelSlot>(Root->AddChild(ReticleDot));

	TargetMarkerPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TargetMarkerPanel"));
	TargetMarkerPanel->SetBrushColor(FLinearColor(0.030f, 0.050f, 0.070f, 0.88f));
	TargetMarkerPanel->SetPadding(FMargin(8.f, 2.f));
	TargetMarkerPanel->SetVisibility(ESlateVisibility::Collapsed);
	TargetMarkerSlot = Cast<UCanvasPanelSlot>(Root->AddChild(TargetMarkerPanel));

	TargetMarkerText = MakeText(WidgetTree, FString(), 16);
	TargetMarkerText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.9f, 0.55f)));
	TargetMarkerPanel->SetContent(TargetMarkerText);

	// --- World-event banner (top-centre pill) ---------------------------------------
	WorldEventPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("WorldEventPanel"));
	WorldEventPanel->SetBrushColor(FLinearColor(0.050f, 0.075f, 0.095f, 0.90f));
	WorldEventPanel->SetPadding(FMargin(14.f, 4.f));
	WorldEventPanel->SetHorizontalAlignment(HAlign_Center);
	WorldEventPanel->SetVerticalAlignment(VAlign_Center);
	WorldEventPanel->SetVisibility(ESlateVisibility::Collapsed);
	BannerSlot = Cast<UCanvasPanelSlot>(Root->AddChild(WorldEventPanel));

	WorldEventText = MakeText(WidgetTree, FString(), 18);
	WorldEventText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.82f, 0.38f)));
	WorldEventText->SetJustification(ETextJustify::Center);
	WorldEventPanel->SetContent(WorldEventText);

	// --- Survey archive (J) ---------------------------------------------------------
	// Every discovery site already carries a title and a paragraph of lore; this panel is its
	// reader. Positioned by UpdateAnchoredLayout so it stays centred at any HUD scale.
	ArchivePanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArchivePanel"));
	ArchivePanel->SetBrushColor(FLinearColor(0.018f, 0.032f, 0.046f, 0.97f));
	ArchivePanel->SetPadding(FMargin(24.f, 18.f));
	ArchivePanel->SetHorizontalAlignment(HAlign_Left);
	ArchivePanel->SetVerticalAlignment(VAlign_Top);
	ArchivePanel->SetVisibility(ESlateVisibility::Collapsed);
	ArchiveSlot = Cast<UCanvasPanelSlot>(Root->AddChild(ArchivePanel));

	ArchiveEntries = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ArchiveEntries"));
	ArchivePanel->SetContent(ArchiveEntries);

	ArchiveHeader = MakeLabel(WidgetTree, ArchiveEntries, TEXT("SURVEY ARCHIVE"), 28);
	ArchiveHeader->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.85f)));

	// --- Controls overlay (F1) ------------------------------------------------------
	ControlsPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ControlsPanel"));
	ControlsPanel->SetBrushColor(FLinearColor(0.018f, 0.032f, 0.046f, 0.97f));
	ControlsPanel->SetPadding(FMargin(24.f, 18.f));
	ControlsPanel->SetHorizontalAlignment(HAlign_Left);
	ControlsPanel->SetVerticalAlignment(VAlign_Top);
	ControlsPanel->SetVisibility(ESlateVisibility::Collapsed);
	ControlsSlot = Cast<UCanvasPanelSlot>(Root->AddChild(ControlsPanel));

	UVerticalBox* HelpBody = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ControlsPanel->SetContent(HelpBody);

	{
		UTextBlock* HelpHeader = MakeLabel(WidgetTree, HelpBody, TEXT("CONTROLS    [F1] to close"), 24);
		HelpHeader->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.85f)));

		ControlsBodyText = MakeLabel(WidgetTree, HelpBody, FString(), 14);
		ControlsBodyText->SetColorAndOpacity(FSlateColor(FLinearColor(0.88f, 0.92f, 0.96f)));
		ControlsBodyText->SetAutoWrapText(true);
		ControlsBodyText->SetWrapTextAt(750.f);
		// One short line per key group, hard-wrapped by hand at <= 58 characters: at font 14 the
		// 750 px body fits ~61 characters (UMG glyphs are wider than they look), and letting
		// Slate wrap produced flush-left orphan fragments ("scan", "structure", "K" split from
		// "character") in the T-246 reviews. Line pitch measured 24 slate px at font 15, so the
		// 21 lines at font 14 need ~470 px + header + padding = the 540 px slot height below.
		ControlsBodyText->SetText(FText::FromString(FString::Join(TArray<FString>({
			TEXT("MOVEMENT"),
			TEXT("  WASD move | Mouse look | Shift sprint"),
			TEXT("  Ctrl crouch | Space jump"),
			TEXT(""),
			TEXT("ACTIONS"),
			TEXT("  E interact / harvest / craft / kiosk | F survey scan"),
			TEXT("  H use medkit | B build habitat"),
			TEXT("  Shift+B Aether Beacon | X demolish your structure"),
			TEXT(""),
			TEXT("PANELS"),
			TEXT("  I inventory | M map | C crafting | O players"),
			TEXT("  G guilds | K character | N settlements"),
			TEXT("  L contracts | J archive | T trade | P exchange"),
			TEXT(""),
			TEXT("SOCIAL"),
			TEXT("  Enter chat | /tell <name> <msg>"),
			TEXT("  /reply <msg> | /mute <name>"),
			TEXT(""),
			TEXT("SYSTEM"),
			TEXT("  Esc settings | F1 this help"),
		}), TEXT("\n"))));
	}

	// --- Discovery / respawn / PM toast (upper-centre) ------------------------------
	DiscoveryToastText = MakeText(WidgetTree, FString(), 22);
	DiscoveryToastText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 1.f, 0.95f)));
	DiscoveryToastText->SetShadowOffset(FVector2D(2.f, 2.f));
	DiscoveryToastText->SetAutoWrapText(true);
	DiscoveryToastText->SetJustification(ETextJustify::Center);
	DiscoveryToastText->SetVisibility(ESlateVisibility::Collapsed);
	ToastSlot = Cast<UCanvasPanelSlot>(Root->AddChild(DiscoveryToastText));

	// --- Audio ---------------------------------------------------------------------
	// Original synthesized set (Art/Source/generate_audio.py -> import_audio.py). Loaded by path so
	// a missing asset is silent rather than a hard failure.
	DiscoveryChimeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_DiscoveryChime.S_DiscoveryChime"));
	HarvestSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Harvest.S_Harvest"));
	BuildSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Build.S_Build"));
	HurtSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Hurt.S_Hurt"));
	CraftSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Craft.S_Craft"));
	AmbienceSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Ambience.S_Ambience"));
	if (AmbienceSound)
	{
		// One looping drone for the life of the HUD. SpawnSound2D on the widget's world context
		// plays for the local player only, which is what an ambience bed should do.
		AmbienceComponent = UGameplayStatics::SpawnSound2D(this, AmbienceSound, 0.35f * FLFClientSettings::GetSfxVolume());
	}
	// Music bed (T-169): an original 32 s four-chord pad loop, quieter than the ambience so it sits
	// under it. SfxVolume scales both; Sound: Off silences them.
	MusicSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Music.S_Music"));
	if (MusicSound)
	{
		MusicComponent = UGameplayStatics::SpawnSound2D(this, MusicSound, 0.22f * FLFClientSettings::GetSfxVolume());
	}
}

void ULFGameHUDWidget::ToggleControlsHelp()
{
	if (!ControlsPanel)
	{
		return;
	}
	bControlsHelpOpen = !bControlsHelpOpen;
	ControlsPanel->SetVisibility(bControlsHelpOpen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void ULFGameHUDWidget::ShowDiscoveryToast(const FString& SiteId)
{
	if (!DiscoveryToastText)
	{
		return;
	}

	// Resolve the id to the live site so the toast shows the authored title, lore and reward.
	const ALFDiscoverySite* Site = nullptr;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
		{
			if (It->SiteId.ToString() == SiteId)
			{
				Site = *It;
				break;
			}
		}
	}

	const FString Text = Site
		? FString::Printf(TEXT("SURVEYED  -  %s\n%s\n+%d XP    +%d credits    [J] archive"),
			*Site->DisplayName.ToString(), *Site->Lore.ToString(), Site->XpReward, Site->CreditReward)
		: FString::Printf(TEXT("SURVEYED  -  %s"), *SiteId);

	DiscoveryToastText->SetText(FText::FromString(Text));
	DiscoveryToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	DiscoveryToastRemaining = 6.f;
	DiscoveryToastDuration = 6.f;
	DiscoveryToastText->SetRenderOpacity(0.f);

	const float ChimeVolume = FLFClientSettings::GetSfxVolume();
	if (DiscoveryChimeSound && ChimeVolume > 0.f)
	{
		UGameplayStatics::PlaySound2D(this, DiscoveryChimeSound, ChimeVolume);
	}
}

void ULFGameHUDWidget::ShowRespawnToast(bool bAtBeacon)
{
	if (!DiscoveryToastText)
	{
		return;
	}
	const FString Text = bAtBeacon
		? FString(TEXT("RESPAWNED at your Aether Beacon\nHealth restored."))
		: FString(TEXT("RESPAWNED at the basin landing site\nHealth restored."));
	DiscoveryToastText->SetText(FText::FromString(Text));
	DiscoveryToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	DiscoveryToastRemaining = 4.f;
	DiscoveryToastDuration = 4.f;
	DiscoveryToastText->SetRenderOpacity(0.f);
	UE_LOG(LogLFGameplay, Log, TEXT("LF HUD: respawn toast shown (%s)"), bAtBeacon ? TEXT("Aether Beacon") : TEXT("basin landing site"));
}

void ULFGameHUDWidget::ShowPrivateMessageToast(const FString& FromName, const FString& Text)
{
	if (!DiscoveryToastText)
	{
		return;
	}
	DiscoveryToastText->SetText(FText::FromString(FormatPrivateMessageToast(FromName, Text)));
	DiscoveryToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	DiscoveryToastRemaining = 5.f;
	DiscoveryToastDuration = 5.f;
	DiscoveryToastText->SetRenderOpacity(0.f);
}

FString ULFGameHUDWidget::FormatPrivateMessageToast(const FString& FromName, const FString& Text)
{
	return FString::Printf(TEXT("PRIVATE MESSAGE from %s\n%s\n[Enter] opens chat"), *FromName, *Text.TrimStartAndEnd());
}

void ULFGameHUDWidget::ToggleArchive()
{
	if (!ArchivePanel)
	{
		return;
	}

	bArchiveOpen = !bArchiveOpen;
	ArchivePanel->SetVisibility(bArchiveOpen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// Force a rebuild next tick: reopening a panel whose cache is still valid after a discovery
	// would show the journal as it was when the panel was last drawn.
	ArchiveCachedCount = -1;
}

void ULFGameHUDWidget::RefreshArchive(ALivingFrontierCharacter* Character)
{
	if (!ArchiveEntries || !ArchiveHeader || !Character)
	{
		return;
	}

	// Drop everything except the header, then rebuild one block per charted site. Done only on
	// open or on a journal change, so this cost is never paid per frame.
	for (UWidget* Child : ArchiveEntries->GetAllChildren())
	{
		if (Child && Child != ArchiveHeader)
		{
			ArchiveEntries->RemoveChild(Child);
		}
	}

	const TArray<FString>& Charted = Character->GetDiscoveries();
	ArchiveHeader->SetText(FText::FromString(Charted.Num() > 0
		? FString::Printf(TEXT("SURVEY ARCHIVE  -  %d site(s) charted    [J] close"), Charted.Num())
		: TEXT("SURVEY ARCHIVE    [J] close")));

	if (Charted.Num() == 0)
	{
		UTextBlock* Empty = MakeLabel(WidgetTree, ArchiveEntries,
			TEXT("Nothing charted yet. Craft the Survey Scanner, then press F while looking at a beacon."), 18);
		Empty->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.75f, 0.8f)));
		return;
	}

	// The journal stores ids, not text: display strings belong to the world and can be revised
	// without rewriting every player's saved journal, so resolve them here.
	TMap<FName, const ALFDiscoverySite*> SitesById;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
		{
			SitesById.Add(It->SiteId, *It);
		}
	}

	for (const FString& SiteId : Charted)
	{
		const ALFDiscoverySite* const* Found = SitesById.Find(FName(*SiteId));

		UTextBlock* Title = MakeLabel(WidgetTree, ArchiveEntries,
			Found ? (*Found)->DisplayName.ToString() : SiteId, 24);
		Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.92f, 0.7f)));

		// A journal entry whose site no longer exists in the level is a content change, not a bug,
		// so say that rather than rendering an empty paragraph.
		UTextBlock* Lore = MakeLabel(WidgetTree, ArchiveEntries, Found
			? (*Found)->Lore.ToString()
			: TEXT("(this site is no longer present in the basin)"), 18);
		Lore->SetColorAndOpacity(FSlateColor(FLinearColor(0.78f, 0.83f, 0.88f)));
		Lore->SetAutoWrapText(true);
		Lore->SetWrapTextAt(760.f);
	}
}

void ULFGameHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ApplyHudScaleIfChanged();
	UpdateAnchoredLayout(MyGeometry.GetLocalSize(), false);

	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (!Character)
	{
		return;
	}

	// Diagnostic (T-204): record the first HUD tick that sees a character, with the respawn
	// count at that moment - tells whether the headless harness ticks the HUD at all and
	// whether the tick starts before or after the server authority respawns (check 14).
	{
		static bool bLoggedFirstTick = false;
		if (!bLoggedFirstTick)
		{
			bLoggedFirstTick = true;
			UE_LOG(LogLFGameplay, Log, TEXT("LF HUD: first tick with character %s (respawn count %d)"),
				*Character->GetName(), Character->GetRespawnCount());
		}
	}

	// --- Vitals --------------------------------------------------------------------
	const int32 FerriteNow = Character->GetResourceCount(TEXT("FerriteShard"));
	const int32 MedkitNow = Character->GetResourceCount(TEXT("Medkit"));
	if (FerriteText)
	{
		FerriteText->SetText(FText::FromString(MedkitNow > 0
			? FString::Printf(TEXT("Ferrite %d  |  Medkit %d  [H]"), FerriteNow, MedkitNow)
			: FString::Printf(TEXT("Ferrite %d  |  Medkit %d"), FerriteNow, MedkitNow)));
	}

	// Harvest tick: the replicated count rising is the one signal every machine shares, so the
	// sound hangs off it rather than off the server-only harvest function (which would leave
	// clients silent). A restored or reset count is never treated as a harvest.
	{
		const int32 FerriteBefore = FerriteCountSeen;
		if (FerriteCountSeen >= 0 && FerriteNow > FerriteCountSeen && HarvestSound)
		{
			const float SfxVolume = FLFClientSettings::GetSfxVolume();
			if (SfxVolume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, HarvestSound, SfxVolume);
			}
		}
		FerriteCountSeen = FerriteNow;

		// Craft tick: a Field Medkit appearing while Ferrite Shard fell is the workbench recipe
		// (2 ferrite -> 1 medkit), not a supply-terminal purchase (which spends credits), and the
		// Survey Scanner turning online is the other crafted item. Both are shared replicated state.
		{
			const bool bCraftedMedkit = MedkitCountSeen >= 0 && MedkitNow > MedkitCountSeen
				&& FerriteBefore >= 0 && FerriteNow < FerriteBefore;
			const int32 ScannerNow = Character->HasScanner() ? 1 : 0;
			const bool bNewScanner = ScannerSeen == 0 && ScannerNow == 1;
			if ((bCraftedMedkit || bNewScanner) && CraftSound)
			{
				const float CraftVolume = FLFClientSettings::GetSfxVolume();
				if (CraftVolume > 0.f)
				{
					UGameplayStatics::PlaySound2D(this, CraftSound, CraftVolume);
				}
			}
			MedkitCountSeen = MedkitNow;
			ScannerSeen = ScannerNow;
		}
	}

	// Build tick: the replicated structures-built count rising means a structure completed. Hanging
	// the sound off this shared count (as the harvest tick does) lets the host and every client
	// hear the build, where a play call in the server-only build path would only reach the host.
	{
		const int32 BuiltNow = Character->GetStructuresBuilt();
		if (StructuresBuiltSeen >= 0 && BuiltNow > StructuresBuiltSeen && BuildSound)
		{
			const float SfxVolume = FLFClientSettings::GetSfxVolume();
			if (SfxVolume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, BuildSound, SfxVolume);
			}
		}
		StructuresBuiltSeen = BuiltNow;
	}

	if (HealthText)
	{
		const int32 HealthNow = Character->GetHealth();
		const int32 MaxHealth = FMath::Max(1, Character->GetMaxHealth());
		const float TargetHealthFraction = static_cast<float>(HealthNow) / static_cast<float>(MaxHealth);
		if (!bBarFractionsInitialized)
		{
			DisplayHealthFraction = TargetHealthFraction;
			DisplayStaminaFraction = 1.f;
			DisplayXpFraction = 0.f;
			bBarFractionsInitialized = true;
		}
		DisplayHealthFraction = FMath::FInterpTo(DisplayHealthFraction, TargetHealthFraction, InDeltaTime, 13.f);
		HealthText->SetText(FText::FromString(FString::Printf(TEXT("HEALTH %d / %d"), HealthNow, MaxHealth)));
		SetBarFill(HealthBarFill, 12.f, DisplayHealthFraction);

		// Damage flash: a fall in the replicated health is the one signal of being hit every
		// machine shares (the damage itself is server-only). The bar and readout blink bright
		// red for a moment so a hit reads even when the player is looking away from the bar.
		if (HealthSeen >= 0 && HealthNow < HealthSeen)
		{
			HealthFlashRemaining = 0.35f;
			const float HurtVolume = FLFClientSettings::GetSfxVolume();
			if (HurtSound && HurtVolume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, HurtSound, HurtVolume);
			}
		}
		HealthSeen = HealthNow;

		if (HealthFlashRemaining > 0.f)
		{
			HealthFlashRemaining -= InDeltaTime;
			HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.15f, 0.1f)));
			if (HealthBarFill)
			{
				HealthBarFill->SetBrushColor(FLinearColor(1.f, 0.18f, 0.12f, 1.f));
			}
		}
		else
		{
			HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.62f, 0.58f)));
			if (HealthBarFill)
			{
				HealthBarFill->SetBrushColor(LFUI::Health);
			}
		}
	}

	// Death/respawn notice (T-179): the replicated RespawnCount rises once per death; the toast
	// says where the character stood back up (the HUD never sees health reach 0 because the
	// server restores it in the same call as the teleport).
	{
		const int32 RespawnNow = Character->GetRespawnCount();
		if (RespawnCountSeen >= 0 && RespawnNow > RespawnCountSeen)
		{
			ShowRespawnToast(Character->WasLastRespawnAtBeacon());
		}
		RespawnCountSeen = RespawnNow;
	}

	if (StaminaText)
	{
		const float StaminaNow = Character->GetStamina();
		const float MaxStamina = FMath::Max(1.f, Character->GetMaxStamina());
		const float TargetStaminaFraction = StaminaNow / MaxStamina;
		DisplayStaminaFraction = FMath::FInterpTo(DisplayStaminaFraction, TargetStaminaFraction, InDeltaTime, 16.f);
		StaminaText->SetText(FText::FromString(FString::Printf(TEXT("STAMINA %.0f / %.0f"), StaminaNow, MaxStamina)));
		SetBarFill(StaminaBarFill, 8.f, DisplayStaminaFraction);
	}

	if (LevelText)
	{
		const int32 Level = Character->GetProgressionLevel();
		const int32 Xp = Character->GetXp();
		const int32 ToNext = Character->GetXpToNextLevel();
		const float TargetXpFraction = ToNext > 0 ? static_cast<float>(Xp) / static_cast<float>(Xp + ToNext) : 1.f;
		DisplayXpFraction = FMath::FInterpTo(DisplayXpFraction, TargetXpFraction, InDeltaTime, 8.f);
		LevelText->SetText(FText::FromString(ToNext > 0
			? FString::Printf(TEXT("LV %d  |  XP %d / %d"), Level, Xp, Xp + ToNext)
			: FString::Printf(TEXT("LV %d  |  MAX"), Level)));
		SetBarFill(XpBarFill, 5.f, DisplayXpFraction);
	}
	if (CreditsText)
	{
		CreditsText->SetText(FText::FromString(FString::Printf(TEXT("CREDITS %d"), Character->GetCredits())));
	}

	if (WorldEventText && WorldEventPanel)
	{
		const ALFWorldEventDirector* Director = ALFWorldEventDirector::Find(this);
		FString EventLine;
		FLinearColor EventColor(0.62f, 0.68f, 0.74f);
		if (Director && Director->IsBloomActive())
		{
			EventLine = FString::Printf(TEXT("WORLD EVENT  -  Aether Bloom: Ferrite yield x2  (%.0f s left)"), Director->GetBloomRemaining());
			EventColor = FLinearColor(1.f, 0.82f, 0.38f);
		}
		else if (Director && Director->IsSalvageRushActive())
		{
			EventLine = FString::Printf(TEXT("WORLD EVENT  -  Salvage Rush: Harvest credits x2  (%.0f s left)"), Director->GetSalvageRemaining());
			EventColor = FLinearColor(1.f, 0.82f, 0.38f);
		}
		else if (Director && Director->GetNextEventIn() > 0.f)
		{
			EventLine = FString::Printf(TEXT("NEXT WORLD EVENT in %.0f s"), Director->GetNextEventIn());
		}
		WorldEventText->SetText(FText::FromString(EventLine));
		WorldEventText->SetColorAndOpacity(FSlateColor(EventColor));
		WorldEventPanel->SetVisibility(EventLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	if (PersistText)
	{
		// Shown for QA runs (reporter present: the sequence number is evidence) and whenever
		// persistence is not in its normal Ready state (offline/failed/loading is useful signal).
		// Hidden for a normal player session once the character is loaded - the old always-on
		// "loaded seq N" line read as debug text.
		const ALFAutoTestReporter* Reporter = Cast<ALFAutoTestReporter>(
			UGameplayStatics::GetActorOfClass(GetWorld(), ALFAutoTestReporter::StaticClass()));
		const ULFPersistenceComponent* Persistence = Character->GetPersistence();
		const bool bShowPersist = Persistence && Persistence->GetState() != ELFPersistenceState::Disabled
			&& (Reporter != nullptr || Persistence->GetState() != ELFPersistenceState::Ready);
		if (bShowPersist)
		{
			PersistText->SetVisibility(ESlateVisibility::HitTestInvisible);
			PersistText->SetText(FText::FromString(Persistence->GetStatusText()));
		}
		else
		{
			PersistText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (ScannerText)
	{
		ScannerText->SetText(FText::FromString(Character->HasScanner()
			? TEXT("Scanner ONLINE  -  [F] survey")
			: TEXT("Scanner: not crafted (Workbench)")));
		ScannerText->SetWrapTextAt(LFBarWidth - 34.f);
	}

	// --- Navigation ----------------------------------------------------------------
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
		const int32 ChartedNow = Character->GetDiscoveryCount();
		// When every site is charted, say so: the compass's "uncharted signal" hint has gone away.
		const FString JournalLine = TotalSites > 0
			? (ChartedNow >= TotalSites
				? FString::Printf(TEXT("SITES  %d / %d  (all charted)"), ChartedNow, TotalSites)
				: FString::Printf(TEXT("SITES  %d / %d charted"), ChartedNow, TotalSites))
			: FString::Printf(TEXT("SITES  %d charted"), ChartedNow);
		JournalText->SetText(FText::FromString(JournalLine));
	}

	if (HeadingText || CompassText)
	{
		// Heading from the pawn's body facing (not the camera): the camera can look around while
		// the player stands still, and a compass must follow where the character is pointed.
		const float Yaw = FMath::Fmod(Character->GetActorRotation().Yaw + 360.f, 360.f);
		static const TCHAR* const Cardinals[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		const int32 Sector = FMath::RoundToInt(Yaw / 45.f) % 8;
		if (HeadingText)
		{
			HeadingText->SetText(FText::FromString(FString::Printf(TEXT("HEADING  %s %03.0f"), Cardinals[Sector], Yaw)));
		}

		// Nearest still-uncharted signal. Deliberately not named - navigation must not spoil
		// what the survey is meant to reveal. This is the first hint slot when one exists.
		TArray<FString> Hints;
		{
			float BestUncharted = TNumericLimits<float>::Max();
			FVector UnchartedLocation = FVector::ZeroVector;
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
				{
					const float Dist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
					if (!Character->HasDiscovered(It->SiteId) && Dist < BestUncharted)
					{
						BestUncharted = Dist;
						UnchartedLocation = It->GetActorLocation();
					}
				}
			}
			if (BestUncharted < TNumericLimits<float>::Max())
			{
				const FVector ToSignal = UnchartedLocation - Character->GetActorLocation();
				const float SignalYaw = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(ToSignal.Y, ToSignal.X)) + 360.f, 360.f);
				const int32 SignalSector = FMath::RoundToInt(SignalYaw / 45.f) % 8;
				Hints.Add(FString::Printf(TEXT("uncharted signal %s %.0f m"), Cardinals[SignalSector], BestUncharted / 100.f));
			}
		}

		// Helper for the owned-structure bearings (respawn beacon + nearest outpost).
		const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(
			Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
		float BestOwnBeacon = TNumericLimits<float>::Max();
		FVector OwnBeaconLocation = FVector::ZeroVector;
		float BestOutpost = TNumericLimits<float>::Max();
		FVector OutpostLocation = FVector::ZeroVector;
		float BestVendor = TNumericLimits<float>::Max();
		FVector VendorLocation = FVector::ZeroVector;
		if (UWorld* StructWorld = GetWorld())
		{
			for (TActorIterator<ALFStructure> It(StructWorld); It; ++It)
			{
				if (!It->IsConstructionComplete() || It->GetOwnerId() != OwnerId)
				{
					continue;
				}
				const float Dist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
				if (It->GetStructureType() == ELFStructureType::Beacon)
				{
					if (Dist < BestOwnBeacon)
					{
						BestOwnBeacon = Dist;
						OwnBeaconLocation = It->GetActorLocation();
					}
				}
				else if (Dist < BestOutpost)
				{
					BestOutpost = Dist;
					OutpostLocation = It->GetActorLocation();
				}
			}
			for (TActorIterator<ALFVendorTerminal> It(StructWorld); It; ++It)
			{
				const float Dist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
				if (Dist < BestVendor)
				{
					BestVendor = Dist;
					VendorLocation = It->GetActorLocation();
				}
			}
		}

		auto AddBearingHint = [&Hints, Character](const TCHAR* Label, const FVector& Location, float Dist)
		{
			const FVector To = Location - Character->GetActorLocation();
			const float BearingYaw = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) + 360.f, 360.f);
			const int32 BearingSector = FMath::RoundToInt(BearingYaw / 45.f) % 8;
			Hints.Add(FString::Printf(TEXT("%s %s %.0f m"), Label, Cardinals[BearingSector], Dist / 100.f));
		};
		if (BestOwnBeacon < TNumericLimits<float>::Max())
		{
			AddBearingHint(TEXT("respawn beacon"), OwnBeaconLocation, BestOwnBeacon);
		}
		if (BestOutpost < TNumericLimits<float>::Max())
		{
			AddBearingHint(TEXT("outpost"), OutpostLocation, BestOutpost);
		}
		if (BestVendor < TNumericLimits<float>::Max())
		{
			AddBearingHint(TEXT("supply kiosk"), VendorLocation, BestVendor);
		}

		// The old single-line compass listed every bearing at once (~120 chars). The NAV panel
		// shows the two most useful: the uncharted signal first, then the next landmark.
		if (CompassText)
		{
			FString HintLine;
			for (int32 Index = 0; Index < Hints.Num() && Index < 2; ++Index)
			{
				if (!HintLine.IsEmpty())
				{
					HintLine += TEXT("\n");
				}
				HintLine += Hints[Index];
			}
			CompassText->SetText(FText::FromString(HintLine));
			CompassText->SetVisibility(HintLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	}

	// --- Objectives ----------------------------------------------------------------
	if (ObjectivesText)
	{
		// Derived from replicated pawn state only, so host and clients show the same checklist.
		const int32 Ferrite = Character->GetResourceCount(TEXT("FerriteShard"));
		const bool bHasScanner = Character->HasScanner();
		const int32 Built = Character->GetStructuresBuilt();
		const int32 Charted = Character->GetDiscoveryCount();
		const int32 Level = Character->GetProgressionLevel();

		int32 OwnBeacons = 0;
		if (UWorld* ObjWorld = Character->GetWorld())
		{
			const FString ObjOwnerId = ULFPersistenceComponent::MakeCharacterId(
				Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
			for (TActorIterator<ALFStructure> It(ObjWorld); It; ++It)
			{
				if (*It && It->IsConstructionComplete() && It->GetStructureType() == ELFStructureType::Beacon
					&& It->GetOwnerId() == ObjOwnerId)
				{
					++OwnBeacons;
				}
			}
		}

		// Full checklist in progression order; the panel shows the count plus the next two
		// incomplete steps instead of all eight lines.
		TArray<FString> Incomplete;
		int32 Total = 0;
		int32 Done = 0;
		auto AddStep = [&Incomplete, &Total, &Done](bool bComplete, const FString& Text)
		{
			++Total;
			if (bComplete)
			{
				++Done;
			}
			else
			{
				Incomplete.Add(Text);
			}
		};
		// "Gather 3 Ferrite" is complete once the scanner is owned too: crafting spends the ferrite,
		// and a checklist that unticks itself after the player uses it would be confusing.
		AddStep(Ferrite >= 3 || bHasScanner,
			Ferrite >= 3 || bHasScanner ? FString() : FString::Printf(TEXT("Gather 3 Ferrite (%d / 3)"), Ferrite));
		AddStep(bHasScanner, TEXT("Craft the Survey Scanner"));
		AddStep(Charted >= 1, TEXT("Survey a site with [F]"));
		AddStep(Built >= 1, TEXT("Build a structure with [B]"));
		AddStep(OwnBeacons >= 1, TEXT("Build an Aether Beacon (Shift+B)"));
		AddStep(Charted >= 3, FString::Printf(TEXT("Chart 3 survey sites (%d / 3)"), Charted));
		AddStep(Built >= 3, FString::Printf(TEXT("Build 3 structures (%d / 3)"), Built));
		AddStep(Level >= 5, FString::Printf(TEXT("Reach level 5 (now %d)"), Level));

		FString Obj = FString::Printf(TEXT("OBJECTIVES  %d / %d"), Done, Total);
		if (Incomplete.Num() == 0)
		{
			Obj += TEXT("\nAll objectives complete.");
		}
		for (int32 Index = 0; Index < Incomplete.Num() && Index < 2; ++Index)
		{
			Obj += FString::Printf(TEXT("\n- %s"), *Incomplete[Index]);
		}
		if (Incomplete.Num() > 2)
		{
			Obj += FString::Printf(TEXT("\n  (+%d more)"), Incomplete.Num() - 2);
		}
		ObjectivesText->SetText(FText::FromString(Obj));
	}

	if (ContractText)
	{
		// Next available contract: the first incomplete mission whose prerequisite is done.
		FString ContractLine;
		for (const FLFMissionDef& Def : ULFMissionComponent::GetMissionDefs())
		{
			if (Character->HasCompletedMission(Def.Id))
			{
				continue;
			}
			if (!Def.PrerequisiteId.IsEmpty() && !Character->HasCompletedMission(Def.PrerequisiteId))
			{
				continue;
			}
			ContractLine = FString::Printf(TEXT("\nCONTRACT  %s  [L]"), *Def.Title);
			break;
		}
		if (ContractLine.IsEmpty() && ULFMissionComponent::GetMissionDefs().Num() > 0)
		{
			ContractLine = TEXT("\nCONTRACTS  all complete");
		}
		ContractText->SetText(FText::FromString(ContractLine));
		ContractText->SetVisibility(ContractLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	// --- Interact prompt ------------------------------------------------------------
	AActor* Target = Character->TraceInteractTarget();
	FString Prompt;
	// Short label for the floating target marker (T-247); empty = no marker for this target.
	FString TargetLabel;
	if (Cast<ALFResourceNode>(Target))
	{
		Prompt = TEXT("[E] Harvest Ferrite");
		TargetLabel = TEXT("Ferrite Node");
	}
	else if (Cast<ALFWorkbench>(Target))
	{
		Prompt = Character->HasScanner() ? TEXT("Survey Scanner already crafted") : TEXT("[E] Craft Survey Scanner (3x Ferrite)");
		TargetLabel = TEXT("Workbench");
	}
	else if (const ALFStructure* Structure = Cast<ALFStructure>(Target))
	{
		// A structure prompt: your own buildings can be dismantled with X; other players cannot.
		// This is also where the player learns which structure type they are looking at and who owns
		// it - both are replicated state, read-only here.
		const FString MyOwnerId = ULFPersistenceComponent::MakeCharacterId(
			Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
		// An own Aether Beacon is the respawn anchor (DieAndRespawn picks the nearest owned beacon),
		// so the prompt says so before the player dismantles the thing that sets their respawn point.
		const bool bOwnStructure = Structure->GetOwnerId() == MyOwnerId;
		const bool bBeaconStructure = Structure->GetStructureType() == ELFStructureType::Beacon;
		Prompt = bOwnStructure
			? (bBeaconStructure
				? FString::Printf(TEXT("[X] Demolish %s (your respawn anchor)"), *Structure->GetTypeDisplayName())
				: FString::Printf(TEXT("[X] Demolish %s"), *Structure->GetTypeDisplayName()))
			: FString::Printf(TEXT("%s owned by %s"), *Structure->GetTypeDisplayName(), *Structure->GetOwnerCharacterName());
		TargetLabel = Structure->GetTypeDisplayName();
	}
	else if (const ALFVendorTerminal* Vendor = Cast<ALFVendorTerminal>(Target))
	{
		Prompt = Vendor->bSellsFerrite
			? FString::Printf(TEXT("[E] Buy Ferrite cache (%d Ferrite Shard for %d credits)"), Vendor->FerriteAmount, Vendor->FerritePrice)
			: FString::Printf(TEXT("[E] Buy Field Medkit (%d credits, %d/%d carried)"),
				Vendor->MedkitPrice, Character->GetResourceCount(FName(TEXT("Medkit"))), Vendor->MaxMedkits);
		TargetLabel = Vendor->bSellsFerrite ? TEXT("Ferrite Cache Kiosk") : TEXT("Supply Terminal");
	}

	// Survey prompt takes precedence over the hand-interact prompt: if the player is looking at
	// something chartable that is the more interesting verb, and the two traces run over
	// different ranges so both can be true at once.
	AActor* LabelledTarget = Target;
	if (Character->HasScanner())
	{
		if (ALFDiscoverySite* Site = Cast<ALFDiscoverySite>(Character->TraceScannableTarget()))
		{
			Prompt = Character->HasDiscovered(Site->SiteId)
				? FString::Printf(TEXT("%s - already charted"), *Site->DisplayName.ToString())
				: FString::Printf(TEXT("[F] Survey: %s"), *Site->DisplayName.ToString());
			TargetLabel = Site->DisplayName.ToString();
			LabelledTarget = Site;
		}
	}

	PromptText->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	if (!Prompt.IsEmpty())
	{
		PromptText->SetText(FText::FromString(Prompt));
	}

	// --- Reticle + target marker (T-247) --------------------------------------------
	// The reticle turns amber the moment a target is traced; the marker pill floats over the
	// object itself so the bottom prompt has an obvious referent. Projection is in viewport
	// (physical) pixels, so it is divided by (viewport / local slate size) * HudScale to land
	// in the logical canvas UpdateAnchoredLayout positions widgets in.
	const bool bHaveTarget = !Prompt.IsEmpty() && LabelledTarget != nullptr && !TargetLabel.IsEmpty();
	if (ReticleDot)
	{
		ReticleDot->SetBrushColor(bHaveTarget
			? FLinearColor(1.f, 0.82f, 0.3f, 0.95f)
			: FLinearColor(1.f, 1.f, 1.f, 0.9f));
	}
	if (TargetMarkerPanel && TargetMarkerText && TargetMarkerSlot)
	{
		bool bMarkerPlaced = false;
		if (bHaveTarget)
		{
			if (APlayerController* PC = GetOwningPlayer())
			{
				// Hover above the object's origin; ProjectWorldLocationToScreen fails behind the camera.
				const FVector WorldPoint = LabelledTarget->GetActorLocation() + FVector(0.f, 0.f, 110.f);
				FVector2D ScreenPos;
				if (PC->ProjectWorldLocationToScreen(WorldPoint, ScreenPos, false))
				{
					int32 ViewX = 0;
					int32 ViewY = 0;
					PC->GetViewportSize(ViewX, ViewY);
					const float LocalX = LastLayoutSize.X;
					const float LogicalToPhysical = (LocalX > 1.f && ViewX > 0)
						? (static_cast<float>(ViewX) / LocalX) * AppliedHudScale
						: 1.f;
					const FVector2D LogicalPos = ScreenPos / LogicalToPhysical;
					TargetMarkerText->SetText(FText::FromString(TargetLabel));
					TargetMarkerPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
					TargetMarkerSlot->SetAnchors(FAnchors(0.f, 0.f));
					TargetMarkerSlot->SetAlignment(FVector2D(0.5f, 1.f));
					TargetMarkerSlot->SetAutoSize(true);
					TargetMarkerSlot->SetOffsets(FMargin(LogicalPos.X, LogicalPos.Y, 0.f, 0.f));
					bMarkerPlaced = true;
				}
			}
		}
		if (!bMarkerPlaced)
		{
			TargetMarkerPanel->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// Rebuild the archive only while it is open, and only when the journal size changed under it.
	// RefreshArchive removes and re-creates a text block per entry, so running it unconditionally
	// every frame would churn the widget tree for a panel nobody is reading.
	if (bArchiveOpen && ArchiveCachedCount != Character->GetDiscoveryCount())
	{
		ArchiveCachedCount = Character->GetDiscoveryCount();
		RefreshArchive(Character);
	}

	// A new journal entry is the moment a discovery lands, however it was recorded (a fresh scan or
	// a replicated record), so the toast hangs off the journal size rather than off the scan call.
	// That keeps server-host and remote-client feedback identical and does not depend on the
	// client having been the one to fire the scan.
	const int32 JournalNow = Character->GetDiscoveryCount();
	if (DiscoveryCountSeen < 0)
	{
		// First tick: a restored journal arriving from the backend must not replay as a burst of
		// toasts for discoveries the player made in an earlier session.
		DiscoveryCountSeen = JournalNow;
	}
	else if (JournalNow > DiscoveryCountSeen)
	{
		DiscoveryCountSeen = JournalNow;
		const TArray<FString>& Entries = Character->GetDiscoveries();
		if (Entries.Num() > 0)
		{
			ShowDiscoveryToast(Entries.Last());
		}
	}
	if (DiscoveryToastRemaining > 0.f && DiscoveryToastText)
	{
		DiscoveryToastRemaining -= InDeltaTime;
		const float ToastAge = FMath::Max(0.f, DiscoveryToastDuration - DiscoveryToastRemaining);
		const float EnterAlpha = FMath::Clamp(ToastAge / 0.18f, 0.f, 1.f);
		const float ExitAlpha = FMath::Clamp(DiscoveryToastRemaining / 0.45f, 0.f, 1.f);
		const float ToastAlpha = FMath::Min(EnterAlpha, ExitAlpha);
		const float ToastOffsetY = -10.f * (1.f - EnterAlpha) + 7.f * (1.f - ExitAlpha);
		DiscoveryToastText->SetRenderOpacity(ToastAlpha);
		DiscoveryToastText->SetRenderTranslation(FVector2D(0.f, ToastOffsetY));
		if (DiscoveryToastRemaining <= 0.f)
		{
			DiscoveryToastText->SetVisibility(ESlateVisibility::Collapsed);
			DiscoveryToastText->SetRenderOpacity(0.f);
			DiscoveryToastText->SetRenderTranslation(FVector2D::ZeroVector);
		}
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
