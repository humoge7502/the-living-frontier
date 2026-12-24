#include "LFUI.h"

DEFINE_LOG_CATEGORY(LogLFUI);

#define LOCTEXT_NAMESPACE "FLFUIModule"

void FLFUIModule::StartupModule()
{
    UE_LOG(LogLFUI, Log, TEXT("LFUI started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFUIModule, LFUI)
