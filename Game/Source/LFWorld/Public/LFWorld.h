#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogLFWorld, Log, All);

/** LFWorld - see Documentation/TECHNICAL_DESIGN.md. Gameplay added per-feature with tests. */
class FLFWorldModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override {}
};
