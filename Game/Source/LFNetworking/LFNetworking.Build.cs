using UnrealBuildTool;

public class LFNetworking : ModuleRules
{
    public LFNetworking(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { "Core", "LFCore", "OnlineSubsystem", "OnlineSubsystemUtils", "CoreUObject", "Engine", "InputCore" });

        // Nakama transport (Backend/nakama): HTTP for authentication, WebSocket for RPCs.
        // JSON is hand-rolled in FJsonObject to keep the wire contract explicit and testable.
        PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "WebSockets", "Json" });
    }
}
