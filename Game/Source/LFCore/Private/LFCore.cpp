#include "LFCore.h"

DEFINE_LOG_CATEGORY(LogLFCore);

#define LOCTEXT_NAMESPACE "FLFCoreModule"

void FLFCoreModule::StartupModule()
{
    UE_LOG(LogLFCore, Log, TEXT("LFCore started (Phase 1 skeleton)."));
}

#undef LOCTEXT_NAMESPACE

// LFCore is the primary game module: in monolithic Game/Server targets this macro defines
// GInternalProjectName / GIsGameAgnosticExe / GForeignEngineDir (Core.h). Without it the
// LivingFrontier Game target links with unresolved externals.
IMPLEMENT_PRIMARY_GAME_MODULE(FLFCoreModule, LFCore, "LFCore");
