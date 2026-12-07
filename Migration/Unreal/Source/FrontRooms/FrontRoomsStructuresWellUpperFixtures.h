#pragma once

#include "FrontRoomsStructuresSP3Lighting.h"

class AActor;
class USceneComponent;

namespace FrontRoomsStructuresWellUpperFixtures
{
    struct FState
    {
        bool Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal);
        void Tick(float Seconds,FVector Eye,bool bReduceFlashing,TFunctionRef<bool(FVector)> IsVisible,bool bGameModes=true);
        int32 OfficeTroffers=0;
        int32 Level0Troffers=0;
        int32 GlassUplights=0;

    private:
        TOptional<FrontRoomsStructuresSP3::FLighting> Lighting;
    };
}
