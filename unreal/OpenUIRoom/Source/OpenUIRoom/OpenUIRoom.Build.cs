using UnrealBuildTool;

public class OpenUIRoom : ModuleRules
{
    public OpenUIRoom(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "UMG", "InputCore", "Json", "OpenUIRuntime"
        });
    }
}
