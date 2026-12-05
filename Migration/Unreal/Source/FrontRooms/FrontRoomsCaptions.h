#pragma once

#include "CoreMinimal.h"

class UWorld;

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

    void Post(UWorld* World, const TCHAR* Text, TOptional<FVector> Source = {},
        float Seconds = 2.5f, float RangeCm = 0.f);
}
