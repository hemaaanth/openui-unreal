using UnrealBuildTool;

public class OpenUIRoomEditorTarget : TargetRules
{
    public OpenUIRoomEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("OpenUIRoom");
    }
}
