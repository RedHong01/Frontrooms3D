using UnrealBuildTool;

public class FrontRoomsUICapture : ModuleRules
{
    public FrontRoomsUICapture(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "Engine", "RenderCore", "Renderer", "RHI" });
    }
}
