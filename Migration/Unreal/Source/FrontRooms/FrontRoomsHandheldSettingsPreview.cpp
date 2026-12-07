#include "FrontRoomsHandheldSettingsPreview.h"

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsHandheldPower.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchHud.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "Misc/App.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/SLeafWidget.h"
#include "../../../UnrealCore/FrontRoomsHandheldSettingsLayout.hpp"

namespace
{
    constexpr double SegmentWidth = 14.;
    constexpr double SegmentHeight = 4.;
    constexpr double SegmentPitch = 17.;
    constexpr int32 SegmentCount = 10;
    constexpr double MeterWidth = SegmentPitch * SegmentCount;
    constexpr double MeterTextWidth = 170.;
    constexpr double MeterGap = 12.;
    constexpr double TextHeight = 14.;
    constexpr double CaptionGap = 6.;
    constexpr double PictureInset = 8.;

    const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
    const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(14, 14, 13));

    FSlateFontInfo PreviewFont(double Scale, FStringView Language = TEXTVIEW("en"))
    {
        const TCHAR* Filename = TEXT("IBMPlexMono-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hans")) Filename = TEXT("NotoSansSC-Regular.ttf");
        else if (Language == TEXTVIEW("zh-Hant")) Filename = TEXT("NotoSansTC-Regular.otf");
        else if (Language == TEXTVIEW("ja")) Filename = TEXT("NotoSansJP-Regular.otf");
        else if (Language == TEXTVIEW("ko")) Filename = TEXT("NotoSansKR-Regular.otf");

        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Filename;
        const float Points = float(11. * .75 * Scale);
        static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        if (const auto* Cached = Fonts.Find(Path)) return FSlateFontInfo(*Cached, Points);
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), Points);
        auto Composite = MakeShared<FCompositeFont>(NAME_None, FPaths::ConvertRelativePathToFull(Path),
            EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        Fonts.Add(Path, Composite);
        return FSlateFontInfo(Composite, Points);
    }

    FrontRoomsDesktopGraphics::FFrameRate ReadHandheldRate()
    {
        const auto* Settings = UGameUserSettings::GetGameUserSettings();
        const int32 Target = FrontRoomsHandheldPower::EffectiveFrameRate(Settings);
#if PLATFORM_WINDOWS
        return {FrontRoomsDesktopGraphics::ReadFrameRate().Measured, Target};
#else
        // A .5 s unscaled moving average, matching the original readings during pause.
        static uint64 SampleFrame = MAX_uint64;
        static double Measured = 0.;
        const double Delta = FApp::GetDeltaTime();
        if (SampleFrame != GFrameCounter && Delta > 0.)
        {
            SampleFrame = GFrameCounter;
            Measured = Measured > 0. ? FMath::Lerp(Measured, 1. / Delta, 1. - FMath::Exp(-Delta / .5)) : 1. / Delta;
        }
        return {Measured, Target};
#endif
    }

    FString RateText(double Measured, bool bPadded)
    {
        const int32 Fps = FMath::RoundToInt(Measured);
        const double Milliseconds = 1000. / FMath::Max(Measured, 1.);
        return bPadded
            ? FString::Printf(TEXT("%3d FPS  ·  %5.1f MS"), Fps, Milliseconds)
            : FString::Printf(TEXT("%d FPS  ·  %.1f MS"), Fps, Milliseconds);
    }

    struct FPainter
    {
        const FGeometry& Geometry;
        FSlateWindowElementList& Out;
        int32 Layer;
        float Alpha;
        FVector2D Scale;

        void Box(int32 Offset, FVector2D At, FVector2D Size, FLinearColor Color,
            const FSlateBrush* Brush = nullptr, ESlateDrawEffect Effect = ESlateDrawEffect::None) const
        {
            Color.A *= Alpha;
            FSlateDrawElement::MakeBox(Out, Layer + Offset,
                Geometry.ToPaintGeometry(Size * Scale, FSlateLayoutTransform(At * Scale)),
                Brush ? Brush : FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), Effect, Color);
        }

        FVector2D Measure(const FString& Text, const FSlateFontInfo& Font) const
        {
            return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font) / Scale;
        }

        void Text(int32 Offset, const FString& Copy, const FSlateFontInfo& Font, FVector2D At, FLinearColor Tint,
            bool bKeyline = false) const
        {
            const FVector2D Size = Measure(Copy, Font);
            const auto Draw = [&](int32 AtLayer, FVector2D Position, FLinearColor Color)
            {
                Color.A *= Alpha;
                FSlateDrawElement::MakeText(Out, AtLayer,
                    Geometry.ToPaintGeometry(Size * Scale, FSlateLayoutTransform(Position * Scale)),
                    Copy, Font, ESlateDrawEffect::None, Color);
            };
            if (bKeyline)
            {
                for (const double X : {-1., 1.})
                    for (const double Y : {-1., 1.})
                        Draw(Layer + Offset - 1, At + FVector2D(X, Y), Ink);
            }
            Draw(Layer + Offset, At, Tint);
        }

        void Segments(int32 Offset, double Right, double Top, const FrontRoomsDesktopGraphics::FFrameRate& Rate,
            bool bKeyline = false) const
        {
            const int32 Lit = FMath::Clamp(FMath::RoundToInt(SegmentCount * Rate.Measured / FMath::Max(1, Rate.Target)),
                0, SegmentCount);
            for (int32 Index = 0; Index < SegmentCount; ++Index)
            {
                const FVector2D At(Right - (SegmentCount - Index - 1) * SegmentPitch - SegmentWidth, Top);
                if (bKeyline) Box(Offset - 1, At - FVector2D(1.), {SegmentWidth + 2., SegmentHeight + 2.}, Ink);
                Box(Offset, At, {SegmentWidth, SegmentHeight}, Paper.CopyWithNewOpacity(Index < Lit ? 1.f : .2f));
            }
        }
    };

    class FSettingsFrameTrace
    {
    public:
        static constexpr int32 Capacity = 48;

        void Sample(double Now, double Delta)
        {
            if (LastFrame == GFrameCounter) return;
            LastFrame = GFrameCounter;
            if (Now - LastSample > 1.)
            {
                LastSample = Now;
                Head = Count = Frames = 0;
                Seconds = 0.;
                return;
            }
            Seconds += FMath::Max(0., Delta);
            ++Frames;
            if (Now - LastSample < .1) return;
            Times[Head] = 1000. * Seconds / Frames;
            Head = (Head + 1) % Capacity;
            Count = FMath::Min(Count + 1, Capacity);
            LastSample = Now;
            Seconds = 0.;
            Frames = 0;
        }

        TOptional<double> At(int32 FromNewest) const
        {
            if (FromNewest >= Count) return {};
            return Times[(Head - 1 - FromNewest + Capacity) % Capacity];
        }

    private:
        double Times[Capacity]{};
        double LastSample = -100., Seconds = 0.;
        int32 Head = 0, Count = 0, Frames = 0;
        uint64 LastFrame = MAX_uint64;
    };

    class SHandheldFrameTrace final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SHandheldFrameTrace) {}
            SLATE_ATTRIBUTE(float, PointScale)
            SLATE_ARGUMENT(TSharedPtr<FSettingsFrameTrace>, History)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            PointScale = Args._PointScale;
            History = Args._History;
            SetTag(TEXT("FrontRooms.Pause.HandheldGraphics.FrameTrace"));
            SetVisibility(EVisibility::HitTestInvisible);
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

#if WITH_DEV_AUTOMATION_TESTS
        TOptional<double> SampleForTest(int32 FromNewest) const
        {
            return History && FromNewest >= 0 ? History->At(FromNewest) : TOptional<double>();
        }
#endif

        void Tick(const FGeometry& Geometry, double Now, float DeltaTime) override
        {
            SLeafWidget::Tick(Geometry, Now, DeltaTime);
            if (GetRenderOpacity() > .001f) Invalidate(EInvalidateWidgetReason::Paint);
        }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            if (!History) return Layer;
            const float Alpha = Style.GetColorAndOpacityTint().A;
            const double Points = FMath::Max(.01, double(PointScale.Get(1.f)));
            const double Width = Geometry.GetLocalSize().X / Points;
            const double ChartWidth = FMath::RoundToDouble(.44 * Width);
            const double Left = Width - ChartWidth;
            constexpr double Top = 8., Bottom = 32.;
            const double Target = 1000. / FMath::Max(1, ReadHandheldRate().Target);
            const double MaxTime = FMath::Max(40., Target * 2.);
            const auto Y = [MaxTime](double Time)
            {
                return FMath::Lerp(Bottom, Top, FMath::Clamp(Time / MaxTime, 0., 1.));
            };
            const double TargetY = FMath::RoundToDouble(Y(Target)) + .5;
            const FPainter Paint{Geometry, Out, Layer, Alpha, FVector2D(Points)};
            const auto Accent = FLinearColor::FromSRGBColor(FColor(244, 223, 59));
            Paint.Box(0, {Left, TargetY - .5}, {ChartWidth, 1.}, Accent.CopyWithNewOpacity(.9f));
            const auto Text = FString::Printf(TEXT("%.1f"), Target);
            const auto Font = PreviewFont(Points);
            const auto TextSize = Paint.Measure(Text, Font);
            Paint.Text(0, Text, Font, {Left - 8. - TextSize.X, TargetY - TextSize.Y * .5}, Paper.CopyWithNewOpacity(.6f));

            constexpr int32 Intervals = FSettingsFrameTrace::Capacity - 1;
            TArray<FVector2f> Line;
            Line.Reserve(FSettingsFrameTrace::Capacity);
            for (int32 I = 0; I <= Intervals; ++I)
                if (const auto Sample = History->At(Intervals - I))
                    Line.Add(FVector2f((Left + ChartWidth * double(I) / Intervals) * Points, Y(Sample.GetValue()) * Points));
            if (Line.Num() >= 2)
                FSlateDrawElement::MakeLines(Out, Layer + 1, Geometry.ToPaintGeometry(), Line, ESlateDrawEffect::None,
                    Paper.CopyWithNewOpacity(Alpha), true, float(1.5 * Points));
            return Layer + 1;
        }

    private:
        TAttribute<float> PointScale;
        TSharedPtr<FSettingsFrameTrace> History;
    };

    class SHandheldMeter final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SHandheldMeter) {}
            SLATE_ATTRIBUTE(float, PointScale)
            SLATE_ARGUMENT(TSharedPtr<FSettingsFrameTrace>, History)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            PointScale = Args._PointScale;
            History = Args._History;
            SetTag(TEXT("FrontRooms.Pause.HandheldGraphics.FrameMeter"));
            SetVisibility(EVisibility::HitTestInvisible);
        }

        FVector2D ComputeDesiredSize(float) const override
        {
            return FVector2D(MeterWidth + MeterGap + MeterTextWidth, TextHeight) * PointScale.Get(1.f);
        }

        void Tick(const FGeometry& Geometry, double Now, float DeltaTime) override
        {
            SLeafWidget::Tick(Geometry, Now, DeltaTime);
            if (History) History->Sample(FPlatformTime::Seconds(), DeltaTime);
            Invalidate(EInvalidateWidgetReason::Paint);
        }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            const double Scale = FMath::Max(.01, double(PointScale.Get(1.f)));
            const FVector2D Size = Geometry.GetLocalSize() / Scale;
            const double Mid = Size.Y * .5;
            const FPainter Paint{Geometry, Out, Layer, Style.GetColorAndOpacityTint().A, FVector2D(Scale)};
            const auto Rate = ReadHandheldRate();
            const auto Font = PreviewFont(Scale);
            const auto Readout = RateText(Rate.Measured, false);
            const FVector2D Copy = Paint.Measure(Readout, Font);
            const double Left = Size.X - MeterWidth - MeterGap - Copy.X;
            if (Left >= 0.) Paint.Text(0, Readout, Font, {Left, Mid - Copy.Y * .5}, Paper);
            if (Size.X >= MeterWidth) Paint.Segments(0, Size.X, Mid - SegmentHeight * .5, Rate);
            return Layer;
        }

    private:
        TAttribute<float> PointScale;
        TSharedPtr<FSettingsFrameTrace> History;
    };

    class SHandheldPeek final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SHandheldPeek) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&, APlayerController& InPlayer)
        {
            Player = &InPlayer;
            SetTag(TEXT("FrontRooms.Pause.HandheldGraphics.Peek"));
            SetVisibility(EVisibility::HitTestInvisible);
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            auto* PC = Player.Get();
            if (!PC) return Layer;
            int32 Width = 0, Height = 0;
            PC->GetViewportSize(Width, Height);
            const auto Display = FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
            if (Display.Points.GetMin() <= 0.) return Layer;
            const FVector2D Scale = Geometry.GetLocalSize() / Display.Points;
            if (Scale.GetMin() <= 0.) return Layer;

            namespace Model = frontrooms::migration::handheld_settings;
            TArray<Model::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cuts;
            for (const auto& Cut : Display.Cutouts)
                Cuts.Add({Cut.X, float(Display.Points.Y) - Cut.W, Cut.Z - Cut.X, Cut.W - Cut.Y});
            const Model::Display Shape{
                float(Display.Points.X), float(Display.Points.Y), Display.Insets.Top, Display.Insets.Bottom,
                {Display.CornerPoints.X, Display.CornerPoints.Y, Display.CornerPoints.Z, Display.CornerPoints.W},
                std::span(Cuts.GetData(), static_cast<size_t>(Cuts.Num()))
            };
            const Model::Rect Block = Model::ClearHeader(Shape, {16.f, 16.f, 320.f, 46.f});
            const FPainter Paint{Geometry, Out, Layer, Style.GetColorAndOpacityTint().A, Scale};
            const auto Language = FrontRoomsPhoneText::Language();
            const auto Localize = [&Language](FStringView Copy) { return FrontRoomsPhoneText::Translate(Copy, Language); };
            const auto Rate = ReadHandheldRate();
            const auto DisplayFont = FrontRoomsLocalizedControlFontWithMiddleDot(Language, float(17. * .75 * Scale.Y));
            const auto Mono = PreviewFont(Scale.Y, Language);
            Paint.Text(1, Localize(TEXTVIEW("PREVIEW  ·  TAP ANYWHERE TO RETURN")), DisplayFont,
                {Block.x, Block.y}, Paper, true);
            Paint.Text(1, Localize(TEXTVIEW("FRAME RATE NOW")) + TEXT("   ") + RateText(Rate.Measured, false), Mono,
                {Block.x, Block.y + 25.}, Paper.CopyWithNewOpacity(.8f), true);
            Paint.Segments(1, Block.x + MeterWidth - (SegmentPitch - SegmentWidth), Block.y + 42., Rate);

            const auto* Campaign = Cast<AFrontRoomsCampaignController>(PC);
            if (Campaign && !Campaign->UsesHandsetTouchLayout())
            {
                const auto* Local = PC->GetLocalPlayer();
                const auto* Devices = UInputDeviceSubsystem::Get();
                const bool bPad = Local && Devices &&
                    Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId()).PrimaryDeviceType ==
                    EHardwareDevicePrimaryType::Gamepad;
                const auto Device = FrontRoomsTitleDevice(PC,
                    bPad ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse);
                const auto BackKey = bPad ? FrontRoomsTitleControlsLegend::GetBackKey(Device, PC) : TEXT("ESC");
                const Model::Rect Foot = Model::ClearHeader(Shape,
                    {16.f, float(Display.Points.Y) - Display.Insets.Bottom - 32.f, 240.f, 20.f});
                Paint.Text(1, BackKey + TEXT("  ") + Localize(TEXTVIEW("BACK")), Mono, {Foot.x, Foot.y}, Paper, true);
            }
            return Layer + 1;
        }

    private:
        TWeakObjectPtr<APlayerController> Player;
    };

    class SHandheldPicture final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SHandheldPicture) {}
            SLATE_ATTRIBUTE(bool, Active)
            SLATE_ATTRIBUTE(FVector2D, PointScale)
            SLATE_ATTRIBUTE(float, HeightInPoints)
            SLATE_ATTRIBUTE(bool, ShowFrameRate)
            SLATE_EVENT(FSimpleDelegate, OnPreview)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args, UGameViewportClient& Client, UWorld& World)
        {
            ViewportClient = &Client;
            ViewportWorld = &World;
            Active = Args._Active;
            PointScale = Args._PointScale;
            HeightInPoints = Args._HeightInPoints;
            ShowFrameRate = Args._ShowFrameRate;
            OnPreview = Args._OnPreview;
            SetTag(TEXT("FrontRooms.Pause.Frame.HandheldPicture"));
            SetCanTick(true);
            SetVisibility(OnPreview.IsBound() ? EVisibility::Visible : EVisibility::HitTestInvisible);
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        void Tick(const FGeometry& Geometry, double Now, float Delta) override
        {
            SLeafWidget::Tick(Geometry, Now, Delta);
            auto* Client = ViewportClient.Get();
            auto* World = ViewportWorld.Get();
            const auto* Viewport = Client ? Client->Viewport : nullptr;
            if (!Active.Get(false) || !Viewport || !World || Client->GetWorld() != World)
            {
                Capture.Reset();
                SourceFrame = FIntPoint::ZeroValue;
                return;
            }

            const FVector2D Size = PictureSize(Geometry) * PointScale.Get(FVector2D::UnitVector);
            if (Size.GetMin() <= 0.) return;
            const FIntPoint Frame = Viewport->GetSizeXY();
            const float SlateScale = Geometry.GetAccumulatedLayoutTransform().GetScale();
            const int32 PixelWidth = FMath::Clamp(FMath::RoundToInt(Size.X * SlateScale), 16, 1280);
            const FIntPoint Target(PixelWidth, FMath::Max(1, FMath::RoundToInt(PixelWidth * Size.Y / Size.X)));
            if (Frame.GetMin() <= 0 || (Frame == SourceFrame && Target == SourcePicture)) return;

            SourceFrame = Frame;
            SourcePicture = Target;
            Capture = FFrontRoomsCaughtFrost::ArmSettingsPreview(*Client, *World, Target);
        }

        FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (!HitsPicture(Geometry, Event) || !OnPreview.IsBound()) return FReply::Unhandled();
            if (!Touch)
            {
                Touch = Event.GetPointerIndex();
                return FReply::Handled().CaptureMouse(AsShared());
            }
            return FReply::Unhandled();
        }

        FReply OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (!Touch || Touch.GetValue() != Event.GetPointerIndex()) return FReply::Unhandled();
            Touch.Reset();
            if (HitsPicture(Geometry, Event)) OnPreview.ExecuteIfBound();
            return FReply::Handled().ReleaseMouseCapture();
        }

        void OnMouseCaptureLost(const FCaptureLostEvent&) override { Touch.Reset(); }

        FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !HitsPicture(Geometry, Event) ||
                !OnPreview.IsBound()) return FReply::Unhandled();
            OnPreview.Execute();
            return FReply::Handled();
        }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            if (!Active.Get(false)) return Layer;
            const FVector2D Picture = PictureSize(Geometry);
            if (Picture.GetMin() <= 0.) return Layer;
            const FVector2D Scale = PointScale.Get(FVector2D::UnitVector);
            const FPainter Paint{Geometry, Out, Layer, Style.GetColorAndOpacityTint().A, Scale};
            const auto Frame = Capture ? Capture->BrushIfReady() : nullptr;
            const auto Line = Paper.CopyWithNewOpacity(.35f);
            if (Frame)
            {
                Paint.Box(0, {}, Picture, FLinearColor::White, Frame.Get(), ESlateDrawEffect::IgnoreTextureAlpha);
                Paint.Box(1, {-1., -1.}, {Picture.X + 2., 1.}, Line);
                Paint.Box(1, {-1., Picture.Y}, {Picture.X + 2., 1.}, Line);
                Paint.Box(1, {-1., 0.}, {1., Picture.Y}, Line);
                Paint.Box(1, {Picture.X, 0.}, {1., Picture.Y}, Line);
            }
            else Paint.Box(0, {-1., -1.}, Picture + FVector2D(2.), Line);

            const FString Language = FrontRoomsPhoneText::Language();
            const auto CaptionFont = PreviewFont(Scale.Y, Language);
            const FString Caption = FrontRoomsPhoneText::Translate(TEXTVIEW("TAP THE PICTURE TO SEE IT FULL SCREEN"), Language);
            Paint.Text(2, Caption, CaptionFont, {0., Picture.Y + CaptionGap}, Paper.CopyWithNewOpacity(.75f));
            if (!ShowFrameRate.Get(true)) return Layer + 2;

            const auto Rate = ReadHandheldRate();
            const auto Font = PreviewFont(Scale.Y);
            const FString Readout = RateText(Rate.Measured, true);
            const FString Label = FrontRoomsPhoneText::Translate(TEXTVIEW("FRAME RATE NOW"), Language);
            const FVector2D Copy = Paint.Measure(Readout, Font);
            const double LabelWidth = Paint.Measure(Label, CaptionFont).X;
            const double Right = Picture.X - PictureInset;
            const double DashTop = Picture.Y - PictureInset - SegmentHeight;
            const double TextTop = Picture.Y - PictureInset - 15. - Copy.Y * .5;
            const double ReadoutLeft = Right - Copy.X;
            const double LabelLeft = ReadoutLeft - MeterGap - LabelWidth;
            if (ReadoutLeft >= PictureInset && TextTop >= 0.)
                Paint.Text(3, Readout, Font, {ReadoutLeft, TextTop}, Paper, true);
            if (LabelLeft >= PictureInset && TextTop >= 0.)
                Paint.Text(3, Label, CaptionFont, {LabelLeft, TextTop}, Paper.CopyWithNewOpacity(.75f), true);
            if (Right >= PictureInset + MeterWidth && DashTop >= 0.)
                Paint.Segments(3, Right, DashTop, Rate, true);
            return Layer + 3;
        }

    private:
        FVector2D PictureSize(const FGeometry& Geometry) const
        {
            const FVector2D Scale = PointScale.Get(FVector2D::UnitVector);
            const FVector2D Available = Geometry.GetLocalSize() / Scale;
            return {Available.X, FMath::Min(double(HeightInPoints.Get(0.f)), Available.Y - CaptionGap - TextHeight)};
        }

        bool HitsPicture(const FGeometry& Geometry, const FPointerEvent& Event) const
        {
            if (!Active.Get(false)) return false;
            const FVector2D At = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) /
                PointScale.Get(FVector2D::UnitVector);
            const FVector2D Size = PictureSize(Geometry);
            return At.X >= 0. && At.X <= Size.X && At.Y >= 0. && At.Y <= Size.Y;
        }

        TWeakObjectPtr<UGameViewportClient> ViewportClient;
        TWeakObjectPtr<UWorld> ViewportWorld;
        TAttribute<bool> Active;
        TAttribute<FVector2D> PointScale;
        TAttribute<float> HeightInPoints;
        TAttribute<bool> ShowFrameRate;
        FSimpleDelegate OnPreview;
        TOptional<uint32> Touch;
        TSharedPtr<FFrontRoomsCaughtFrost> Capture;
        FIntPoint SourceFrame = FIntPoint::ZeroValue;
        FIntPoint SourcePicture = FIntPoint::ZeroValue;
    };
}

TSharedRef<SWidget> FrontRoomsHandheldSettingsPreview::Create(UGameViewportClient& Client, UWorld& World,
    TAttribute<bool> Active, TAttribute<FVector2D> PointScale, TAttribute<float> HeightInPoints, FSimpleDelegate OnPreview, TAttribute<bool> ShowFrameRate)
{
    return SNew(SHandheldPicture, Client, World).Active(MoveTemp(Active)).PointScale(MoveTemp(PointScale))
        .HeightInPoints(MoveTemp(HeightInPoints)).OnPreview(MoveTemp(OnPreview)).ShowFrameRate(MoveTemp(ShowFrameRate));
}

TSharedRef<SWidget> FrontRoomsHandheldSettingsPreview::CreateMeter(TAttribute<float> PointScale,
    TSharedPtr<SWidget>* OutFrameTrace)
{
    const auto History = OutFrameTrace ? MakeShared<FSettingsFrameTrace>() : TSharedPtr<FSettingsFrameTrace>();
    if (OutFrameTrace) *OutFrameTrace = SNew(SHandheldFrameTrace).PointScale(PointScale).History(History);
    return SNew(SHandheldMeter).PointScale(MoveTemp(PointScale)).History(History);
}

TSharedRef<SWidget> FrontRoomsHandheldSettingsPreview::CreatePeek(APlayerController& Player)
{
    return SNew(SHandheldPeek, Player);
}

#if WITH_DEV_AUTOMATION_TESTS
TOptional<double> FrontRoomsHandheldSettingsPreview::FrameTraceSampleForTest(const SWidget& Widget, int32 FromNewest)
{
    if (Widget.GetTag() != TEXT("FrontRooms.Pause.HandheldGraphics.FrameTrace")) return {};
    return static_cast<const SHandheldFrameTrace&>(Widget).SampleForTest(FromNewest);
}
#endif
