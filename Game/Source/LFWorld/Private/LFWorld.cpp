#include "LFWorld.h"

DEFINE_LOG_CATEGORY(LogLFWorld);

#define LOCTEXT_NAMESPACE "FLFWorldModule"

void FLFWorldModule::StartupModule()
{
    UE_LOG(LogLFWorld, Log, TEXT("LFWorld started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFWorldModule, LFWorld)
