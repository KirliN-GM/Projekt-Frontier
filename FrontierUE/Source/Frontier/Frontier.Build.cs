using UnrealBuildTool;

public class Frontier : ModuleRules
{
    public Frontier(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "SlateCore", "Json", "MeshDescription", "StaticMeshDescription" });
    }
}
