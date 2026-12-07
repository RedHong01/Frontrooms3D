#pragma once

#include "CoreMinimal.h"
#include "Layout/SlateRect.h"
#include "Misc/Attribute.h"
#include "Templates/SharedPointer.h"

class APlayerController;
class SWidget;

namespace FrontRoomsSettingsPhonePreview
{
    // The same subject follows the focused or unfolded row into a latched full-screen preview.
    enum class ESubject : uint8 { TextSize, Screen, MapArrow };

    struct FState
    {
        ESubject Subject = ESubject::Screen;
        int32 TextPercent = 100;
        bool bDark = false;
        bool bMapArrow = false;
        bool bUseRaisedBody = false;
    };

    // Aperture is the picture alone, starting at the widget's top left. Zero uses the allocated widget size.
    // Set bUseRaisedBody only for the full-screen view when the authored handset is already fully raised.
    TSharedRef<SWidget> Create(APlayerController& Player, TAttribute<TOptional<FState>> State,
        TAttribute<FVector2D> Aperture = FVector2D::ZeroVector);

    FSlateRect SolidBounds(FIntPoint Viewport, const FState& State, FVector2D Aperture);
}
