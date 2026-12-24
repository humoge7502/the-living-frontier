using UnrealBuildTool;

public class LFNetworking : ModuleRules
{
    public LFNetworking(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { "Core", "LFCore", "OnlineSubsystem", "OnlineSubsystemUtils", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new string[] { });
    }
}
