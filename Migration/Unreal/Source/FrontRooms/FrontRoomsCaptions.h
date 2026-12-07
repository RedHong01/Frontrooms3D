#pragma once

#include "CoreMinimal.h"

class UWorld;
struct FMargin;

namespace FrontRoomsCaptions
{
    struct FLine
    {
        FString Text;
        TOptional<FVector> Source;
        float Remaining;
    };

    // Keep original English keys for deduplication, and localize only when drawing.
    struct FQueue
    {
        TArray<FLine, TInlineAllocator<3>> Lines;

        void Post(const TCHAR* Text, TOptional<FVector> Source = {}, float Seconds = 2.5f);
        void Advance(float Seconds);
        static const TCHAR* Direction(FVector Eye, FVector Forward, FVector Source);
        static FString Format(const FLine& Line, FVector Eye, FVector Forward,
            TFunctionRef<FString(const FString&)> Translate);
    };

    bool PhoneOverlapsCaption(FVector2D PhoneBounds, double PhoneViewportWidth, double ViewportWidth,
        double CaptionWidth);

    struct FHandheldLayout
    {
        static constexpr double FontPoints = 17.;
        static constexpr double WrapPoints = 220.;

        FVector2D TopCentre;
        double PanelHeight;

        double RowCentreY(int32 Row) const;
        double ClearPhone(FVector2D Frame, const FBox2D& BodyPixels, FVector2D ViewportPixels, double Lift) const;
    };

    FHandheldLayout LayoutHandheld(FVector2D Frame, const FMargin& BleedInsets, int32 RowCount);
    const TCHAR* HandheldFace(FStringView Language);

    void Post(UWorld* World, const TCHAR* Text, TOptional<FVector> Source = {},
        float Seconds = 2.5f, float RangeCm = 0.f);
}
