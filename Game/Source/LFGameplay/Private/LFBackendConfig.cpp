#include "LFBackendConfig.h"

FString ULFBackendConfig::BuildBaseUrl() const
{
	FString Host = NakamaHost;
	Host.TrimStartAndEndInline();

	// Reject anything that cannot produce a usable URL. An empty host previously reached libcurl
	// as "http:/v2/..." and surfaced as "Could not resolve host: v2", which pointed at the wrong
	// subsystem entirely.
	if (Host.IsEmpty())
	{
		return FString();
	}

	// Accept a host that already carries a scheme so an operator can paste a full URL after all;
	// the config parser truncation only affects values stored with "//", not runtime input.
	if (!Host.Contains(TEXT("://")))
	{
		Host = FString::Printf(TEXT("%s://%s"), bUseTls ? TEXT("https") : TEXT("http"), *Host);
	}

	// Only append the port when the *host part* does not already carry one. Checking the whole
	// string was wrong: the scheme separator "://" itself contains a colon, so the check always
	// passed and the port was dropped, sending every request to port 80 (verified 2026-12-26:
	// libcurl reported "Trying 127.0.0.1:80" and the auth call failed with ConnectionError).
	const int32 SchemeEnd = Host.Find(TEXT("://"), ESearchCase::IgnoreCase);
	const int32 HostStart = SchemeEnd == INDEX_NONE ? 0 : SchemeEnd + 3;
	const int32 PortColon = Host.Find(TEXT(":"), ESearchCase::IgnoreCase, ESearchDir::FromStart, HostStart);

	if (NakamaPort > 0 && PortColon == INDEX_NONE)
	{
		Host = FString::Printf(TEXT("%s:%d"), *Host, NakamaPort);
	}

	return Host;
}
