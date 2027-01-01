#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsTitleControlsLegend.h"
#include "FrontRoomsTouchDisplay.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsPhoneHintLayout.hpp"

class FSlateWindowElementList;
class UTexture2D;

namespace FrontRoomsPhoneHintSlate
{
    namespace Layout = frontrooms::migration::phone_hint_layout;
    using EDevice = FrontRoomsTitleControlsLegend::EInputDevice;

    enum class EShape : uint8 { Key, Face, Shoulder, Trigger, Dpad, Menu, NintendoMenu };
    enum class EMark : uint8
    {
        None, Cross, Circle, Square, Triangle, Up, Down, Left, Right, Vertical, Horizontal, AllArms, Lines, Plus
    };

    struct FBinding
    {
        FKey Key;
        FString DisplayName;
        TOptional<bool> Pressed;
    };

    struct FKeyCap
    {
        EShape Shape = EShape::Key;
        EMark Mark = EMark::None;
        FString Legend;
        TOptional<bool> Pressed;
    };

    using FKeys = TArray<FKeyCap, TInlineAllocator<4>>;
    FKeys MakeKeyCaps(TConstArrayView<FBinding> Paths, EDevice Device);

    struct FRow
    {
        FKeys Keys;
        FString Verb;
        FString Head, Dot, Tail; // The runs of a words line. Head stands before the keys of any other.
        float Alpha = 0.f; // Already includes the portable state's dim/fade factor.
        bool bWords = false;
        bool bPressed = false;

        void SetWords(FStringView TranslatedWords);
    };

    struct FView
    {
        // Absolute coordinates in physical viewport pixels, with a bottom-left origin.
        FVector2D ViewportPixels = FVector2D::ZeroVector;
        Layout::Rect BodyPixels, GlassPixels, BleedSafePixels;
        FrontRoomsTouchDisplay::FViewport Display;
        FString Language;
        bool bDesktopAtRight = true;
        bool bReducedMotion = false;
        bool bWayBack = false; // One line at the right edge for the lowered phone, in place of the column beside the raised one.
    };

    class FPainter
    {
    public:
        // Pass all allocated slots in original top-to-bottom order, even when a slot's alpha is zero.
        int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
            const FView& View, TConstArrayView<FRow> Rows) const;
#if WITH_DEV_AUTOMATION_TESTS
        Layout::Rect PaintedPixelsForTest() const { return PaintedPixels; }
#endif

    private:
        struct FMask
        {
            TStrongObjectPtr<UTexture2D> Texture;
            FSlateBrush Brush;
        };

        const FSlateBrush* Mask(EShape Shape, EMark Mark, FVector2D Size, float Stroke, float Margin, float Density) const;
        mutable TMap<FString, TSharedPtr<FMask>> Masks;
#if WITH_DEV_AUTOMATION_TESTS
        mutable Layout::Rect PaintedPixels;
#endif
    };
}
