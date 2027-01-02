#include "LFSettingsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LFClientSettings.h"
#include "LFGameHUDWidget.h"
#include "LFLandingHUD.h"
#include "LFPlayerController.h"
#include "LFWidgetStyle.h"

void ULFSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Focusable so the widget receives the key press while capturing a new panel shortcut.
	SetIsFocusable(true);

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettingsRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettingsFrame"));
	Frame->SetBrushColor(LFUITheme::CyanFrame);
	Frame->SetPadding(FMargin(1.5f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Frame)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettingsPanel"));
	LFApplyGlassPanelStyle(Panel, FMargin(18.f));
	Frame->SetContent(Panel);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettingsBox"));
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
		Font.Size = 13;
		LabelBlock->SetFont(Font);
		LabelBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.03f, 0.04f)));
		Button->AddChild(LabelBlock);
		Box->AddChildToVerticalBox(Button);
		return Button;
	};

	AddText(TEXT("SETTINGS"), 24, FLinearColor(0.85f, 0.95f, 1.f));

	AddText(TEXT("CONTROLS"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	// Kept in sync with the HUD's F1 controls overlay (T-246/T-247): single-space separators and
	// <= 69 chars per line so the auto-sized panel does not widen (it has no text wrap).
	AddText(TEXT("WASD move | Mouse look | Shift sprint | Ctrl crouch | Space jump"), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("E interact | F scan | H medkit | B build | Shift+B Beacon | X demolish"), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("I inventory | M map | C crafting | O players | G guilds | K character"), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("N settlements | L contracts | J archive | T trade | P exchange"), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("Enter chat | Esc settings | F1 controls overlay"), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("PANEL SHORTCUTS (rebindable)"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	PanelShortcutText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));
	PanelKeyStatusText = AddText(TEXT("Click a shortcut button, then press the new key (Esc cancels)."), 12, FLinearColor(0.8f, 0.95f, 0.85f));

	auto AddRebindButton = [this, Box](ELFPanelShortcut Shortcut, const FString& Label) -> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* LabelBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelBlock->SetText(FText::FromString(Label));
		FSlateFontInfo Font = LabelBlock->GetFont();
		Font.Size = 13;
		LabelBlock->SetFont(Font);
		LabelBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.03f, 0.04f)));
		Button->AddChild(LabelBlock);
		Box->AddChildToVerticalBox(Button);
		PanelKeyButtonLabels.Add(LabelBlock);
		return Button;
	};
	UButton* RebindInventoryButton = AddRebindButton(ELFPanelShortcut::Inventory, FString());
	RebindInventoryButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindInventoryClicked);
	UButton* RebindMapButton = AddRebindButton(ELFPanelShortcut::Map, FString());
	RebindMapButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindMapClicked);
	UButton* RebindCraftingButton = AddRebindButton(ELFPanelShortcut::Crafting, FString());
	RebindCraftingButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindCraftingClicked);
	UButton* RebindSocialButton = AddRebindButton(ELFPanelShortcut::Social, FString());
	RebindSocialButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindSocialClicked);
	UButton* RebindCharacterSheetButton = AddRebindButton(ELFPanelShortcut::CharacterSheet, FString());
	RebindCharacterSheetButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindCharacterSheetClicked);
	UButton* RebindSettlementButton = AddRebindButton(ELFPanelShortcut::Settlement, FString());
	RebindSettlementButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindSettlementClicked);
	UButton* RebindMissionButton = AddRebindButton(ELFPanelShortcut::Mission, FString());
	RebindMissionButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnRebindMissionClicked);
	UButton* ResetPanelKeysButton = AddButton(TEXT("Reset panel shortcuts to defaults"));
	ResetPanelKeysButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnResetPanelKeysClicked);

	AddText(TEXT("GRAPHICS QUALITY"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	QualityText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));

	UButton* LowButton = AddButton(TEXT("Low (60 FPS perf)"));
	LowButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnLowClicked);
	UButton* MediumButton = AddButton(TEXT("Medium (Balanced)"));
	MediumButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnMediumClicked);
	UButton* HighButton = AddButton(TEXT("High (Lumen + TSR)"));
	HighButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnHighClicked);
	UButton* EpicButton = AddButton(TEXT("Epic (Cinematic)"));
	EpicButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnEpicClicked);
	AddText(TEXT("ACCESSIBILITY"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	HudScaleText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));
	UButton* HudNormalButton = AddButton(TEXT("HUD size: Normal"));
	HudNormalButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnHudNormalClicked);
	UButton* HudLargeButton = AddButton(TEXT("HUD size: Large"));
	HudLargeButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnHudLargeClicked);
	AddText(TEXT("LOOK SENSITIVITY"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	LookSensitivityText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));
	UButton* LookSlowButton = AddButton(TEXT("Look speed: Slow (0.5x)"));
	LookSlowButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnLookSlowClicked);
	UButton* LookNormalButton = AddButton(TEXT("Look speed: Normal (1.0x)"));
	LookNormalButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnLookNormalClicked);
	UButton* LookFastButton = AddButton(TEXT("Look speed: Fast (1.75x)"));
	LookFastButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnLookFastClicked);
	AddText(TEXT("SOUND VOLUME"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	SfxVolumeText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));
	UButton* SoundOffButton = AddButton(TEXT("Sound: Off"));
	SoundOffButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnSoundOffClicked);
	UButton* SoundLowButton = AddButton(TEXT("Sound: Low (35%)"));
	SoundLowButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnSoundLowClicked);
	UButton* SoundFullButton = AddButton(TEXT("Sound: Full (100%)"));
	SoundFullButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnSoundFullClicked);
	UButton* CloseButton = AddButton(TEXT("Close (Esc)"));
	CloseButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnCloseClicked);
	UButton* QuitButton = AddButton(TEXT("Quit to desktop"));
	QuitButton->OnClicked.AddDynamic(this, &ULFSettingsWidget::OnQuitClicked);

	RefreshPanelShortcutLabels();
	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFSettingsWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		RefreshQualityLabel();
		RefreshHudScaleLabel();
		RefreshLookSensitivityLabel();
		RefreshSfxVolumeLabel();
		RefreshPanelShortcutLabels();
	}
	else
	{
		bCapturingPanelKey = false;
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFSettingsWidget::ApplyQuality(int32 Level)
{
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetOverallScalabilityLevel(Level);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	RefreshQualityLabel();
}

void ULFSettingsWidget::ApplyQualityForProbe(int32 Level)
{
	ApplyQuality(Level);
}

void ULFSettingsWidget::RefreshQualityLabel()
{
	if (!QualityText)
	{
		return;
	}
	int32 Current = 0;
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Current = Settings->GetOverallScalabilityLevel();
	}
	const TCHAR* Name = Current <= 0 ? TEXT("Low") : (Current == 1 ? TEXT("Medium") : (Current == 2 ? TEXT("High") : TEXT("Epic")));
	QualityText->SetText(FText::FromString(FString::Printf(TEXT("Current preset: %s"), Name)));
}

void ULFSettingsWidget::OnLowClicked() { ApplyQuality(0); }
void ULFSettingsWidget::OnMediumClicked() { ApplyQuality(1); }
void ULFSettingsWidget::OnHighClicked() { ApplyQuality(2); }
void ULFSettingsWidget::OnEpicClicked() { ApplyQuality(3); }

void ULFSettingsWidget::OnCloseClicked()
{
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->CloseSettings();
	}
}

void ULFSettingsWidget::OnQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void ULFSettingsWidget::RefreshHudScaleLabel()
{
	if (!HudScaleText)
	{
		return;
	}
	const float Scale = ULFGameHUDWidget::GetHudScale();
	HudScaleText->SetText(FText::FromString(FString::Printf(TEXT("Current HUD size: %.2fx"), Scale)));
}

void ULFSettingsWidget::OnHudNormalClicked()
{
	ULFGameHUDWidget::SetHudScale(1.0f);
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer())) { if (ALFLandingHUD* Hud = Cast<ALFLandingHUD>(PC->GetHUD())) { if (ULFGameHUDWidget* W = Hud->GetHUDWidget()) { W->ApplyHudScaleNow(); } } }
	RefreshHudScaleLabel();
}

void ULFSettingsWidget::OnHudLargeClicked()
{
	ULFGameHUDWidget::SetHudScale(1.3f);
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer())) { if (ALFLandingHUD* Hud = Cast<ALFLandingHUD>(PC->GetHUD())) { if (ULFGameHUDWidget* W = Hud->GetHUDWidget()) { W->ApplyHudScaleNow(); } } }
	RefreshHudScaleLabel();
}

void ULFSettingsWidget::RefreshLookSensitivityLabel()
{
	if (!LookSensitivityText)
	{
		return;
	}
	LookSensitivityText->SetText(FText::FromString(FString::Printf(TEXT("Current look speed: %s"),
		*FLFClientSettings::DescribeLookSensitivity(FLFClientSettings::GetLookSensitivity()))));
}

void ULFSettingsWidget::ApplyLookSensitivity(float NewSensitivity)
{
	FLFClientSettings::SetLookSensitivity(NewSensitivity);
	RefreshLookSensitivityLabel();
}

void ULFSettingsWidget::OnLookSlowClicked() { ApplyLookSensitivity(FLFClientSettings::SlowLookSensitivity); }
void ULFSettingsWidget::OnLookNormalClicked() { ApplyLookSensitivity(FLFClientSettings::DefaultLookSensitivity); }
void ULFSettingsWidget::OnLookFastClicked() { ApplyLookSensitivity(FLFClientSettings::FastLookSensitivity); }

void ULFSettingsWidget::RefreshSfxVolumeLabel()
{
	if (!SfxVolumeText)
	{
		return;
	}
	SfxVolumeText->SetText(FText::FromString(FString::Printf(TEXT("Current sound volume: %s"),
		*FLFClientSettings::DescribeSfxVolume(FLFClientSettings::GetSfxVolume()))));
}

void ULFSettingsWidget::ApplySfxVolumePreset(float NewVolume)
{
	FLFClientSettings::SetSfxVolume(NewVolume);
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		if (ALFLandingHUD* Hud = Cast<ALFLandingHUD>(PC->GetHUD()))
		{
			if (ULFGameHUDWidget* W = Hud->GetHUDWidget())
			{
				W->ApplySfxVolumeNow();
			}
		}
	}
	RefreshSfxVolumeLabel();
}

void ULFSettingsWidget::OnSoundOffClicked() { ApplySfxVolumePreset(FLFClientSettings::MinSfxVolume); }
void ULFSettingsWidget::OnSoundLowClicked() { ApplySfxVolumePreset(FLFClientSettings::LowSfxVolume); }
void ULFSettingsWidget::OnSoundFullClicked() { ApplySfxVolumePreset(FLFClientSettings::DefaultSfxVolume); }

void ULFSettingsWidget::BeginPanelKeyCapture(ELFPanelShortcut Shortcut)
{
	bCapturingPanelKey = true;
	CapturingPanelShortcut = Shortcut;
	if (PanelKeyStatusText)
	{
		PanelKeyStatusText->SetText(FText::FromString(FString::Printf(TEXT("Press a key for %s ... (Esc cancels)"), *FLFClientSettings::GetPanelShortcutName(Shortcut))));
	}
	SetKeyboardFocus();
}

void ULFSettingsWidget::RefreshPanelShortcutLabels()
{
	for (int32 Index = 0; Index < PanelKeyButtonLabels.Num(); ++Index)
	{
		if (UTextBlock* Label = PanelKeyButtonLabels[Index])
		{
			const ELFPanelShortcut Shortcut = static_cast<ELFPanelShortcut>(Index);
			Label->SetText(FText::FromString(FString::Printf(TEXT("Rebind %s (%s)"), *FLFClientSettings::GetPanelShortcutName(Shortcut), *FLFClientSettings::DescribePanelKey(FLFClientSettings::GetPanelKey(Shortcut)))));
		}
	}
	if (PanelShortcutText)
	{
		PanelShortcutText->SetText(FText::FromString(FLFClientSettings::GetPanelShortcutSummary()));
	}
}

FReply ULFSettingsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bCapturingPanelKey)
	{
		const FKey Pressed = InKeyEvent.GetKey();
		const FString PanelName = FLFClientSettings::GetPanelShortcutName(CapturingPanelShortcut);
		if (Pressed == EKeys::Escape)
		{
			bCapturingPanelKey = false;
			if (PanelKeyStatusText)
			{
				PanelKeyStatusText->SetText(FText::FromString(TEXT("Rebind cancelled.")));
			}
			return FReply::Handled();
		}
		if (FLFClientSettings::SetPanelKey(CapturingPanelShortcut, Pressed))
		{
			bCapturingPanelKey = false;
			if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
			{
				PC->RebindPanelShortcutKeys();
			}
			RefreshPanelShortcutLabels();
			if (PanelKeyStatusText)
			{
				PanelKeyStatusText->SetText(FText::FromString(FString::Printf(TEXT("%s is now bound to %s."), *PanelName, *FLFClientSettings::DescribePanelKey(Pressed))));
			}
		}
		else if (PanelKeyStatusText)
		{
			PanelKeyStatusText->SetText(FText::FromString(FString::Printf(TEXT("%s cannot be used for %s (reserved or already in use). Press another key, or Esc to cancel."), *FLFClientSettings::DescribePanelKey(Pressed), *PanelName)));
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void ULFSettingsWidget::OnRebindInventoryClicked() { BeginPanelKeyCapture(ELFPanelShortcut::Inventory); }
void ULFSettingsWidget::OnRebindMapClicked() { BeginPanelKeyCapture(ELFPanelShortcut::Map); }
void ULFSettingsWidget::OnRebindCraftingClicked() { BeginPanelKeyCapture(ELFPanelShortcut::Crafting); }
void ULFSettingsWidget::OnRebindSocialClicked() { BeginPanelKeyCapture(ELFPanelShortcut::Social); }
void ULFSettingsWidget::OnRebindCharacterSheetClicked() { BeginPanelKeyCapture(ELFPanelShortcut::CharacterSheet); }
void ULFSettingsWidget::OnRebindSettlementClicked() { BeginPanelKeyCapture(ELFPanelShortcut::Settlement); }
void ULFSettingsWidget::OnRebindMissionClicked() { BeginPanelKeyCapture(ELFPanelShortcut::Mission); }

void ULFSettingsWidget::OnResetPanelKeysClicked()
{
	FLFClientSettings::ResetPanelKeys();
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->RebindPanelShortcutKeys();
	}
	RefreshPanelShortcutLabels();
	if (PanelKeyStatusText)
	{
		PanelKeyStatusText->SetText(FText::FromString(TEXT("Panel shortcuts reset to defaults.")));
	}
}
