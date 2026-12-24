#include "LFCore.h"

DEFINE_LOG_CATEGORY(LogLFCore);

#define LOCTEXT_NAMESPACE "FLFCoreModule"

void FLFCoreModule::StartupModule()
{
    UE_LOG(LogLFCore, Log, TEXT("LFCore started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFCoreModule, LFCore)
