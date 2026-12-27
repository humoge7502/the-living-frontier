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

        PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore", "LFNetworking" });
    }
}
