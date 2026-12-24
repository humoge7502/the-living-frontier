#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogLFNetworking, Log, All);

/** LFNetworking - see Documentation/TECHNICAL_DESIGN.md. Gameplay added per-feature with tests. */
class FLFNetworkingModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override {}
};
