#include "LFClientSettings.h"

#include "Misc/ConfigCacheIni.h"

float FLFClientSettings::ClampLookSensitivity(float Value)
{
	if (FMath::IsNaN(Value))
	{
		return DefaultLookSensitivity;
	}
	return FMath::Clamp(Value, MinLookSensitivity, MaxLookSensitivity);
}

float FLFClientSettings::GetLookMultiplierFor(float Sensitivity)
{
	return BaseLookMultiplier * ClampLookSensitivity(Sensitivity);
}

FString FLFClientSettings::DescribeLookSensitivity(float Sensitivity)
{
	const float Clamped = ClampLookSensitivity(Sensitivity);
	FString Text = FString::Printf(TEXT("%.2fx"), Clamped);
	if (FMath::IsNearlyEqual(Clamped, SlowLookSensitivity, 0.001f))
	{
		Text += TEXT(" (slow)");
	}
	else if (FMath::IsNearlyEqual(Clamped, FastLookSensitivity, 0.001f))
	{
		Text += TEXT(" (fast)");
	}
	else if (FMath::IsNearlyEqual(Clamped, DefaultLookSensitivity, 0.001f))
	{
		Text += TEXT(" (default)");
	}
	return Text;
}

float FLFClientSettings::GetLookSensitivity()
{
	float Value = DefaultLookSensitivity;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("LFAccessibility"), TEXT("LookSensitivity"), Value, GGameUserSettingsIni);
	}
	return ClampLookSensitivity(Value);
}

void FLFClientSettings::SetLookSensitivity(float NewSensitivity)
{
	if (GConfig)
	{
		GConfig->SetFloat(TEXT("LFAccessibility"), TEXT("LookSensitivity"), ClampLookSensitivity(NewSensitivity), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

float FLFClientSettings::ClampSfxVolume(float Value)
{
	if (FMath::IsNaN(Value))
	{
		return DefaultSfxVolume;
	}
	return FMath::Clamp(Value, MinSfxVolume, MaxSfxVolume);
}

FString FLFClientSettings::DescribeSfxVolume(float Volume)
{
	const float Clamped = ClampSfxVolume(Volume);
	if (Clamped <= 0.001f)
	{
		return TEXT("Muted");
	}
	return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Clamped * 100.f));
}

float FLFClientSettings::GetSfxVolume()
{
	float Value = DefaultSfxVolume;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("LFAudio"), TEXT("SfxVolume"), Value, GGameUserSettingsIni);
	}
	return ClampSfxVolume(Value);
}

void FLFClientSettings::SetSfxVolume(float NewVolume)
{
	if (GConfig)
	{
		GConfig->SetFloat(TEXT("LFAudio"), TEXT("SfxVolume"), ClampSfxVolume(NewVolume), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

namespace
{
	const TCHAR* PanelKeySection = TEXT("LFControls");
}

FKey FLFClientSettings::GetDefaultPanelKey(ELFPanelShortcut Shortcut)
{
	switch (Shortcut)
	{
	case ELFPanelShortcut::Inventory: return EKeys::I;
	case ELFPanelShortcut::Map: return EKeys::M;
	case ELFPanelShortcut::Crafting: return EKeys::C;
	case ELFPanelShortcut::Social: return EKeys::O;
	case ELFPanelShortcut::CharacterSheet: return EKeys::K;
	case ELFPanelShortcut::Settlement: return EKeys::N;
	case ELFPanelShortcut::Mission: return EKeys::L;
	default: return EKeys::Invalid;
	}
}

FString FLFClientSettings::GetPanelShortcutName(ELFPanelShortcut Shortcut)
{
	switch (Shortcut)
	{
	case ELFPanelShortcut::Inventory: return TEXT("Inventory");
	case ELFPanelShortcut::Map: return TEXT("Map");
	case ELFPanelShortcut::Crafting: return TEXT("Crafting");
	case ELFPanelShortcut::Social: return TEXT("Social");
	case ELFPanelShortcut::CharacterSheet: return TEXT("Character sheet");
	case ELFPanelShortcut::Settlement: return TEXT("Settlements");
	case ELFPanelShortcut::Mission: return TEXT("Missions");
	default: return TEXT("Shortcut");
	}
}

FString FLFClientSettings::GetPanelShortcutConfigKey(ELFPanelShortcut Shortcut)
{
	switch (Shortcut)
	{
	case ELFPanelShortcut::Inventory: return TEXT("InventoryKey");
	case ELFPanelShortcut::Map: return TEXT("MapKey");
	case ELFPanelShortcut::Crafting: return TEXT("CraftingKey");
	case ELFPanelShortcut::Social: return TEXT("SocialKey");
	case ELFPanelShortcut::CharacterSheet: return TEXT("CharacterSheetKey");
	case ELFPanelShortcut::Settlement: return TEXT("SettlementKey");
	case ELFPanelShortcut::Mission: return TEXT("MissionKey");
	default: return FString();
	}
}

FString FLFClientSettings::DescribePanelKey(const FKey& Key)
{
	if (!Key.IsValid())
	{
		return TEXT("Unbound");
	}
	const FString Display = Key.GetDisplayName(true).ToString();
	return Display.IsEmpty() ? Key.GetFName().ToString() : Display;
}

bool FLFClientSettings::IsBindablePanelKey(const FKey& Key)
{
	if (!Key.IsValid() || Key.IsMouseButton() || Key.IsGamepadKey() || Key.IsTouch() || Key.IsModifierKey()
		|| Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || !Key.IsDigital())
	{
		return false;
	}
	// Keys the game already uses for movement, gameplay verbs and menus. Binding a panel to one of
	// them would fire two actions on one press, so they are refused.
	static const FKey Reserved[] = {
		EKeys::Escape, EKeys::Enter, EKeys::Tab, EKeys::SpaceBar,
		EKeys::LeftShift, EKeys::RightShift, EKeys::LeftControl, EKeys::RightControl, EKeys::LeftAlt, EKeys::RightAlt,
		EKeys::W, EKeys::A, EKeys::S, EKeys::D,
		EKeys::E, EKeys::F, EKeys::B, EKeys::X, EKeys::J, EKeys::T, EKeys::H
	};
	for (const FKey& ReservedKey : Reserved)
	{
		if (Key == ReservedKey)
		{
			return false;
		}
	}
	return true;
}

bool FLFClientSettings::IsPanelKeyAllowed(const FKey& Key, ELFPanelShortcut ForShortcut)
{
	if (!IsBindablePanelKey(Key))
	{
		return false;
	}
	for (int32 Index = 0; Index < static_cast<int32>(ELFPanelShortcut::Count); ++Index)
	{
		const ELFPanelShortcut Other = static_cast<ELFPanelShortcut>(Index);
		if (Other != ForShortcut && GetPanelKey(Other) == Key)
		{
			return false;
		}
	}
	return true;
}

FKey FLFClientSettings::GetPanelKey(ELFPanelShortcut Shortcut)
{
	if (static_cast<int32>(Shortcut) < 0 || Shortcut == ELFPanelShortcut::Count)
	{
		return EKeys::Invalid;
	}
	const FKey Default = GetDefaultPanelKey(Shortcut);
	FString Stored;
	if (GConfig && GConfig->GetString(PanelKeySection, *GetPanelShortcutConfigKey(Shortcut), Stored, GGameUserSettingsIni) && !Stored.IsEmpty())
	{
		const FKey Candidate(*Stored);
		if (IsBindablePanelKey(Candidate))
		{
			return Candidate;
		}
	}
	return Default;
}

bool FLFClientSettings::SetPanelKey(ELFPanelShortcut Shortcut, const FKey& Key)
{
	if (Shortcut == ELFPanelShortcut::Count || !IsPanelKeyAllowed(Key, Shortcut))
	{
		return false;
	}
	if (GConfig)
	{
		GConfig->SetString(PanelKeySection, *GetPanelShortcutConfigKey(Shortcut), *Key.GetFName().ToString(), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	return true;
}

void FLFClientSettings::ResetPanelKeys()
{
	if (!GConfig)
	{
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(ELFPanelShortcut::Count); ++Index)
	{
		const ELFPanelShortcut Shortcut = static_cast<ELFPanelShortcut>(Index);
		GConfig->SetString(PanelKeySection, *GetPanelShortcutConfigKey(Shortcut), *GetDefaultPanelKey(Shortcut).GetFName().ToString(), GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}

FString FLFClientSettings::GetPanelShortcutSummary()
{
	return FString::Printf(TEXT("%s inventory   |   %s map   |   %s crafting   |   %s social   |   %s sheet   |   %s settlements   |   %s missions"),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::Inventory)),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::Map)),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::Crafting)),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::Social)),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::CharacterSheet)),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::Settlement)),
		*DescribePanelKey(GetPanelKey(ELFPanelShortcut::Mission)));
}
