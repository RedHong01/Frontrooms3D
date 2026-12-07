#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsTouchDisplay.h"
#include "../../../UnrealCore/FrontRoomsLandingTranscript.hpp"

struct FFrontRoomsLandingTranscript
{
    using EKind = frontrooms::migration::landingTranscript::LineKind;

    struct FLine
    {
        FString Text;
        EKind Kind;
    };

    TArray<FLine> Lines;
    FString Language;
};

namespace FrontRoomsLandingTranscript
{
    namespace read = frontrooms::migration::landingTranscript;

    inline read::ViewLayout Layout(const FrontRoomsTouchDisplay::FViewport& View, const read::Layout& Controls)
    {
        TArray<read::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
        for (const FVector4f& Shape : View.Cutouts)
            Cutouts.Add({Shape.X, Shape.Y, Shape.Z, Shape.W});
        const auto& Insets = View.BleedInsets;
        const auto& Corners = View.CornerPoints;
        const read::DisplayShape Display{Controls.Frame(),
            {Insets.Left, Insets.Bottom, float(View.Points.X - Insets.Right), float(View.Points.Y - Insets.Top)},
            {Corners.X, Corners.Y, Corners.Z, Corners.W},
            {Cutouts.GetData(), static_cast<size_t>(Cutouts.Num())}};
        return read::Arrange(Display, Controls);
    }
}
