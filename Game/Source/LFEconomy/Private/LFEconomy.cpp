#include "LFEconomy.h"

DEFINE_LOG_CATEGORY(LogLFEconomy);

#define LOCTEXT_NAMESPACE "FLFEconomyModule"

void FLFEconomyModule::StartupModule()
{
    UE_LOG(LogLFEconomy, Log, TEXT("LFEconomy started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFEconomyModule, LFEconomy)
