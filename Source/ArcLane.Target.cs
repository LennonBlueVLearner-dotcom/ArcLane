using UnrealBuildTool;

public class ArcLaneTarget : TargetRules
{
    public ArcLaneTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("ArcLane");
    }
}
