#include "FrontRoomsTouchHud.h"

#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsCaptions.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsPhoneHintOverlaySubsystem.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchDisplay.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Textures/SlateShaderResource.h"
#include "Styling/CoreStyle.h"

namespace
{
    namespace hud = frontrooms::migration::touchHud;
    namespace controls = frontrooms::migration::touchGameplay;
    namespace x2 = frontrooms::migration::stick_hints;

    // The dark glass of a terminal's tube, as it shows beside the lit picture.
    constexpr hud::Color TubeGlass = hud::Hex(0x070F0A);

    FVector2D Vec(hud::Point Point) { return {Point.x, Point.y}; }

    FSlateFontInfo LandingTextChipFont(const FSlateFontInfo& Default)
    {
        static constexpr struct { const TCHAR* Language; const TCHAR* File; } LocalFaces[] = {
            {TEXT("ru"), TEXT("IBMPlexMono-Regular.ttf")},
            {TEXT("zh-Hans"), TEXT("NotoSansSC-Regular.ttf")},
            {TEXT("zh-Hant"), TEXT("NotoSansTC-Regular.otf")},
            {TEXT("ja"), TEXT("NotoSansJP-Regular.otf")},
            {TEXT("ko"), TEXT("NotoSansKR-Regular.otf")},
        };
        const FString Language = FrontRoomsPhoneText::Language();
        for (const auto& Entry : LocalFaces)
        {
            if (Language != Entry.Language) continue;
            const FString Path = FPaths::ConvertRelativePathToFull(
                FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Entry.File);
            static TMap<FString, TSharedPtr<FCompositeFont>> Faces;
            if (const auto* Loaded = Faces.Find(Path)) return FSlateFontInfo(*Loaded, Default.Size);
            if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Default.Size);
            const auto& Font = Faces.Add(Path, MakeShared<FCompositeFont>(
                NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
            return FSlateFontInfo(Font, Default.Size);
        }
        return Default;
    }

    FLinearColor Linear(hud::Color Color, float Alpha)
    {
        const auto ColorByte = [](float Value) { return static_cast<uint8>(FMath::RoundToInt(Value * 255.f)); };
        FLinearColor Result = FLinearColor::FromSRGBColor(FColor(ColorByte(Color.red), ColorByte(Color.green), ColorByte(Color.blue)));
        Result.A = FMath::Clamp(Color.alpha * Alpha, 0.f, 1.f);
        return Result;
    }

    FSlateFontInfo ControlFont(const TCHAR* File, float Points)
    {
        const FString Path = FPaths::ConvertRelativePathToFull(
            FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
        static TMap<FString, TSharedPtr<FCompositeFont>> Faces;
        if (const auto* Loaded = Faces.Find(Path)) return FSlateFontInfo(*Loaded, Points);
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Points);
        const auto& Font = Faces.Add(Path, MakeShared<FCompositeFont>(
            NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
        return FSlateFontInfo(Font, Points);
    }
}

FSlateFontInfo FrontRoomsTouchControlFont()
{
    return ControlFont(TEXT("Bayon-Regular.ttf"), 17.f);
}

FSlateFontInfo FrontRoomsLocalizedControlFont(FStringView Language, float Points)
{
    if (Language.IsEmpty() || Language == TEXTVIEW("en")) return ControlFont(TEXT("Bayon-Regular.ttf"), Points);
    static constexpr struct { FStringView Language; const TCHAR* File; } Cjk[] = {
        {TEXTVIEW("zh-Hans"), TEXT("NotoSansSC-Bold.ttf")},
        {TEXTVIEW("zh-Hant"), TEXT("NotoSansTC-Bold.otf")},
        {TEXTVIEW("ja"), TEXT("NotoSansJP-Bold.otf")},
        {TEXTVIEW("ko"), TEXT("NotoSansKR-Bold.otf")},
    };
    for (const auto& Entry : Cjk)
        if (Language == Entry.Language) return ControlFont(Entry.File, FMath::RoundHalfToEven(Points * .9f));
    return ControlFont(TEXT("Oswald-Bold.ttf"), FMath::RoundHalfToEven(Points * .85f));
}

FSlateFontInfo FrontRoomsLocalizedControlFontWithMiddleDot(FStringView Language, float Points)
{
    auto Font = FrontRoomsLocalizedControlFont(Language, Points);
    if ((!Language.IsEmpty() && Language != TEXTVIEW("en")) || !Font.CompositeFont) return Font;
    static const TSharedPtr<const FCompositeFont> BayonWithDot = [Base = Font.CompositeFont]() -> TSharedPtr<const FCompositeFont>
    {
        const FString Mono = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() /
            TEXT("FrontRooms/RuntimeData/Fonts/IBMPlexMono-Regular.ttf"));
        if (!FPaths::FileExists(Mono)) return {};
        auto Combined = MakeShared<FCompositeFont>(*Base);
        auto& Dot = Combined->SubTypefaces.AddDefaulted_GetRef();
        Dot.Typeface.AppendFont(NAME_None, Mono, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        Dot.CharacterRanges.Emplace(0x00b7); // Match the Unity Bayon importer's IBM Plex Mono fallback.
        return Combined;
    }();
    if (BayonWithDot) Font.CompositeFont = BayonWithDot;
    return Font;
}

void SFrontRoomsTouchHud::Construct(const FArguments& Args)
{
    PhoneCuePainter = Args._PhoneCuePainter;
    SetVisibility(EVisibility::HitTestInvisible);
    UseLabelFont = LabelFont = FrontRoomsTouchControlFont();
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
    PhoneCues = Frame.PhoneCues;
    if (bShowRunButton && (RunLabel.IsEmpty() || RunLabelLanguage != PhoneCues.Language))
    {
        RunLabelLanguage = PhoneCues.Language;
        RunLabelFont = FrontRoomsLocalizedControlFont(RunLabelLanguage);
        RunLabel = FText::FromString(FrontRoomsPhoneText::Translate(TEXTVIEW("RUN"), RunLabelLanguage));
    }
    PhoneGroove = Frame.PhoneGroove;
    LandingTextCentre = Frame.LandingTextCentre;
    LandingTextLabel = Frame.LandingTextLabel;
    bLandingTextOn = Frame.bLandingTextOn;
    ReadTerminal = Frame.ReadTerminal;
    bReduceMotion = Frame.Controls.reduced;
    PaintState = Motion.Step(Frame.Controls);
    PresentStickHint(Layout, Frame);

    const float Time = Frame.Controls.now;
    if (Frame.Controls.useVisible)
    {
        if (!UseLabel.EqualTo(Frame.UseVerb))
        {
            PreviousUseLabel = UseLabel;
            PreviousUseLabelFont = UseLabelFont;
            UseLabel = Frame.UseVerb;
            if (PreviousUseLabel.IsEmpty() || PaintState.useAlpha < .05f) UseTextSwap.Snap(1.f);
            else UseTextSwap.StartFrom(Time, 0.f, 1.f, bReduceMotion ? .108f : .12f, hud::Ease::CubicOut);
        }
        const FString Language = Frame.bInspect || Frame.bLocalizedVerb ? FrontRoomsPhoneText::Language() : FString();
        if (Language != UseLabelLanguage)
        {
            UseLabelLanguage = Language;
            UseLabelFont = Language.IsEmpty() ? LabelFont : FrontRoomsLocalizedControlFont(Language);
        }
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

void SFrontRoomsTouchHud::PresentStickHint(const controls::Layout& Layout, const FFrontRoomsTouchHudFrame& Frame)
{
    if (!Frame.StickHintOwner)
    {
        StickHint = {};
        return;
    }

    const auto& Language = Frame.PhoneCues.Language;
    if (StickHintWords[x2::Index(x2::Word::Run)].IsEmpty() || Language != StickHintLanguage ||
        bStickHintBodyDoors != Frame.bStickBodyDoors)
    {
        StickHintLanguage = Language;
        bStickHintBodyDoors = Frame.bStickBodyDoors;
        const auto Translate = [&Language](FStringView Word) { return FrontRoomsPhoneText::Translate(Word, Language); };
        StickHintWords[x2::Index(x2::Word::Slow)] = Translate(bStickHintBodyDoors
            ? TEXTVIEW("SLOW · QUIET STEPS") : TEXTVIEW("SLOW · UNHEARD"));
        StickHintWords[x2::Index(x2::Word::Run)] = StickHintWords[x2::Index(x2::Word::Preview)] = Translate(TEXTVIEW("RUN"));
        StickHintWords[x2::Index(x2::Word::Winded)] = Translate(TEXTVIEW("WINDED"));
        StickHintFont = FrontRoomsLocalizedControlFontWithMiddleDot(Language);
        StickHintFont.Size *= .75f; // Design text pixels per point, converted to Slate font points.
    }

    auto Input = Frame.StickHintInput;
    Input.thumb = PaintState.thumbOffset;
    if (StickHintState.NeedsPlacement(Input.touched) && FSlateApplication::IsInitialized())
    {
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        if (Renderer)
        {
            const auto Display = FrontRoomsTouchDisplay::Query(FramePoints * Frame.PointScale);
            const auto& Inset = Display.Insets;
            const float EdgeGuard = PLATFORM_ANDROID ? 24.f : 0.f;
            const auto Pause = Layout.PauseCentre();
            constexpr float PauseHalf = controls::Layout::PauseHitSize * .5f;
            TArray<x2::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 3>> KeepOut;
            KeepOut.Add({Pause.x - PauseHalf, Pause.y - PauseHalf, Pause.x + PauseHalf, Pause.y + PauseHalf});
            for (const auto& Cutout : Display.Cutouts)
                KeepOut.Add({Cutout.X - 12.f, Cutout.Y - 12.f, Cutout.Z + 12.f, Cutout.W + 12.f});
            if (Frame.bStickCaptions)
            {
                // Like the source's reserved caption card, reserve the existing native caption column even before a cue arrives.
                const auto Caption = FrontRoomsCaptions::LayoutHandheld(Display.Points, Display.BleedInsets, 1);
                const float HalfWidth = float(FrontRoomsCaptions::FHandheldLayout::WrapPoints * .5 + 7.);
                KeepOut.Add({float(Caption.TopCentre.X) - HalfWidth, Display.BleedInsets.Bottom,
                    float(Caption.TopCentre.X) + HalfWidth, float(Display.Points.Y - Caption.TopCentre.Y)});
            }
            const auto& Measure = Renderer->GetFontMeasureService();
            const float Density = FMath::Max(.01f, Frame.PointScale);
            x2::Widths Widths{};
            for (std::size_t I = 1; I < Widths.size(); ++I)
                Widths[I] = float(Measure->Measure(StickHintWords[I], StickHintFont, Density).X) / Density;
            const x2::Geometry Geometry{{FMath::Max(EdgeGuard, Inset.Left), Inset.Bottom,
                float(FramePoints.X) - FMath::Max(EdgeGuard, Inset.Right), Layout.TopBandBottom()},
                {KeepOut.GetData(), static_cast<std::size_t>(KeepOut.Num())}, Layout.RunCentre(),
                Layout.RunHitRadius(), Input.scale, Input.runWithStick};
            Input.places = x2::Decide(Geometry, PaintState.liveOrigin, Widths);
#if WITH_DEV_AUTOMATION_TESTS
            StickHintPlacementSample = Input.places;
            if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestX2StickHints")))
            {
                const auto& Safe = Geometry.safe;
                UE_LOG(LogTemp, Display, TEXT("X2 placed from (%.1f,%.1f), safe (%.1f,%.1f)-(%.1f,%.1f), w %.2f/%.2f, scale %.2f, density %.2f, exclusions %d."),
                    PaintState.liveOrigin.x, PaintState.liveOrigin.y, Safe.left, Safe.bottom, Safe.right, Safe.top,
                    Widths[x2::Index(x2::Word::Slow)], Widths[x2::Index(x2::Word::Preview)], Input.scale, Density, KeepOut.Num());
                for (const auto& Block : KeepOut)
                    UE_LOG(LogTemp, Display, TEXT("X2 excludes (%.1f,%.1f)-(%.1f,%.1f)."), Block.left, Block.bottom, Block.right, Block.top);
            }
#endif
        }
    }
#if WITH_DEV_AUTOMATION_TESTS
    StickHintInputSample = Input;
#endif
    StickHint = Frame.StickHintOwner->StepStickHints(StickHintState, Input);
}

UTexture2D* FrontRoomsTouchMaskTexture(const hud::Sprite& Raster)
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
    if (!Texture) return nullptr;
    Texture->NeverStream = true;
    Texture->SRGB = false;
    Texture->Filter = TF_Bilinear;
    Texture->AddressX = Texture->AddressY = TA_Clamp;
    Texture->UpdateResource();
    return Texture;
}

void SFrontRoomsTouchHud::SetArt(EArt Id, hud::Sprite Raster, FVector2D Size)
{
    FSprite& Sprite = Sprites[static_cast<std::size_t>(Id)];
    Sprite.Brush.SetResourceObject(nullptr);
    Sprite.Texture.Reset(FrontRoomsTouchMaskTexture(Raster));
    Sprite.Origin = Vec(Raster.origin);
    Sprite.Size = Size;
    if (!Sprite.Texture) return;
    Sprite.Brush.DrawAs = ESlateBrushDrawType::Image;
    Sprite.Brush.ImageSize = FVector2f(Size);
    Sprite.Brush.SetResourceObject(Sprite.Texture.Get());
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

float SFrontRoomsTouchHud::GetSurround() const
{
    const auto* Terminal = ReadTerminal.Get();
    return Terminal ? Terminal->GetSurround() : 0.f;
}

int32 SFrontRoomsTouchHud::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& InStyle, bool) const
{
    if (FramePoints.X <= 0. || FramePoints.Y <= 0. || !FSlateApplication::IsInitialized()) return LayerId;
    const float StyleAlpha = InStyle.GetColorAndOpacityTint().A;
    int32 Layer = LayerId;
    // Asked for while painting, since the terminal can have been left after this frame was presented. A pad in hand fades the controls, not this.
    if (const float Side = GetSurround(); Side > 0.f)
    {
        const FVector2D View = Geometry.GetLocalSize();
        const FVector2D Band(View.X * Side, View.Y);
        for (const double Left : {0., View.X - Band.X})
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Band, FSlateLayoutTransform(FVector2D(Left, 0.))),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Linear(TubeGlass, StyleAlpha));
        ++Layer;
    }
    if (HudAlpha <= 0.f) return Layer;
    const FVector2D Ratio = Geometry.GetLocalSize() / FramePoints;
    const float Group = HudAlpha * StyleAlpha;
    const auto ToLocal = [&](FVector2D Point)
    {
        return FVector2D(Point.X * Ratio.X, (FramePoints.Y - Point.Y) * Ratio.Y);
    };
    if (PhoneCuePainter && (PhoneCues.Chrome.edge.active || PhoneCues.Chrome.aside.active))
        Layer = PhoneCuePainter->Paint(Geometry, Elements, Layer, PhoneCues, StyleAlpha);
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
    const auto Text = [&](const FText& Value, FVector2D Centre, float Scale, hud::Color Color, float Opacity,
        const FSlateFontInfo* CustomFont = nullptr)
    {
        if (Value.IsEmpty() || Color.alpha * Opacity <= 0.f) return;
        auto Font = CustomFont ? *CustomFont : LabelFont;
        Font.Size *= Scale * static_cast<float>(Ratio.Y);
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        const FVector2D Extent = Renderer->GetFontMeasureService()->Measure(Value, Font);
        FSlateDrawElement::MakeText(Elements, ++Layer, Geometry.ToPaintGeometry(Extent,
            FSlateLayoutTransform(ToLocal(Centre) - Extent * .5)), Value, Font, ESlateDrawEffect::None, Linear(Color, Opacity));
    };
    if (LandingTextCentre)
    {
        const FVector2D Centre = LandingTextCentre.GetValue();
        const FVector2D Size(48., 26.);
        if (bLandingTextOn)
            FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(Size * Ratio,
                FSlateLayoutTransform(ToLocal(Centre + FVector2D(-Size.X, Size.Y) * .5))),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Linear(hud::Paper, Group));
        const auto Font = LandingTextChipFont(LabelFont);
        Text(LandingTextLabel, Centre, 1.f, bLandingTextOn ? hud::Ink : hud::Paper, Group, &Font);
    }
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
    const float SlotOpacity = StickHint.alpha * PaintState.liveAlpha * PlayAlpha;
    if (SlotOpacity > 0.f)
    {
        const FVector2D Centre = Vec(PaintState.liveOrigin) + Vec(StickHint.offset) * PaintState.liveScale;
        const FText Words = FText::FromString(StickHintWords[x2::Index(StickHint.word)]);
        const float Outline = ArtScale * PaintState.liveScale;
        const hud::Color Line = hud::Hex(0x141414).WithAlpha(.7763932f);
        for (const float X : {-Outline, Outline})
            for (const float Y : {-Outline, Outline})
                Text(Words, Centre + FVector2D(X, Y), PaintState.liveScale, Line, SlotOpacity, &StickHintFont);
        Text(Words, Centre, PaintState.liveScale, StickHint.word == x2::Word::Run ? hud::Accent : hud::Paper,
            SlotOpacity, &StickHintFont);
    }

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
    Text(PreviousUseLabel, Use + FVector2D(0., Lift * LabelProgress), UseScale, PaintState.useStyle.label,
        (1.f - LabelProgress) * UseAlpha, &PreviousUseLabelFont);
    Text(UseLabel, Use - FVector2D(0., Lift * (1.f - LabelProgress)), UseScale, PaintState.useStyle.label,
        LabelProgress * UseAlpha, &UseLabelFont);
    if (bShowRunButton)
    {
        const float Scale = PaintState.runScale;
        Image(EArt::RunButtonDisc, Run, Scale, PaintState.runStyle.disc, PlayAlpha);
        Image(EArt::RunButtonRim, Run, Scale, PaintState.runStyle.rim, PlayAlpha);
        Text(RunLabel, Run, Scale, PaintState.runStyle.label, PlayAlpha, &RunLabelFont);
    }
#if WITH_DEV_AUTOMATION_TESTS
    if (Layer > LayerId) ++PaintCount;
#endif
    return Layer;
}
