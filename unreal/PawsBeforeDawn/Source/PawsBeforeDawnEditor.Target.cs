using UnrealBuildTool;

public class PawsBeforeDawnEditorTarget : TargetRules
{
	public PawsBeforeDawnEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("PawsBeforeDawn");
	}
}
