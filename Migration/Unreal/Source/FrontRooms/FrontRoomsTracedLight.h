#pragma once

class ULightComponent;
class UMaterialInterface;

/**
 * The map is lit in one of two ways.
 *
 * Traced: lamps have the size of their lenses and cast soft shadows through MegaLights, and Lumen carries their bounce.
 * Painted: the source's own stand-ins for that, which are masked spots, shadow maps near the player and a painted ambient.
 */
namespace FrontRoomsTracedLight
{
    /** True while the graphics card traces the light. The room shells need it: without it Lumen does not see them. */
    bool IsLive();

    /** Our light functions read the lit surface's world position, which MegaLights cannot do, so these lights stay out of it. */
    void SetLightFunction(ULightComponent& Light, UMaterialInterface* Material);

#if WITH_DEV_AUTOMATION_TESTS
    /** Holds a test to the painted lighting on a machine that could trace, for as long as one of these lives. */
    struct FPaintedForTest : FNoncopyable
    {
        FPaintedForTest();
        ~FPaintedForTest();
    };
#endif
}
