using UnrealBuildTool;

public class OpenUIEditor : ModuleRules
{
    public OpenUIEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "UMG", "InputCore", "OpenUIRuntime"
        });
    }
}
