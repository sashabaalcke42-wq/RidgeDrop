using UnrealBuildTool;

public class RidgeDropEditorTarget : TargetRules
{
	public RidgeDropEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("RidgeDrop");
	}
}
