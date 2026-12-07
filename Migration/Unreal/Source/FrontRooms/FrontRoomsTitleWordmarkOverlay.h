#pragma once

#include "Brushes/SlateImageBrush.h"
#include "Templates/UniquePtr.h"
#include "../../../UnrealCore/FrontRoomsTitleWordmarkMotion.hpp"

class FSlateWindowElementList;
struct FGeometry;

namespace FrontRoomsTitleOverlay
{
    class FWordmark
    {
    public:
        void Load();
        bool IsReady() const { return Solid && Near && Far; }

        void Advance(float DeltaSeconds, float FirstDoorProgress, float LogoOpacity)
        {
            Relay.Advance(DeltaSeconds, FirstDoorProgress, LogoOpacity);
        }

        int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer,
            float LogoOpacity, float CurtainOpacity, double LocalUnitsPerHandheldPoint = 0.) const;

    private:
        frontrooms::migration::title_wordmark::Motion Relay;
        TUniquePtr<FSlateVectorImageBrush> Solid;
        TUniquePtr<FSlateVectorImageBrush> Near;
        TUniquePtr<FSlateVectorImageBrush> Far;
    };
}
