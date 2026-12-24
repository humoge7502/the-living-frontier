#include "LFCharacters.h"

DEFINE_LOG_CATEGORY(LogLFCharacters);

#define LOCTEXT_NAMESPACE "FLFCharactersModule"

void FLFCharactersModule::StartupModule()
{
    UE_LOG(LogLFCharacters, Log, TEXT("LFCharacters started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFCharactersModule, LFCharacters)
