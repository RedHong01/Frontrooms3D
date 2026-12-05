#include "FrontRoomsTouchHud.h"

#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Textures/SlateShaderResource.h"
#include "Styling/CoreStyle.h"

namespace
{
    namespace hud = frontrooms::migration::touchHud;
    namespace controls = frontrooms::migration::touchGameplay;

    FVector2D Vec(hud::Point Point) { return {Point.x, Point.y}; }

    FLinearColor Linear(hud::Color Color, float Alpha)
    {
        const auto ColorByte = [](float Value) { return static_cast<uint8>(FMath::RoundToInt(Value * 255.f)); };
        FLinearColor Result = FLinearColor::FromSRGBColor(FColor(ColorByte(Color.red), ColorByte(Color.green), ColorByte(Color.blue)));
        Result.A = FMath::Clamp(Color.alpha * Alpha, 0.f, 1.f);
        return Result;
    }

    FSlateFontInfo LoadBayon()
    {
        const FString Path = FPaths::ConvertRelativePathToFull(
            FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts/Bayon-Regular.ttf"));
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 17.f);
        return FSlateFontInfo(MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad), 17.f);
    }
}

void SFrontRoomsTouchHud::Construct(const FArguments&)
{
    SetVisibility(EVisibility::HitTestInvisible);
    LabelFont = LoadBayon();
}

void SFrontRoomsTouchHud::Present(const controls::Layout& Layout, const FFrontRoomsTouchHudFrame& Frame)
{
    const FVector2D Points = Vec(Layout.Frame());
    const bool bSizeChanged = Points != FramePoints;
    FramePoints = Points;
    Rest = Vec(Layout.StickRest());
    Run = Vec(Layout.RunCentre());
    Use = Vec(Frame.bInspect ? Layout.InspectBackCentre() : Layout.UseCentre());
    HudAlpha = FMath::Clamp(Frame.HudAlpha, 0.f, 1.f);
    OutsideInspect = FMath::Clamp(Frame.OutsideInspect, 0.f, 1.f);
    bShowRunButton = !Frame.Controls.runWithStick;
    bReduceMotion = Frame.Controls.reduced;
    PaintState = Motion.Step(Frame.Controls);

    const float Time = Frame.Controls.now;
    if (Frame.Controls.useVisible && !UseLabel.EqualTo(Frame.UseVerb))
    {
        PreviousUseLabel = UseLabel;
        UseLabel = Frame.UseVerb;
        if (PreviousUseLabel.IsEmpty() || PaintState.useAlpha < .05f) UseTextSwap.Snap(1.f);
        else UseTextSwap.StartFrom(Time, 0.f, 1.f, bReduceMotion ? .108f : .12f, hud::Ease::CubicOut);
    }
    LabelProgress = UseTextSwap.At(Time);
    const float Scale = Layout.StickRadius() / 60.f;
    const float Density = FMath::Clamp(Frame.PointScale, 1.f, 4.f);
    if (FApp::CanEverRender() && (ArtScale != Scale || ArtDensity != Density))
    {
        BuildArt(Scale, Density);
        ArtScale = Scale;
        ArtDensity = Density;
    }
    Invalidate(bSizeChanged ? EInvalidateWidgetReason::Layout : EInvalidateWidgetReason::Paint);
}

void SFrontRoomsTouchHud::SetArt(EArt Id, hud::Sprite Raster, FVector2D Size)
{
    TArray<FColor> Pixels;
    Pixels.SetNumUninitialized(Raster.width * Raster.height);
    for (int32 Y = 0; Y < Raster.height; ++Y)
    {
        const int32 InputRow = (Raster.height - 1 - Y) * Raster.width;
        const int32 OutputRow = Y * Raster.width;
        for (int32 X = 0; X < Raster.width; ++X)
            Pixels[OutputRow + X] = FColor(255, 255, 255, Raster.alpha[InputRow + X]);
    }
    const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor));
    auto* Texture = UTexture2D::CreateTransient(Raster.width, Raster.height, PF_B8G8R8A8, NAME_None, Bytes);
    FSprite& Sprite = Sprites[static_cast<std::size_t>(Id)];
    Sprite.Brush.SetResourceObject(nullptr);
    Sprite.Texture.Reset(Texture);
    Sprite.Origin = Vec(Raster.origin);
    Sprite.Size = Size;
    if (!Texture) return;
    Texture->NeverStream = true;
    Texture->SRGB = false;
    Texture->Filter = TF_Bilinear;
    Texture->AddressX = Texture->AddressY = TA_Clamp;
    Texture->UpdateResource();
    Sprite.Brush.DrawAs = ESlateBrushDrawType::Image;
    Sprite.Brush.ImageSize = FVector2f(Size);
    Sprite.Brush.SetResourceObject(Texture);
}

void SFrontRoomsTouchHud::BuildArt(float Scale, float Density)
{
    const auto Ring = [&](EArt Id, float Diameter, float Stroke)
    {
        SetArt(Id, hud::Ring(Diameter, Stroke, Density), FVector2D(Diameter, Diameter));
    };
    const auto Arc = [&](EArt Id, float Diameter, float Stroke, float Angle, float Dash, float Gap)
    {
        auto Raster = hud::Arc(Diameter, Stroke, Angle, Dash, Gap, Density);
        const FVector2D Size(Raster.width / Density, Raster.height / Density);
        SetArt(Id, MoveTemp(Raster), Size);
    };

    Ring(EArt::BaseDisc, 120.f * Scale, 0.f);
    Ring(EArt::BaseRim, 120.f * Scale, 2.f);
    Arc(EArt::SlowDashed, 72.f * Scale, 1.5f, 180.f, 4.f, 4.f);
    Ring(EArt::SlowLit, 72.f * Scale, 1.5f);
    Arc(EArt::RunDashed, 168.f * Scale, 2.f, 70.f, 6.f, 6.f);
    Arc(EArt::RunLit, 168.f * Scale, 3.5f, 70.f, 0.f, 0.f);
    Ring(EArt::Thumb, 52.f * Scale, 0.f);
    Ring(EArt::UseDisc, 72.f * Scale, 0.f);
    Ring(EArt::UseRim, 72.f * Scale, 2.f);
    Ring(EArt::HoldTrack, 2.f * (46.f * Scale + 1.75f), 3.f);
    Ring(EArt::HoldArc, 2.f * (46.f * Scale + 1.75f), 3.5f);
    Ring(EArt::RunButtonDisc, 56.f * Scale, 0.f);
    Ring(EArt::RunButtonRim, 56.f * Scale, 2.f);
}

FVector2D SFrontRoomsTouchHud::ComputeDesiredSize(float) const
{
    return FramePoints;
}

int32 SFrontRoomsTouchHud::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& InStyle, bool) const
{
    if (HudAlpha <= 0.f || FramePoints.X <= 0. || FramePoints.Y <= 0. || !FSlateApplication::IsInitialized()) return LayerId;
    const FVector2D Ratio = Geometry.GetLocalSize() / FramePoints;
    const float StyleAlpha = InStyle.GetColorAndOpacityTint().A;
    const float Group = HudAlpha * StyleAlpha;
    int32 Layer = LayerId;
    const auto ToLocal = [&](FVector2D Point)
    {
        return FVector2D(Point.X * Ratio.X, (FramePoints.Y - Point.Y) * Ratio.Y);
    };
    const auto SpriteBounds = [&](const FSprite& Sprite, FVector2D Centre, float Scale, FVector2D& TopLeft, FVector2D& Size)
    {
        Size = Sprite.Size * Scale * Ratio;
        TopLeft = ToLocal(Centre + (Sprite.Origin + FVector2D(0., Sprite.Size.Y)) * Scale);
    };
    const auto Image = [&](EArt Id, FVector2D Centre, float Scale, hud::Color Color, float Opacity)
    {
        const auto& Sprite = Sprites[static_cast<std::size_t>(Id)];
        if (!Sprite.Texture.IsValid() || Color.alpha * Opacity <= 0.f) return;
        FVector2D TopLeft, Size;
        SpriteBounds(Sprite, Centre, Scale, TopLeft, Size);
        FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
            &Sprite.Brush, ESlateDrawEffect::None, Linear(Color, Opacity));
    };
    const auto Text = [&](const FText& Value, FVector2D Centre, float Scale, hud::Color Color, float Opacity)
    {
        if (Value.IsEmpty() || Color.alpha * Opacity <= 0.f) return;
        auto Font = LabelFont;
        Font.Size *= Scale * static_cast<float>(Ratio.Y);
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        const FVector2D Extent = Renderer->GetFontMeasureService()->Measure(Value, Font);
        FSlateDrawElement::MakeText(Elements, ++Layer, Geometry.ToPaintGeometry(Extent,
            FSlateLayoutTransform(ToLocal(Centre) - Extent * .5)), Value, Font, ESlateDrawEffect::None, Linear(Color, Opacity));
    };
    const auto Stick = [&](FVector2D Centre, FVector2D Offset, float Scale, float LineScale, float ThumbScale,
        const hud::StickStyle& Art, float Alpha)
    {
        Image(EArt::BaseDisc, Centre, Scale, Art.base, Alpha);
        Image(EArt::BaseRim, Centre, Scale, Art.rim, Alpha);
        Image(EArt::SlowDashed, Centre, Scale, Art.slowDashed, Alpha);
        Image(EArt::SlowLit, Centre, Scale, Art.slowLit, Alpha);
        Image(EArt::RunDashed, Centre, Scale * LineScale, Art.runDashed, Alpha);
        Image(EArt::RunLit, Centre, Scale * LineScale, Art.runLit, Alpha);
        Image(EArt::Thumb, Centre + Offset * Scale, Scale * ThumbScale, Art.thumb, Alpha);
    };

    const float PlayAlpha = OutsideInspect * Group;
    Stick(Rest, {}, 1.f, 1.f, 1.f, PaintState.ghostStyle, PaintState.ghostAlpha * PlayAlpha);
    Stick(Vec(PaintState.liveOrigin), Vec(PaintState.thumbOffset), PaintState.liveScale,
        PaintState.runLineScale, PaintState.thumbScale, PaintState.liveStyle, PaintState.liveAlpha * PlayAlpha);

    const float UseAlpha = PaintState.useAlpha * Group;
    const float UseScale = PaintState.useScale;
    Image(EArt::HoldTrack, Use, UseScale, PaintState.holdTrack, UseAlpha);
    if (PaintState.holdProgress >= 1.f)
        Image(EArt::HoldArc, Use, UseScale, PaintState.holdArc, UseAlpha);
    else if (PaintState.holdProgress > 0.f && PaintState.holdArc.alpha * UseAlpha > 0.f)
    {
        const auto& Sprite = Sprites[static_cast<std::size_t>(EArt::HoldArc)];
        if (Sprite.Texture.IsValid())
        {
            FVector2D TopLeft, Size;
            SpriteBounds(Sprite, Use, UseScale, TopLeft, Size);
            const auto Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(Sprite.Brush);
            if (const auto* Proxy = Handle.GetResourceProxy())
            {
                // A clockwise sector of the same ring mask, starting straight up.
                const FColor Tint = Linear(PaintState.holdArc, UseAlpha).ToFColorSRGB();
                TArray<FSlateVertex> Vertices;
                TArray<SlateIndex> Indices;
                const auto Vertex = [&](FVector2f UV)
                {
                    const auto Position = TopLeft + FVector2D(UV) * Size;
                    Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(),
                        FVector2f(Position), Proxy->StartUV + UV * Proxy->SizeUV, Tint));
                };
                Vertex({.5f, .5f});
                constexpr int32 Sections = 16;
                const int32 Last = FMath::CeilToInt(Sections * PaintState.holdProgress);
                for (int32 Index = 0; Index <= Last; ++Index)
                {
                    const float Portion = FMath::Min(PaintState.holdProgress, float(Index) / Sections);
                    const float Angle = 2.f * hud::Pi * Portion;
                    const FVector2f Direction(FMath::Sin(Angle), -FMath::Cos(Angle));
                    const float Edge = FMath::Max(FMath::Abs(Direction.X), FMath::Abs(Direction.Y));
                    Vertex(FVector2f(.5f, .5f) + Direction * (.5f / Edge));
                    if (Index > 0)
                    {
                        Indices.Add(0);
                        Indices.Add(static_cast<SlateIndex>(Index));
                        Indices.Add(static_cast<SlateIndex>(Index + 1));
                    }
                }
                FSlateDrawElement::MakeCustomVerts(Elements, ++Layer, Handle, Vertices, Indices, nullptr, 0, 0);
            }
        }
    }
    Image(EArt::UseDisc, Use, UseScale, PaintState.useStyle.disc, UseAlpha);
    Image(EArt::UseDisc, Use, UseScale, PaintState.usePressed, UseAlpha);
    Image(EArt::UseRim, Use, UseScale, PaintState.useStyle.rim, UseAlpha);
    const float Lift = bReduceMotion ? 0.f : 4.f * UseScale;
    Text(PreviousUseLabel, Use + FVector2D(0., Lift * LabelProgress), UseScale, PaintState.useStyle.label, (1.f - LabelProgress) * UseAlpha);
    Text(UseLabel, Use - FVector2D(0., Lift * (1.f - LabelProgress)), UseScale, PaintState.useStyle.label, LabelProgress * UseAlpha);
    if (bShowRunButton)
    {
        const float Scale = PaintState.runScale;
        Image(EArt::RunButtonDisc, Run, Scale, PaintState.runStyle.disc, PlayAlpha);
        Image(EArt::RunButtonRim, Run, Scale, PaintState.runStyle.rim, PlayAlpha);
        Text(NSLOCTEXT("FrontRoomsTouchHud", "Run", "RUN"), Run, Scale, PaintState.runStyle.label, PlayAlpha);
    }
#if WITH_DEV_AUTOMATION_TESTS
    if (Layer > LayerId) ++PaintCount;
#endif
    return Layer;
}
