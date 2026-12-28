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
