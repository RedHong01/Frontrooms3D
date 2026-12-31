#include "FrontRoomsTracedLight.h"

#include "Components/LightComponent.h"
#include "Engine/Scene.h"
#include "HAL/IConsoleManager.h"
#include "RenderUtils.h"

bool FrontRoomsTracedLight::IsLive()
{
    const auto Find = [](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleVariable(Name); };
    static const IConsoleVariable* Method = Find(TEXT("r.DynamicGlobalIlluminationMethod"));
    static const IConsoleVariable* const Switches[] = {
        Find(TEXT("r.Lumen.DiffuseIndirect.Allow")), Find(TEXT("r.Lumen.HardwareRayTracing")),
        Find(TEXT("r.MegaLights.EnableForProject")), Find(TEXT("r.MegaLights.Allowed")),
    };
    if (!Method || Method->GetInt() != EDynamicGlobalIlluminationMethod::Lumen) return false;
    for (const IConsoleVariable* Switch : Switches)
        if (!Switch || Switch->GetInt() == 0) return false;
    return IsRayTracingEnabled();
}

void FrontRoomsTracedLight::SetLightFunction(ULightComponent& Light, UMaterialInterface* Material)
{
    Light.bAllowMegaLights = !Material;
    Light.SetLightFunctionMaterial(Material);
}

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    int32 PaintedTests = 0;
    const FName PaintedTestTag(TEXT("FrontRooms.PaintedForTest"));

    IConsoleVariable& AllowTracing() { return *IConsoleManager::Get().FindConsoleVariable(TEXT("r.MegaLights.Allowed")); }
}

FrontRoomsTracedLight::FPaintedForTest::FPaintedForTest()
{
    if (PaintedTests++ > 0) return;
    // Taken back afterwards, not written back: a value left by the console would shut out the graphics levels' own.
    AllowTracing().Set(0, IConsoleVariable::FSetContext(ECVF_SetByConsole, PaintedTestTag));
}

FrontRoomsTracedLight::FPaintedForTest::~FPaintedForTest()
{
    if (--PaintedTests == 0) AllowTracing().Unset(ECVF_SetByConsole, PaintedTestTag);
}
#endif
