using UnrealBuildTool;
using System.Collections.Generic;

public class LivingFrontierTarget : TargetRules
{
	public LivingFrontierTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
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
