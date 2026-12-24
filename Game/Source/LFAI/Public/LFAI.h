#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogLFAI, Log, All);

/** LFAI - see Documentation/TECHNICAL_DESIGN.md. Gameplay added per-feature with tests. */
class FLFAIModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override {}
};
