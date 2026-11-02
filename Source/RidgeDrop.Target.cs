using UnrealBuildTool;

public class RidgeDropTarget : TargetRules
{
	public RidgeDropTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("RidgeDrop");
	}
}
