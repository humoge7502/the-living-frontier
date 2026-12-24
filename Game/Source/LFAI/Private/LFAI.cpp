#include "LFAI.h"

DEFINE_LOG_CATEGORY(LogLFAI);

#define LOCTEXT_NAMESPACE "FLFAIModule"

void FLFAIModule::StartupModule()
{
    UE_LOG(LogLFAI, Log, TEXT("LFAI started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFAIModule, LFAI)
