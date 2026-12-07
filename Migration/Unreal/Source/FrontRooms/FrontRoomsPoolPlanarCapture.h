#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsPoolPlanar.hpp"

class AFrontRoomsPoolRouteWorld;
class APlayerController;
class UPrimitiveComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

namespace FrontRoomsPoolPlanarCapture
{
    using frontrooms::migration::pool_planar::Tier;

    struct FWaterSheet
    {
        FBox DrawableBounds{ForceInit}, RoomBounds{ForceInit};
        double SurfaceZ = 0.;
        bool bRefract = true;
    };

    struct FPublishedPlane
    {
        UTextureRenderTarget2D* Texture = nullptr;
        FMatrix WorldToClip = FMatrix::Identity;
        int32 HeightMillimetres = 0;
        uint64 CaptureFrame = 0;
        FIntPoint ImageSize = FIntPoint::ZeroValue;
    };

    // The route supplies only its current ranked genuine optical sheets (at most 12), in source order.
    // Update after the local camera moves and only before main view rendering. Frames expire on Reset or the next Update.
    class FState final
    {
    public:
        FState() = default;
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        void Update(AFrontRoomsPoolRouteWorld& Owner, const APlayerController& Player, Tier Quality,
            TConstArrayView<FWaterSheet> Sheets, TConstArrayView<UPrimitiveComponent*> ExcludedPrimitives);
        void Reset();
        TConstArrayView<FPublishedPlane> Planes() const { return Published; }

    private:
        struct FSlot
        {
            TWeakObjectPtr<USceneCaptureComponent2D> Capture;
            FPublishedPlane Frame;
            bool bHasKey = false;
        };

        static void Clear(FSlot& Slot);
        FSlot Slots[2];
        TArray<FPublishedPlane, TInlineAllocator<2>> Published;
        TWeakObjectPtr<AFrontRoomsPoolRouteWorld> OwnedRoute;
        FString PlanHash;
        uint64 LastUpdateFrame = MAX_uint64;
    };
}
