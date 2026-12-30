using UnrealBuildTool;

public class Frontier : ModuleRules
{
    public Frontier(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AudioMixer" });
        PrivateDependencyModuleNames.AddRange(new[] { "RHI", "RenderCore", "Sockets", "Slate", "SlateCore", "Json", "MeshDescription", "StaticMeshDescription", "ProceduralMeshComponent", "ApplicationCore" });
    }
}
