using UnrealBuildTool;
using System.Collections.Generic;

public class LivingFrontierEditorTarget : TargetRules
{
	public LivingFrontierEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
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
