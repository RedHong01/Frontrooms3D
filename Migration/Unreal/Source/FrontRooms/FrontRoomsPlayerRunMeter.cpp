#include "FrontRoomsPlayerRunMeter.h"

#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void UFrontRoomsPlayerRunMeter::SetMeterState(bool bShown, int32 Segments)
{
    const ESlateVisibility Desired = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    if (Desired != GetVisibility()) SetVisibility(Desired);
    if (Filled != Segments)
    {
        Filled = Segments;
        InvalidateLayoutAndVolatility();
    }
}

int32 UFrontRoomsPlayerRunMeter::NativePaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const
{
    const FVector2D Size = Geometry.GetLocalSize();
    const float Scale = static_cast<float>(Size.Y / 1080.0);
    if (Scale <= UE_SMALL_NUMBER) return Layer;
    const FVector2D Centre = Size * 0.5;
    const FVector2D SegmentSize = FVector2D(24.0, 6.0) * Scale;
    const FSlateBrush* Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const FVector2D At = Centre + FVector2D(-60.0 + Index * 30.0, 92.0) * Scale - SegmentSize * 0.5;
        const FLinearColor Tint = Index < Filled ? FLinearColor(0.957f, 0.875f, 0.231f) : FLinearColor(1.f, 1.f, 1.f, 0.25f);
        const FPaintGeometry Rect = Geometry.ToPaintGeometry(FVector2f(SegmentSize), FSlateLayoutTransform(FVector2f(At)));
        FSlateDrawElement::MakeBox(Elements, Layer + 1, Rect, Brush, ESlateDrawEffect::None, Tint);
    }
    return Layer + 1;
}
