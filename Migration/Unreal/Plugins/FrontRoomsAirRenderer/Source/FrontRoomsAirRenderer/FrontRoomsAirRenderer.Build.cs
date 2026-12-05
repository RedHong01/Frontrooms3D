using UnrealBuildTool;
using System.IO;

public class FrontRoomsAirRenderer : ModuleRules
{
    public FrontRoomsAirRenderer(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "RHI" });
        PrivateDependencyModuleNames.AddRange(new[] { "Projects", "RenderCore", "Renderer" });
        // The phone inverts the view's actual combined tone LUT. Keep this installed-engine access in the renderer module.
        PrivateIncludePaths.Add(Path.Combine(EngineDirectory, "Source/Runtime/Renderer/Private"));
        PrivateIncludePaths.Add(Path.Combine(EngineDirectory, "Source/Runtime/Renderer/Internal"));
    }
}