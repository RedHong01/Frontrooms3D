#pragma once

#include "CoreMinimal.h"

class AActor;
class UTexture;
class UTexture2D;

namespace FrontRoomsLandingPlacard
{
    struct FPiece
    {
        FString Texture;
        FIntRect Rect;
    };

    struct FPrint
    {
        FString Level;
        FString Base;
        FString Glow;
        TArray<FString> Lines;
        TArray<FPiece> Pieces;
    };

    TOptional<FPrint> ReadPrint(int32 Floor, bool bLocked, FStringView Language);
    UTexture* MountPrint(AActor& Owner, const FPrint& Print, FStringView Language);
    UTexture2D* LoadTexture(const FString& Entry, FStringView Language);
    FTransform Placement(const FVector& DoorThreshold, const FTransform& Map, bool bWalkableStair);
}
