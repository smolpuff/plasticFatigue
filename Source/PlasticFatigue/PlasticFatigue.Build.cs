using UnrealBuildTool;
public class PlasticFatigue : ModuleRules
{
    public PlasticFatigue(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {"SlateCore", "Slate", "EOSShared", "EOSSDK", "ApplicationCore"});
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Json", "JsonUtilities", "RHI", "RenderCore", "Niagara", "Sockets"
        });
    }
}
