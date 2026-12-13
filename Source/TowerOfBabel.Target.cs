using UnrealBuildTool;

public class TowerOfBabelTarget : TargetRules
{
	public TowerOfBabelTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TowerOfBabel");
	}
}
