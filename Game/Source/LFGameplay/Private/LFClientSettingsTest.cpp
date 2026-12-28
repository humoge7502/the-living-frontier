#include "LFClientSettings.h"
#include "Misc/AutomationTest.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Unit tests for the client-side mouse-look sensitivity setting (FLFClientSettings).
 * No widget is created: clamping, the effective multiplier, labels and a save/read round trip
 * through GGameUserSettingsIni are exercised directly. The original saved value is restored.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLFClientSettingsLookSensitivityTest,
	"LivingFrontier.Client.LookSensitivity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLFClientSettingsLookSensitivityTest::RunTest(const FString& Parameters)
{
	// Clamping / NaN safety.
	TestEqual(TEXT("below the minimum clamps to the minimum"),
		FLFClientSettings::ClampLookSensitivity(0.01f), FLFClientSettings::MinLookSensitivity, 0.0001f);
	TestEqual(TEXT("above the maximum clamps to the maximum"),
		FLFClientSettings::ClampLookSensitivity(50.f), FLFClientSettings::MaxLookSensitivity, 0.0001f);
	TestEqual(TEXT("the default is inside the range"),
		FLFClientSettings::ClampLookSensitivity(FLFClientSettings::DefaultLookSensitivity), FLFClientSettings::DefaultLookSensitivity, 0.0001f);
	TestEqual(TEXT("NaN falls back to the default"),
		FLFClientSettings::ClampLookSensitivity(std::numeric_limits<float>::quiet_NaN()), FLFClientSettings::DefaultLookSensitivity, 0.0001f);

	// Multiplier: base 2.2 scaled by sensitivity.
	TestEqual(TEXT("default sensitivity keeps the base 2.2 multiplier"),
		FLFClientSettings::GetLookMultiplierFor(1.f), 2.2f, 0.001f);
	TestEqual(TEXT("slow preset is half speed"),
		FLFClientSettings::GetLookMultiplierFor(FLFClientSettings::SlowLookSensitivity), 1.1f, 0.001f);
	TestEqual(TEXT("fast preset scales up"),
		FLFClientSettings::GetLookMultiplierFor(FLFClientSettings::FastLookSensitivity), 2.2f * 1.75f, 0.001f);
	TestEqual(TEXT("extreme sensitivity is clamped before scaling"),
		FLFClientSettings::GetLookMultiplierFor(99.f), 2.2f * FLFClientSettings::MaxLookSensitivity, 0.001f);

	// Labels.
	TestTrue(TEXT("default label"), FLFClientSettings::DescribeLookSensitivity(1.f).Contains(TEXT("1.00x (default)")));
	TestTrue(TEXT("slow label"), FLFClientSettings::DescribeLookSensitivity(0.5f).Contains(TEXT("0.50x (slow)")));
	TestTrue(TEXT("fast label"), FLFClientSettings::DescribeLookSensitivity(1.75f).Contains(TEXT("1.75x (fast)")));
	TestTrue(TEXT("custom label"), FLFClientSettings::DescribeLookSensitivity(1.2f).Contains(TEXT("1.20x")));

	// Persistence round trip through GGameUserSettingsIni, restoring the original value afterwards.
	const float Original = FLFClientSettings::GetLookSensitivity();
	FLFClientSettings::SetLookSensitivity(FLFClientSettings::SlowLookSensitivity);
	TestEqual(TEXT("slow preset is read back"),
		FLFClientSettings::GetLookSensitivity(), FLFClientSettings::SlowLookSensitivity, 0.001f);
	FLFClientSettings::SetLookSensitivity(99.f);
	TestEqual(TEXT("out-of-range write is clamped"),
		FLFClientSettings::GetLookSensitivity(), FLFClientSettings::MaxLookSensitivity, 0.001f);
	FLFClientSettings::SetLookSensitivity(Original);
	TestEqual(TEXT("original value restored"),
		FLFClientSettings::GetLookSensitivity(), Original, 0.001f);

	// Sound volume: clamp, NaN, labels and a persistence round trip (original restored).
	TestEqual(TEXT("below the minimum volume clamps to 0"),
		FLFClientSettings::ClampSfxVolume(-1.f), 0.f, 0.0001f);
	TestEqual(TEXT("above the maximum volume clamps to 1"),
		FLFClientSettings::ClampSfxVolume(5.f), 1.f, 0.0001f);
	TestEqual(TEXT("NaN volume falls back to the default"),
		FLFClientSettings::ClampSfxVolume(std::numeric_limits<float>::quiet_NaN()), 1.f, 0.0001f);
	TestTrue(TEXT("zero volume is labelled Muted"),
		FLFClientSettings::DescribeSfxVolume(0.f).Equals(TEXT("Muted")));
	TestTrue(TEXT("low preset is labelled 35%"),
		FLFClientSettings::DescribeSfxVolume(FLFClientSettings::LowSfxVolume).Equals(TEXT("35%")));
	TestTrue(TEXT("full volume is labelled 100%"),
		FLFClientSettings::DescribeSfxVolume(1.f).Equals(TEXT("100%")));
	const float OriginalSfx = FLFClientSettings::GetSfxVolume();
	FLFClientSettings::SetSfxVolume(FLFClientSettings::LowSfxVolume);
	TestEqual(TEXT("sound volume preset is read back"),
		FLFClientSettings::GetSfxVolume(), FLFClientSettings::LowSfxVolume, 0.001f);
	FLFClientSettings::SetSfxVolume(7.f);
	TestEqual(TEXT("out-of-range sound volume is clamped on write"),
		FLFClientSettings::GetSfxVolume(), FLFClientSettings::MaxSfxVolume, 0.001f);
	FLFClientSettings::SetSfxVolume(OriginalSfx);
	TestEqual(TEXT("original sound volume restored"),
		FLFClientSettings::GetSfxVolume(), OriginalSfx, 0.001f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
