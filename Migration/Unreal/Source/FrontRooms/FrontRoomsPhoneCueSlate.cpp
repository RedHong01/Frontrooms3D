#include "FrontRoomsPhoneCueSlate.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchHud.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

namespace FrontRoomsPhoneCueSlate
{
    namespace
    {
        FLinearColor Tint(Layout::Color Color, float Opacity)
        {
            const auto Linear = [](float Value)
            {
                return Value <= .04045f ? Value / 12.92f : FMath::Pow((Value + .055f) / 1.055f, 2.4f);
            };
            return {Linear(Color.red), Linear(Color.green), Linear(Color.blue), Color.alpha * Opacity};
        }

        constexpr float KeylineOffsets[] = {-Layout::OutlineDistance, Layout::OutlineDistance};
    }

    void FPainter::MeasureLabels(FStringView Language, float Density) const
    {
        if (CachedLanguage == Language && FMath::IsNearlyEqual(CachedDensity, Density)) return;
        if (!FSlateApplication::IsInitialized()) return;
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        if (!Renderer) return;
        const auto Cache = Renderer->GetFontCache();
        const float PointDensity = FMath::Max(.01f, Density);
        auto Font = FrontRoomsLocalizedControlFont(Language);
        Font.Size *= .75f; // Unity font pixels per display point, Slate converts font points at 96 dpi.

        const auto Shape = [&](FStringView Key)
        {
            FLabel Label;
            const FString Words = FrontRoomsPhoneText::Translate(Key, Language);
            Label.Glyphs = Cache->ShapeBidirectionalText(Words, Font, PointDensity,
                TextBiDi::ETextDirection::LeftToRight, ETextShapingMethod::FullShaping);

            const auto& Glyphs = *Label.Glyphs;
            Label.Metrics.preferredWidth = float(Glyphs.GetMeasuredWidth()) / PointDensity;
            const float Baseline = float(Glyphs.GetMaxTextHeight()) + float(Glyphs.GetTextBaseline());
            FBox2D Ink(ForceInit);
            FVector2D Advance = FVector2D::ZeroVector;
            for (const auto& Glyph : Glyphs.GetGlyphsToRender())
            {
                if (Glyph.bIsVisible)
                {
                    const auto Atlas = Cache->GetShapedGlyphFontAtlasData(Glyph, Glyphs.GetFontOutlineSettings());
                    if (Atlas.Valid && Atlas.USize > 0 && Atlas.VSize > 0)
                    {
                        const float Scale = Glyph.GetBitmapRenderScale();
                        const FVector2D TopLeft(Advance.X + Glyph.XOffset + Atlas.HorizontalOffset,
                            Advance.Y + Glyph.YOffset - Atlas.VerticalOffset + Baseline / Scale);
                        Ink += TopLeft;
                        Ink += TopLeft + FVector2D(Atlas.USize, Atlas.VSize) * Scale;
                    }
                }
                Advance += FVector2D(Glyph.XAdvance, Glyph.YAdvance);
            }

            if (Ink.bIsValid)
            {
                Label.InkCentre = Ink.GetCenter() / PointDensity;
                Label.Metrics.inkWidth = float(Ink.GetSize().X) / PointDensity;
            }
            else
            {
                Label.InkCentre = {Label.Metrics.preferredWidth * .5f, float(Glyphs.GetMaxTextHeight()) / (2.f * PointDensity)};
                Label.Metrics.inkWidth = Label.Metrics.preferredWidth;
            }
            return Label;
        };

        Phone = Shape(TEXTVIEW("PHONE"));
        Aside = Shape(TEXTVIEW("PUT AWAY"));
        CachedLanguage = FString(Language);
        CachedDensity = Density;
    }

    Layout::Layout FPainter::Measure(const FFrame& Frame) const
    {
        MeasureLabels(Frame.Language, Frame.PixelsPerPoint);
        return Layout::Arrange(Frame.View, Frame.Chrome, Phone.Metrics, Aside.Metrics);
    }

    int32 FPainter::Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FFrame& Frame, float WidgetOpacity) const
    {
        if (WidgetOpacity <= 0.f || (Frame.Chrome.edge.alpha <= 0.f && Frame.Chrome.aside.alpha <= 0.f) ||
            Frame.View.viewport.x <= 0.f || Frame.View.viewport.y <= 0.f || Geometry.GetLocalSize().GetMin() <= 0.) return Layer;

        const FVector2D Ratio = Geometry.GetLocalSize() / FVector2D(Frame.View.viewport.x, Frame.View.viewport.y);
        const float Density = float(Ratio.Y) * Geometry.GetAccumulatedLayoutTransform().GetScale();
        MeasureLabels(Frame.Language, Density);
        const auto At = Layout::Arrange(Frame.View, Frame.Chrome, Phone.Metrics, Aside.Metrics);
        const auto Local = [&](Layout::Point Point)
        {
            return FVector2D(Point.x * Ratio.X, (Frame.View.viewport.y - Point.y) * Ratio.Y);
        };

        const auto DrawCapsule = [&](const Layout::Capsule& Capsule, FLinearColor Color, FVector2D Offset)
        {
            if (Color.A <= 0.f || Capsule.size.x <= 0.f || Capsule.size.y <= 0.f) return;
            const FVector2D Size = FVector2D(Capsule.size.x, Capsule.size.y) * Ratio;
            const FVector2D TopLeft = Local(Capsule.centre) - Size * .5 + Offset * Ratio;
            const float Radius = FMath::Min(Capsule.radius, FMath::Min(Capsule.size.x, Capsule.size.y) * .5f);
            const FSlateRoundedBoxBrush Brush(FLinearColor::White, Radius * float(Ratio.GetMin()));
            FSlateDrawElement::MakeRotatedBox(Elements, uint32(Layer), Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
                &Brush, ESlateDrawEffect::None, FMath::DegreesToRadians(-Capsule.degrees),
                TOptional<FVector2f>(FVector2f(Size * .5)), FSlateDrawElement::RelativeToElement, Color);
        };

        const auto PaintCapsule = [&](const Layout::Capsule& Capsule, bool bKeyline)
        {
            if (Capsule.color.alpha <= 0.f) return;
            if (bKeyline)
            {
                ++Layer;
                const FLinearColor Keyline = Tint(Layout::Media, WidgetOpacity * Capsule.color.alpha * Layout::OutlineTapAlpha);
                for (const float X : KeylineOffsets)
                    for (const float Y : KeylineOffsets)
                        DrawCapsule(Capsule, Keyline, FVector2D(X, Y));
            }
            ++Layer;
            DrawCapsule(Capsule, Tint(Capsule.color, WidgetOpacity), FVector2D::ZeroVector);
        };

        const auto PaintWord = [&](const FLabel& Label, Layout::Point Anchor, float Alpha, bool bAlignRight)
        {
            if (Alpha <= 0.f || !Label.Glyphs || Label.Glyphs->GetGlyphsToRender().IsEmpty()) return;
            const float OffsetX = bAlignRight ? Label.Metrics.preferredWidth : float(Label.InkCentre.X);
            const FVector2D TopLeft = Local(Anchor) - FVector2D(OffsetX, Label.InkCentre.Y) * Ratio;
            const FVector2D Size = FVector2D(Label.Metrics.preferredWidth,
                float(Label.Glyphs->GetMaxTextHeight()) / Density) * Ratio;
            const auto Draw = [&](FVector2D Offset, FLinearColor Color)
            {
                FSlateDrawElement::MakeShapedText(Elements, uint32(Layer),
                    Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft + Offset * Ratio)), Label.Glyphs.ToSharedRef(),
                    ESlateDrawEffect::None, Color, FLinearColor::Transparent);
            };
            ++Layer;
            const FLinearColor Keyline = Tint(Layout::Media, WidgetOpacity * Alpha * Layout::OutlineTapAlpha);
            for (const float X : KeylineOffsets)
                for (const float Y : KeylineOffsets)
                    Draw(FVector2D(X, Y), Keyline);
            ++Layer;
            Draw(FVector2D::ZeroVector, Tint(Layout::Paper, WidgetOpacity * Alpha));
        };

        for (const auto& Bar : At.edgeBars) PaintCapsule(Bar, false);
        for (const auto& Arm : At.edgeChevron) PaintCapsule(Arm, false);
        PaintWord(Phone, At.edgeWordRight, At.edgeWordAlpha, true);
        for (const auto& Arm : At.asideChevrons) PaintCapsule(Arm, true);
        PaintWord(Aside, At.asideWordCentre, At.asideWordAlpha, false);
        return Layer;
    }
}
