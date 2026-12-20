using System.IO;
using UnrealBuildTool;

public class OpenUIRuntime : ModuleRules
{
    public OpenUIRuntime(ReadOnlyTargetRules Target) : base(Target)
    {
        // Keep UE macros and shared headers out of the standard C++ core.
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "Private", "Vendored", "include"));
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "Slate", "SlateCore", "UMG", "InputCore", "Json"
        });
    }
}
