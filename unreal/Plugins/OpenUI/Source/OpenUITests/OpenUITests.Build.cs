using UnrealBuildTool;

public class OpenUITests : ModuleRules
{
    public OpenUITests(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "UMG", "InputCore", "OpenUIRuntime", "Json"
        });
    }
}
