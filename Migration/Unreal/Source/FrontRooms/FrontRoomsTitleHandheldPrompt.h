#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsTitleControlsLegend.h"
#include "FrontRoomsTouchDisplay.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsTitlePrompt.hpp"
#include "../../../UnrealCore/FrontRoomsTouchLegendGlyphs.hpp"

class APlayerController;
class FSlateWindowElementList;
class UTexture2D;
struct FGeometry;

enum class EFrontRoomsTitleInput : uint8 { Touch, KeyboardMouse, Gamepad };

FrontRoomsTitleControlsLegend::EInputDevice FrontRoomsTitleDevice(const APlayerController* Player, EFrontRoomsTitleInput Input);

class FFrontRoomsTitleHandheldPrompt
{
public:
    void Update(double Now, bool bPromptReady, const FrontRoomsTouchDisplay::FViewport& Display);
    void PrepareGlyphs(float Density);
    int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FrontRoomsTouchDisplay::FViewport& Display, const APlayerController* Player,
        FStringView Language, EFrontRoomsTitleInput Input, bool bBodyDoors) const;

private:
    struct FGlyphArt
    {
        TStrongObjectPtr<UTexture2D> Texture;
        FSlateBrush Brush;
    };

    frontrooms::migration::titlePrompt::HandheldCardMotion CardMotion;
    TArray<FGlyphArt> Glyphs;
    int32 RasterSize = 0;
};
