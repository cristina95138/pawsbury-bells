using UnrealBuildTool;

public class PawsBeforeDawn : ModuleRules
{
	public PawsBeforeDawn(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Json", "Sockets", "NetCore", "Slate", "SlateCore" });
	}
}
