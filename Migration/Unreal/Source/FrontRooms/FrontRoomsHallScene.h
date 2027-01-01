#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsHallScene.hpp"

class AFrontRoomsRelayActor;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** The hall behind the reception's glass: the desk at its far end with its phone, and the scene that plays there once. */
struct FFrontRoomsHallScene
{
    explicit FFrontRoomsHallScene(const frontrooms::migration::hall_scene::Places& Places) : Scene(Places) {}

    frontrooms::migration::hall_scene::Scene Scene;
    TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<3>> Furniture;
    TWeakObjectPtr<UStaticMeshComponent> Phone;
    // A ringing phone is read from the far end of the hall by a red glow on its lamp and a red light round it.
    TWeakObjectPtr<UStaticMeshComponent> Glow;
    TWeakObjectPtr<UMaterialInstanceDynamic> GlowInk;
    TWeakObjectPtr<UPointLightComponent> RingLight;
    TWeakObjectPtr<AFrontRoomsRelayActor> Body;
    float RingClock = 0.f;
    bool bStands = false;
};
