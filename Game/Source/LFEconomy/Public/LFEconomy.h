#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogLFEconomy, Log, All);

/** LFEconomy - see Documentation/TECHNICAL_DESIGN.md. Gameplay added per-feature with tests. */
class FLFEconomyModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override {}
};
