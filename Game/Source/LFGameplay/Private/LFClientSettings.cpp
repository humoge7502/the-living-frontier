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
