#pragma once

#include "Components/SpotLightComponent.h"
#include "CoreMinimal.h"
#include "FrontRoomsPanelLight.generated.h"

class URectLightComponent;

/**
 * The spot of a ceiling panel. While the light is traced it shines from the whole lens instead of from one point:
 * the same power and the same cone, with a shadow of its own at any distance.
 * The scene writes power, colour and visibility to this component in both lightings and need not know which one is on.
 */
UCLASS(NotBlueprintable, Transient)
class UFrontRoomsPanelLightComponent : public USpotLightComponent
{
    GENERATED_BODY()

public:
    /** The box of the lens, in the space this component is placed in. */
    void SetLens(const FBox& Box);
    /** A flat lens right in front of this component, this wide along its Y axis and this high along its Z axis. */
    void SetLens(double Width, double Height);

    const URectLightComponent* TracedLight() const { return Area; }

protected:
    void OnRegister() override;
    void OnUnregister() override;
    void OnVisibilityChanged() override;

private:
    void Refresh();
    void Mirror();

    UPROPERTY(Transient)
    TObjectPtr<URectLightComponent> Area;

    FBox Lens = FBox(ForceInit);
    bool bLensInOwnSpace = false;
};

namespace FrontRoomsPanelLight
{
    /**
     * The source's lamps go out 16 m away, where its painted ambient takes over. Traced rooms are lit by their lamps alone,
     * so there they reach twice as far: the fades are asked about half the distance.
     */
    inline float FadeDistance(float Distance, bool bTraced) { return bTraced ? Distance * .5f : Distance; }

    /** The share of such a lamp's light that bounces: none of it while the bounce is painted. */
    float Bounce(bool bTraced);

    /** For a bare lamp whose bounce and shadow the source paints or leaves out: it throws its own while the light is traced. */
    void Trace(ULightComponent* Light, bool bTraced);

    /** For a bare lamp whose scene never asks for its bounce. Its shadow stays the scene's. */
    void Share(ULightComponent& Light);

    /** For a lamp whose scene never asks for its shadow: it throws one while the light is traced. */
    void Follow(ULightComponent& Light);

    /** For what stands in for bounced light, be it a lamp or a glow painted on a ceiling: it is gone while the light is traced. */
    void StandIn(USceneComponent& Part);
}
