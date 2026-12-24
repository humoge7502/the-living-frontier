using UnrealBuildTool;
using System.Collections.Generic;

public class LivingFrontierServerTarget : TargetRules
{
	public LivingFrontierServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[]
		{
			"LFCore",
			"LFGameplay",
			"LFCharacters",
			"LFWorld",
			"LFNetworking",
			"LFEconomy",
			"LFAI",
			"LFUI",
		});
	}
}
