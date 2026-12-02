using UnrealBuildTool;

public class PawsBeforeDawnTarget : TargetRules
{
	public PawsBeforeDawnTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("PawsBeforeDawn");
	}
}
