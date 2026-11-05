using UnrealBuildTool;
public class PlasticFatigueTarget : TargetRules
{
    public PlasticFatigueTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("PlasticFatigue");
    }
}
