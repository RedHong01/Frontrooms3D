#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

/** The imported HALVERSON sensor. The origin remains on the ceiling and the green pilot is an emissive surface. */
namespace FrontRoomsRoomMarkerArt
{
    bool Spawn(AActor& Owner, USceneComponent& Parent, FVector LocalCeiling, float Yaw,
        bool bStair, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
}
