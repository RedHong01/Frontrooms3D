#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;

/** The authored impact section of an ordinary door frame. Collision stays with the map door. */
struct FFrontRoomsDoorBreakFrame final
{
    bool Apply(UStaticMeshComponent& IntactFrame, int32 Stage, float BurstSign);
    void Reset();

private:
    TWeakObjectPtr<UStaticMeshComponent> Intact, Body, Insert, Teeth;
    bool bIntactWasVisible = false;
};
