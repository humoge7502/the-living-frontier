using UnrealBuildTool;

public class LFGameplay : ModuleRules
{
    public LFGameplay(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { "Core", "LFCore", "CoreUObject", "Engine", "InputCore" });

        // Json must be PUBLIC, not private: LFSettlementRegistry's world-document serialisation
        // reaches FJsonValue/FJsonSerializer, and any translation unit that includes those
        // declarations needs the module's import library at link time. Declared private, the
        // dependent module compiled but failed to link with ~30 unresolved FJsonValue symbols
        // (2026-12-27) - an error that reads like missing code but is purely link visibility.
        PublicDependencyModuleNames.AddRange(new string[] { "Json" });

        // RHI: LFAutoTestReporter reads GUsingNullRHI (RHIGlobals.h) to label its PERF window as
        // simulation-only or real-renderer; the symbol lives in the RHI module and is not exported
        // through Engine alone (LNK2019 GRHIGlobals without this, 2026-12-28).
        PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore", "LFNetworking", "RHI" });
    }
}
