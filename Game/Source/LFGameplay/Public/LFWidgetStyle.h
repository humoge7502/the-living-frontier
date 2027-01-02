#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Styling/SlateTypes.h"

namespace LFUITheme
{
	inline const FLinearColor GlassBg(0.024f, 0.040f, 0.056f, 0.88f);
	inline const FLinearColor GlassBgDeep(0.018f, 0.032f, 0.048f, 0.94f);
	inline const FLinearColor CyanFrame(0.38f, 0.85f, 1.00f, 0.80f);
	inline const FLinearColor TextPrimary(0.92f, 0.96f, 0.99f, 1.0f);
	inline const FLinearColor TextAccent(0.45f, 0.88f, 1.00f, 1.0f);
	inline const FLinearColor TextMuted(0.68f, 0.76f, 0.82f, 1.0f);
}

inline void LFApplyGlassPanelStyle(UBorder* Panel, const FMargin& Padding = FMargin(16.f))
{
	if (!Panel)
	{
		return;
	}
	Panel->SetBrushColor(LFUITheme::GlassBgDeep);
	Panel->SetPadding(Padding);
}

inline void LFApplyFramedGlassPanel(UWidgetTree* Tree, UCanvasPanel* Root, UBorder* Panel)
{
	if (!Tree || !Root || !Panel)
	{
		return;
	}
	UCanvasPanelSlot* OldSlot = Cast<UCanvasPanelSlot>(Panel->Slot);
	if (!OldSlot)
	{
		Panel->SetBrushColor(LFUITheme::GlassBgDeep);
		return;
	}
	const FAnchors Anchors = OldSlot->GetAnchors();
	const FVector2D Alignment = OldSlot->GetAlignment();
	const FVector2D Position = OldSlot->GetPosition();
	const FVector2D Size = OldSlot->GetSize();
	const bool bAutoSize = OldSlot->GetAutoSize();
	const int32 ZOrder = OldSlot->GetZOrder();

	Root->RemoveChild(Panel);
	Panel->SetBrushColor(LFUITheme::GlassBgDeep);

	UBorder* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(LFUITheme::CyanFrame);
	Frame->SetPadding(FMargin(1.5f));
	Frame->SetContent(Panel);

	if (UCanvasPanelSlot* NewSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Frame)))
	{
		NewSlot->SetAnchors(Anchors);
		NewSlot->SetAlignment(Alignment);
		NewSlot->SetPosition(Position);
		NewSlot->SetSize(Size);
		NewSlot->SetAutoSize(bAutoSize);
		NewSlot->SetZOrder(ZOrder);
	}
}

inline void LFApplyDarkInputStyle(UEditableTextBox* Input)
{
	if (!Input)
	{
		return;
	}
	const FSlateColor Dark(FLinearColor(0.032f, 0.052f, 0.072f, 0.96f));
	const FSlateColor DarkHovered(FLinearColor(0.048f, 0.078f, 0.106f, 0.96f));
	const FSlateColor DarkFocused(FLinearColor(0.062f, 0.104f, 0.142f, 0.98f));
	const FSlateColor Pale(LFUITheme::TextPrimary);

	FEditableTextBoxStyle Style = Input->GetWidgetStyle();
	Style.SetBackgroundColor(Dark);
	Style.SetForegroundColor(Pale);
	Style.SetFocusedForegroundColor(Pale);
	Style.SetReadOnlyForegroundColor(FSlateColor(LFUITheme::TextMuted));

	FSlateBrush Brush = Style.BackgroundImageNormal;
	Brush.TintColor = Dark;
	Style.SetBackgroundImageNormal(Brush);
	Brush = Style.BackgroundImageHovered;
	Brush.TintColor = DarkHovered;
	Style.SetBackgroundImageHovered(Brush);
	Brush = Style.BackgroundImageFocused;
	Brush.TintColor = DarkFocused;
	Style.SetBackgroundImageFocused(Brush);
	Brush = Style.BackgroundImageReadOnly;
	Brush.TintColor = FSlateColor(FLinearColor(0.025f, 0.038f, 0.052f, 0.90f));
	Style.SetBackgroundImageReadOnly(Brush);

	Input->SetWidgetStyle(Style);
	Input->SetForegroundColor(LFUITheme::TextPrimary);
}
