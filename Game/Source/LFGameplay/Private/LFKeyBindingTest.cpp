#include "LFClientSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Unit tests for the rebindable panel shortcuts (FLFClientSettings panel-key helpers).
 * No widget is created: defaults, key validation, the duplicate rule, the summary label and a
 * save/read round trip through GGameUserSettingsIni are exercised directly. The original saved
 * keys are restored at the end of the test.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFClientSettingsPanelKeysTest,
	"LivingFrontier.Client.PanelKeyBindings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFClientSettingsPanelKeysTest::RunTest(const FString& Parameters)
{
	const int32 Count = static_cast<int32>(ELFPanelShortcut::Count);

	// Remember whatever the local ini holds so the test leaves the player's bindings untouched.
	TArray<FKey> Original;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Original.Add(FLFClientSettings::GetPanelKey(static_cast<ELFPanelShortcut>(Index)));
	}
	FLFClientSettings::ResetPanelKeys();

	// Defaults are the keys the game has always used.
	TestTrue(TEXT("inventory default is I"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory) == EKeys::I);
	TestTrue(TEXT("map default is M"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map) == EKeys::M);
	TestTrue(TEXT("crafting default is C"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Crafting) == EKeys::C);
	TestTrue(TEXT("social default is O"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Social) == EKeys::O);
	TestTrue(TEXT("character sheet default is K"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::CharacterSheet) == EKeys::K);
	TestTrue(TEXT("settlement default is N"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Settlement) == EKeys::N);
	TestTrue(TEXT("mission default is L"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Mission) == EKeys::L);
	TestTrue(TEXT("every shortcut has a config key name"), !FLFClientSettings::GetPanelShortcutConfigKey(ELFPanelShortcut::Inventory).IsEmpty());
	TestEqual(TEXT("panel name for the UI"), FLFClientSettings::GetPanelShortcutName(ELFPanelShortcut::CharacterSheet), FString(TEXT("Character sheet")));

	// Classification of keys.
	TestTrue(TEXT("a free letter is bindable"), FLFClientSettings::IsBindablePanelKey(EKeys::U));
	TestTrue(TEXT("a free function key is bindable"), FLFClientSettings::IsBindablePanelKey(EKeys::F5));
	TestFalse(TEXT("Escape is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::Escape));
	TestFalse(TEXT("Enter is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::Enter));
	TestFalse(TEXT("Tab is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::Tab));
	TestFalse(TEXT("interact E is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::E));
	TestFalse(TEXT("movement W is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::W));
	TestFalse(TEXT("sprint Shift is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::LeftShift));
	TestFalse(TEXT("jump SpaceBar is reserved"), FLFClientSettings::IsBindablePanelKey(EKeys::SpaceBar));
	TestFalse(TEXT("mouse buttons are not bindable"), FLFClientSettings::IsBindablePanelKey(EKeys::LeftMouseButton));
	TestFalse(TEXT("gamepad buttons are not bindable"), FLFClientSettings::IsBindablePanelKey(EKeys::Gamepad_FaceButton_Bottom));
	TestFalse(TEXT("an invalid key is not bindable"), FLFClientSettings::IsBindablePanelKey(EKeys::Invalid));
	TestEqual(TEXT("invalid key label"), FLFClientSettings::DescribePanelKey(EKeys::Invalid), FString(TEXT("Unbound")));

	// Round trip: rebind Inventory to U and read it back.
	TestTrue(TEXT("U is accepted for inventory"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Inventory, EKeys::U));
	TestTrue(TEXT("inventory reads back U"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory) == EKeys::U);
	const FString Summary = FLFClientSettings::GetPanelShortcutSummary();
	TestTrue(TEXT("summary shows the new inventory key"), Summary.Contains(TEXT("inventory")) && Summary.StartsWith(TEXT("U")));
	TestTrue(TEXT("summary still shows the map key"), Summary.Contains(TEXT("M map")));

	// Rejections leave the stored key unchanged.
	TestFalse(TEXT("Escape is refused for inventory"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Inventory, EKeys::Escape));
	TestFalse(TEXT("interact E is refused"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Inventory, EKeys::E));
	TestFalse(TEXT("a mouse button is refused"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Inventory, EKeys::LeftMouseButton));
	TestFalse(TEXT("a gamepad button is refused"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Inventory, EKeys::Gamepad_FaceButton_Bottom));
	TestFalse(TEXT("a key already used by another panel is refused"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Inventory, EKeys::M));
	TestTrue(TEXT("inventory is still U after the refusals"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory) == EKeys::U);
	TestTrue(TEXT("a freed key (I, after Inventory moved to U) can be reused by another panel"), FLFClientSettings::SetPanelKey(ELFPanelShortcut::Map, EKeys::I));
	TestTrue(TEXT("map now reads I"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map) == EKeys::I);

	// Reset restores every default.
	FLFClientSettings::ResetPanelKeys();
	TestTrue(TEXT("reset restores inventory I"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory) == EKeys::I);
	TestTrue(TEXT("reset restores map M"), FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map) == EKeys::M);

	// Restore the original bindings (if the local ini held custom ones).
	FLFClientSettings::ResetPanelKeys();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const ELFPanelShortcut Shortcut = static_cast<ELFPanelShortcut>(Index);
		if (!(Original[Index] == FLFClientSettings::GetDefaultPanelKey(Shortcut)))
		{
			FLFClientSettings::SetPanelKey(Shortcut, Original[Index]);
		}
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
