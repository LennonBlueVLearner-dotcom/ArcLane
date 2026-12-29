using UnrealBuildTool;

public class ArcLane : ModuleRules
{
    public ArcLane(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "PhysicsCore", "InputCore", "ArcSight", "ArcEdge", "ProceduralMeshComponent" });
    }
}
