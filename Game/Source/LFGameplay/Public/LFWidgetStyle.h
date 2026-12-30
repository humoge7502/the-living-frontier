#pragma once

#include "CoreMinimal.h"
#include "Components/EditableTextBox.h"
#include "Styling/SlateTypes.h"

/**
 * Dark input-field style shared by every text input in the game (chat, trade, guild, market,
 * main menu). The engine default edit-box style is a light grey brush with a pale hint, which
 * washed out in the T-215/T-220/T-223 visual reviews; a dark brush with a pale foreground makes
 * both the typed text and the placeholder legible on the dark panels.
 */
inline void LFApplyDarkInputStyle(UEditableTextBox* Input)
{
	if (!Input)
	{
		return;
	}
	const FSlateColor Dark(FLinearColor(0.05f, 0.07f, 0.09f, 0.96f));
	const FSlateColor DarkHovered(FLinearColor(0.07f, 0.10f, 0.13f, 0.96f));
	const FSlateColor DarkFocused(FLinearColor(0.09f, 0.13f, 0.17f, 0.98f));
	const FSlateColor Pale(FLinearColor(0.92f, 0.95f, 0.98f, 1.f));

	FEditableTextBoxStyle Style = Input->GetWidgetStyle();
	Style.SetBackgroundColor(Dark);
	Style.SetForegroundColor(Pale);
	Style.SetFocusedForegroundColor(Pale);
	Style.SetReadOnlyForegroundColor(FSlateColor(FLinearColor(0.70f, 0.74f, 0.78f, 1.f)));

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
	Brush.TintColor = FSlateColor(FLinearColor(0.04f, 0.05f, 0.07f, 0.90f));
	Style.SetBackgroundImageReadOnly(Brush);

	Input->SetWidgetStyle(Style);
	Input->SetForegroundColor(FLinearColor(0.92f, 0.95f, 0.98f, 1.f));
}
