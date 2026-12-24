#include "LFNetworking.h"

DEFINE_LOG_CATEGORY(LogLFNetworking);

#define LOCTEXT_NAMESPACE "FLFNetworkingModule"

void FLFNetworkingModule::StartupModule()
{
    UE_LOG(LogLFNetworking, Log, TEXT("LFNetworking started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLFNetworkingModule, LFNetworking)
