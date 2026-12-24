#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogLFCore, Log, All);

/** LFCore - see Documentation/TECHNICAL_DESIGN.md. Gameplay added per-feature with tests. */
class FLFCoreModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override {}
};
