#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsWallFixtureVisuals.h"

class AActor;
class UMaterialInterface;
class USceneComponent;

namespace FrontRoomsTitleVignetteArt { struct FInstance; }

namespace FrontRoomsTitleWallFixtures
{
    class FSlot
    {
    public:
        void Build(AActor& Owner, USceneComponent& Root, int32 InitialSequence, UMaterialInterface& Wall);
        void Refresh(AActor& Owner, USceneComponent& Root, const FrontRoomsTitleVignetteArt::FInstance& Art,
            bool bOfficeVignette, bool bVisible, FVector Eye, float LodBias, bool bHoldDetail);
        void Reset();

    private:
        FrontRoomsWallFixtureVisuals::FChunk Lobby;
        FrontRoomsWallFixtureVisuals::FChunk Office;
        bool bOfficeAttached = false;
    };
}
