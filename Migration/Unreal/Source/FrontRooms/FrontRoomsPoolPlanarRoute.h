#pragma once

#include "FrontRoomsPoolPlanarCapture.h"
#include "FrontRoomsPoolPlanarMaterialFrame.h"
#include "FrontRoomsPoolRouteWater.h"
#include "UObject/StrongObjectPtrTemplates.h"

class UMaterialInstanceDynamic;
class UTexture2D;

namespace frontrooms::migration::pool_rings { class RouteState; }

namespace FrontRoomsPoolPlanarRoute
{
    bool SupportsScene4Reflections(const UWorld* World);

    class FState final
    {
    public:
        ~FState();

        static bool Requested(const UWorld* World);
        bool Prepare(AFrontRoomsPoolRouteWorld& Owner, FrontRoomsPoolRouteWater::FRingFrame& Ripples, FString& Error);
        UMaterialInterface* Surface(FrontRoomsPoolRouteWater::EKind Kind) const;
        void Update(AFrontRoomsPoolRouteWorld& Owner, const APlayerController* Player,
            const frontrooms::migration::pool_rings::RouteState& Rings, UPrimitiveComponent& Receiver);

        TConstArrayView<FrontRoomsPoolPlanarCapture::FPublishedPlane> Captured() const { return Capture.Planes(); }
        TConstArrayView<FrontRoomsPoolPlanarCapture::FWaterSheet> Selected() const { return Sheets; }

    private:
        FrontRoomsPoolPlanarCapture::FState Capture;
        FrontRoomsPoolPlanarMaterial::FFrame Material;
        TStrongObjectPtr<UTexture2D> Blank;
        TStrongObjectPtr<UMaterialInstanceDynamic> Surfaces[3];
        TArray<FrontRoomsPoolPlanarCapture::FWaterSheet, TInlineAllocator<12>> Sheets;
        uint64 SelectionVersion = MAX_uint64;
    };
}
