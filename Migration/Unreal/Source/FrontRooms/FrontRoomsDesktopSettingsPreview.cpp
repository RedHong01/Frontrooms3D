#include "FrontRoomsDesktopSettingsPreview.h"

#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsDesktopSettingsPrompt.h"
#include "FrontRoomsPhoneText.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

namespace
{
    constexpr float PictureWidth = 576.f;
    constexpr float PictureHeight = 324.f;
    constexpr float CaptionGap = 12.f;
    constexpr float CaptionHeight = 20.f;

    FSlateFontInfo PreviewFont(FStringView Language)
    {
        const TCHAR* Filename = TEXT("IBMPlexMono-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hans")) Filename = TEXT("NotoSansSC-Regular.ttf");
        else if (Language == TEXTVIEW("zh-Hant")) Filename = TEXT("NotoSansTC-Regular.otf");
        else if (Language == TEXTVIEW("ja")) Filename = TEXT("NotoSansJP-Regular.otf");
        else if (Language == TEXTVIEW("ko")) Filename = TEXT("NotoSansKR-Regular.otf");

        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Filename;
        // Unity's text size is in canvas pixels. Slate font sizes use typographic points.
        constexpr float Points = 13.f * 72.f / 96.f;
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Points);
        static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        if (const auto* Cached = Fonts.Find(Path)) return FSlateFontInfo(*Cached, Points);
        auto Composite = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        Fonts.Add(Path, Composite);
        return FSlateFontInfo(Composite, Points);
    }

    double VisiblePictureHeight(FVector2D Available)
    {
        return FMath::Min3(double(PictureHeight), Available.Y - CaptionGap - CaptionHeight,
            Available.X * PictureHeight / PictureWidth);
    }

    class SSettingsPreview final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSettingsPreview) {}
            SLATE_ATTRIBUTE(bool, GraphicsActive)
            SLATE_ATTRIBUTE(bool, ShowFrameRate)
            SLATE_EVENT(FSimpleDelegate, OnPreview)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args, UGameViewportClient& Client, UWorld& World, APlayerController& InPlayer)
        {
            ViewportClient = &Client;
            ViewportWorld = &World;
            Player = &InPlayer;
            ChildSlot.HAlign(HAlign_Fill).VAlign(VAlign_Top)[FrontRoomsDesktopSettingsPrompt::CreatePictureCaption(InPlayer)];
            GraphicsActive = Args._GraphicsActive;
            ShowFrameRate = Args._ShowFrameRate;
            OnPreview = Args._OnPreview;
            SetTag(TEXT("FrontRooms.Pause.Frame.Picture"));
            SetCanTick(true);
            SetVisibility(EVisibility::Visible);
        }

        FVector2D ComputeDesiredSize(float) const override
        {
            return {PictureWidth, PictureHeight + CaptionGap + CaptionHeight};
        }

#if WITH_DEV_AUTOMATION_TESTS
        UObject* LiveCameraResourceForTest() const
        {
            const auto Frame = Capture ? Capture->BrushIfReady() : nullptr;
            return Frame ? Frame->GetResourceObject() : nullptr;
        }
#endif

        FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            if (!GraphicsActive.Get(false) || !OnPreview.IsBound() ||
                Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
            const FVector2D At = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
            if (At.X < 0. || At.Y < 0. || At.Y > PictureHeight) return FReply::Unhandled();
            OnPreview.Execute();
            return FReply::Handled();
        }

        void Tick(const FGeometry& Geometry, double Now, float Delta) override
        {
            SCompoundWidget::Tick(Geometry, Now, Delta);
            ChildSlot.SetPadding(FMargin(0.f, FMath::Max(0., VisiblePictureHeight(Geometry.GetLocalSize())) + CaptionGap - 2., 0.f, 0.f));
            auto* Client = ViewportClient.Get();
            auto* World = ViewportWorld.Get();
            const auto* Viewport = Client ? Client->Viewport : nullptr;
            if (!GraphicsActive.Get(false) || !Viewport || !World || Client->GetWorld() != World)
            {
                if (Capture) Capture.Reset();
                SourceFrame = FIntPoint::ZeroValue;
                return;
            }

            const FIntPoint Frame = Viewport->GetSizeXY();
            const float Scale = Geometry.GetAccumulatedLayoutTransform().GetScale();
            const int32 Width = FMath::Clamp(FMath::RoundToInt(PictureWidth * Scale), 64, 1280);
            const FIntPoint Target(Width, FMath::Clamp(FMath::RoundToInt(Width * PictureHeight / PictureWidth), 36, 720));
            if (Frame.GetMin() <= 0 || (Frame == SourceFrame && Target == SourcePicture)) return;

            SourceFrame = Frame;
            SourcePicture = Target;
            Capture = FFrontRoomsCaughtFrost::ArmSettingsPreview(*Client, *World, Target);
        }

        int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
        {
            if (!GraphicsActive.Get(false)) return Layer;

            const double Height = VisiblePictureHeight(Geometry.GetLocalSize());
            if (Height <= 0.) return Layer;
            const FVector2D Picture(FMath::RoundToDouble(Height * PictureWidth / PictureHeight), Height);
            const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            const auto Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
            const float PanelAlpha = Style.GetColorAndOpacityTint().A;
            const auto Box = [&](int32 AtLayer, FVector2D At, FVector2D Size, const FSlateBrush* Brush, FLinearColor Color,
                ESlateDrawEffect Draw = ESlateDrawEffect::None)
            {
                Color.A *= PanelAlpha;
                FSlateDrawElement::MakeBox(Out, AtLayer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)),
                    Brush, Draw, Color);
            };

            const auto Frame = Capture ? Capture->BrushIfReady() : nullptr;
            if (Frame)
            {
                Box(Layer, FVector2D::ZeroVector, Picture, Frame.Get(), FLinearColor::White, ESlateDrawEffect::IgnoreTextureAlpha);
                const auto Line = Paper.CopyWithNewOpacity(.35f);
                Box(Layer + 1, {-1., -1.}, {Picture.X + 2., 1.}, White, Line);
                Box(Layer + 1, {-1., Height}, {Picture.X + 2., 1.}, White, Line);
                Box(Layer + 1, {-1., 0.}, {1., Height}, White, Line);
                Box(Layer + 1, {Picture.X, 0.}, {1., Height}, White, Line);
            }
            else
            {
                Box(Layer, {-1., -1.}, Picture + FVector2D(2., 2.), White, Paper.CopyWithNewOpacity(.35f));
            }

            const FString Language = FrontRoomsPhoneText::Language();
            const FSlateFontInfo Font = PreviewFont(Language);
            const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const auto Text = [&](int32 AtLayer, FVector2D At, const FString& Copy, FLinearColor Color)
            {
                Color.A *= PanelAlpha;
                FSlateDrawElement::MakeText(Out, AtLayer,
                    Geometry.ToPaintGeometry(Measure->Measure(Copy, Font), FSlateLayoutTransform(At)),
                    Copy, Font, ESlateDrawEffect::None, Color);
            };
            if (FrontRoomsDesktopSettingsPrompt::UsesGamepad(Player.Get()))
                SCompoundWidget::OnPaint(Args, Geometry, Clip, Out, Layer + 1, Style, bParentEnabled);
            else
            {
                const FString Caption = FrontRoomsPhoneText::Translate(
                    TEXTVIEW("CLICK THE PICTURE OR PRESS SPACE TO SEE IT FULL SCREEN"), Language);
                Text(Layer + 2, {0., Height + CaptionGap}, Caption, Paper.CopyWithNewOpacity(.75f));
            }
            if (!Frame || !ShowFrameRate.Get(true)) return Layer + 2;

            const auto Rate = FrontRoomsDesktopGraphics::ReadFrameRate();
            const FString Target = FrontRoomsPhoneText::Translate(TEXTVIEW("TARGET"), Language);
            const FString Readout = FString::Printf(TEXT("%3d FPS  ·  %5.1f MS  ·  %s %d"),
                FMath::RoundToInt(Rate.Measured), 1000. / FMath::Max(Rate.Measured, 1.), *Target, Rate.Target);
            const FString MeterLabel = FrontRoomsPhoneText::Translate(TEXTVIEW("FRAME RATE NOW"), Language);
            constexpr double Inset = 12.;
            constexpr double Dash = 16.;
            constexpr double Pitch = 19.;
            const double DashY = Height - Inset - 4.;
            const double TextY = DashY - 6. - 18.;
            const double ReadoutLeft = Picture.X - Inset - Measure->Measure(Readout, Font).X;
            const double LabelLeft = ReadoutLeft - 16. - Measure->Measure(MeterLabel, Font).X;
            if (ReadoutLeft < Inset || TextY < 0.) return Layer + 2;

            const FLinearColor Outline = FLinearColor::FromSRGBColor(FColor(14, 14, 13));
            const auto MeterText = [&](FVector2D At, const FString& Copy, FLinearColor Tint)
            {
                Text(Layer + 2, At + FVector2D(-1., 0.), Copy, Outline);
                Text(Layer + 2, At + FVector2D(1., 0.), Copy, Outline);
                Text(Layer + 2, At + FVector2D(0., -1.), Copy, Outline);
                Text(Layer + 2, At + FVector2D(0., 1.), Copy, Outline);
                Text(Layer + 3, At, Copy, Tint);
            };
            if (LabelLeft >= Inset) MeterText({LabelLeft, TextY}, MeterLabel, Paper.CopyWithNewOpacity(.75f));
            MeterText({ReadoutLeft, TextY}, Readout, Paper);
            const int32 Lit = FMath::Clamp(FMath::RoundToInt(10. * Rate.Measured / Rate.Target), 0, 10);
            for (int32 Index = 0; Index < 10; ++Index)
            {
                const double X = Picture.X - Inset - (10 - Index) * Pitch + Pitch - Dash;
                Box(Layer + 2, {X - 1., DashY - 1.}, {Dash + 2., 6.}, White, Outline);
                Box(Layer + 3, {X, DashY}, {Dash, 4.}, White, Paper.CopyWithNewOpacity(Index < Lit ? 1.f : .2f));
            }
            return Layer + 3;
        }

    private:
        TWeakObjectPtr<UGameViewportClient> ViewportClient;
        TWeakObjectPtr<UWorld> ViewportWorld;
        TWeakObjectPtr<APlayerController> Player;
        TAttribute<bool> GraphicsActive, ShowFrameRate;
        FSimpleDelegate OnPreview;
        TSharedPtr<FFrontRoomsCaughtFrost> Capture;
        FIntPoint SourceFrame = FIntPoint::ZeroValue;
        FIntPoint SourcePicture = FIntPoint::ZeroValue;
    };

    class SSettingsPeek final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSettingsPeek) {}
            SLATE_ATTRIBUTE(bool, ShowFrameRate)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            ShowFrameRate = Args._ShowFrameRate;
            SetTag(TEXT("FrontRooms.Pause.GraphicsPeek"));
            SetVisibility(EVisibility::HitTestInvisible);
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& View, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            const FVector2D Size = View.GetLocalSize();
            const float Scale = FMath::Sqrt(FMath::Max(.01, (Size.X / 1920.) * (Size.Y / 1080.)));
            const auto Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
            const auto Ink = FLinearColor::FromSRGBColor(FColor(14, 14, 13));
            const auto Language = FrontRoomsPhoneText::Language();
            auto Mono = PreviewFont(Language);
            Mono.Size *= Scale;
            auto Display = Mono;
            if (Language == TEXT("en"))
            {
                static const auto Bayon = MakeShared<FCompositeFont>(NAME_None,
                    FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts/Bayon-Regular.ttf"),
                    EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
                Display = FSlateFontInfo(Bayon, 15.f * Scale);
            }
            const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const auto DrawText = [&](FVector2D At, const FString& Copy, FSlateFontInfo Font)
            {
                const auto Area = View.ToPaintGeometry(Measure->Measure(Copy, Font), FSlateLayoutTransform(At));
                FSlateDrawElement::MakeText(Out, Layer + 1, Area, Copy, Font, ESlateDrawEffect::None,
                    Paper.CopyWithNewOpacity(Style.GetColorAndOpacityTint().A));
            };
            const auto Localize = [&Language](FStringView English)
            {
                return FrontRoomsPhoneText::Translate(English, Language);
            };
            const auto Rate = FrontRoomsDesktopGraphics::ReadFrameRate();
            const double Margin = 72. * Scale;
            const double MeterY = 108. * Scale;
            DrawText({Margin, Margin}, Localize(TEXTVIEW("PREVIEW")), Display);
            if (!ShowFrameRate.Get(true)) return Layer + 1;
            DrawText({Margin, MeterY}, Localize(TEXTVIEW("FRAME RATE NOW")), Mono);
            DrawText({292. * Scale, MeterY}, FString::Printf(TEXT("%d FPS  ·  %.1f MS  ·  %s %d"),
                FMath::RoundToInt(Rate.Measured), 1000. / FMath::Max(1., Rate.Measured),
                *Localize(TEXTVIEW("TARGET")), Rate.Target), Mono);
            const int32 Lit = FMath::Clamp(FMath::RoundToInt(10. * Rate.Measured / Rate.Target), 0, 10);
            const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            for (int32 Index = 0; Index < 10; ++Index)
            {
                const auto Place = FVector2D((292. + Index * 19.) * Scale, 128. * Scale);
                FSlateDrawElement::MakeBox(Out, Layer, View.ToPaintGeometry(FVector2D(18., 6.) * Scale,
                    FSlateLayoutTransform(Place - FVector2D(Scale))), White, ESlateDrawEffect::None, Ink);
                FSlateDrawElement::MakeBox(Out, Layer + 1, View.ToPaintGeometry(FVector2D(16., 4.) * Scale,
                    FSlateLayoutTransform(Place)), White, ESlateDrawEffect::None, Paper.CopyWithNewOpacity(Index < Lit ? 1.f : .2f));
            }
            return Layer + 1;
        }

    private:
        TAttribute<bool> ShowFrameRate;
    };
}

TSharedRef<SWidget> FrontRoomsDesktopSettingsPreview::Create(UGameViewportClient& Client, UWorld& World, APlayerController& Player,
    TAttribute<bool> GraphicsActive, FSimpleDelegate OnPreview, TAttribute<bool> ShowFrameRate)
{
    return SNew(SSettingsPreview, Client, World, Player).GraphicsActive(MoveTemp(GraphicsActive)).OnPreview(MoveTemp(OnPreview)).ShowFrameRate(MoveTemp(ShowFrameRate));
}

TSharedRef<SWidget> FrontRoomsDesktopSettingsPreview::CreatePeek(TAttribute<bool> ShowFrameRate)
{
    return SNew(SSettingsPeek).ShowFrameRate(MoveTemp(ShowFrameRate));
}

#if WITH_DEV_AUTOMATION_TESTS
UObject* FrontRoomsDesktopSettingsPreview::LiveCameraResourceForTest(const SWidget& Preview)
{
    if (Preview.GetType() != FName(TEXT("SSettingsPreview"))) return nullptr;
    return static_cast<const SSettingsPreview&>(Preview).LiveCameraResourceForTest();
}
#endif
