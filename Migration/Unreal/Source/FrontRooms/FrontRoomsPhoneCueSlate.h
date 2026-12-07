#pragma once

#include "CoreMinimal.h"
#include "Fonts/FontCache.h"
#include "../../../UnrealCore/FrontRoomsPhoneCueLayout.hpp"

struct FGeometry;
class FSlateWindowElementList;

namespace FrontRoomsPhoneCueSlate
{
    namespace Cue = frontrooms::migration::phone_touch_cues;
    namespace Layout = frontrooms::migration::phone_cue_layout;

    struct FFrame
    {
        Layout::View View;
        Cue::Chrome Chrome;
        FString Language;
        float PixelsPerPoint = 1.f;
    };

    class FPainter
    {
    public:
        // Bounds are in the frame's bottom-left points. Use Chrome.edge/aside.hit to decide whether they receive input.
        Layout::Layout Measure(const FFrame& Frame) const;
        int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
            const FFrame& Frame, float WidgetOpacity = 1.f) const;

    private:
        struct FLabel
        {
            TSharedPtr<const FShapedGlyphSequence> Glyphs;
            Layout::TextMetrics Metrics;
            FVector2D InkCentre = FVector2D::ZeroVector;
        };

        void MeasureLabels(FStringView Language, float Density) const;

        mutable FString CachedLanguage;
        mutable float CachedDensity = 0.f;
        mutable FLabel Phone, Aside;
    };
}
