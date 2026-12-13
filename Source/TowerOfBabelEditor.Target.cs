using UnrealBuildTool;

public class TowerOfBabelEditorTarget : TargetRules
{
	public TowerOfBabelEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TowerOfBabel");
	}
}
