#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

class FFrontRoomsAirRendererModule final : public IModuleInterface
{
public:
    void StartupModule() override
    {
        const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("FrontRoomsAirRenderer"));
        check(Plugin.IsValid());
        AddShaderSourceDirectoryMapping(TEXT("/FrontRoomsAir"), FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders")));
    }
};

IMPLEMENT_MODULE(FFrontRoomsAirRendererModule, FrontRoomsAirRenderer)