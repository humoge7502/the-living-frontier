#include "LFGameplay.h"

DEFINE_LOG_CATEGORY(LogLFGameplay);

#define LOCTEXT_NAMESPACE "FLFGameplayModule"

void FLFGameplayModule::StartupModule()
{
    UE_LOG(LogLFGameplay, Log, TEXT("LFGameplay started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFGameplayModule, LFGameplay)
