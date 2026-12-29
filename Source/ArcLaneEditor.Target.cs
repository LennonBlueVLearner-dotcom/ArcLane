using UnrealBuildTool;

public class ArcLaneEditorTarget : TargetRules
{
    public ArcLaneEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("ArcLane");
    }
}
