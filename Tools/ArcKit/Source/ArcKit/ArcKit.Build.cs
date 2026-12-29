using UnrealBuildTool;

public class ArcKit : ModuleRules
{
    public ArcKit(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "PhysicsCore", "UnrealEd", "Kismet", "KismetCompiler",
            "BlueprintGraph", "AssetRegistry", "ArcSight", "ArcEdge"
        });
    }
}
