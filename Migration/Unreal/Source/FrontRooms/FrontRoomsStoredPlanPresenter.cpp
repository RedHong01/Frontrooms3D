#include "FrontRoomsStoredPlanPresenter.h"

#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "Engine/GameViewportClient.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/SLeafWidget.h"

namespace Prompt = frontrooms::migration::stored_plan_prompt;

namespace
{
    // The paper close-up is registered as a viewport overlay at 180.
    constexpr int32 PromptLayer = 181;

    FSlateFontInfo PromptFont(FStringView Language, float Points)
    {
        auto Font = FrontRoomsLocalizedControlFont(Language, Points);
        if ((!Language.IsEmpty() && Language != TEXTVIEW("en")) || !Font.CompositeFont) return Font;

        static const TSharedPtr<const FCompositeFont> BayonWithMiddleDot = [Bayon = Font.CompositeFont]()
            -> TSharedPtr<const FCompositeFont>
        {
            const FString Mono = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() /
                TEXT("FrontRooms/RuntimeData/Fonts/IBMPlexMono-Regular.ttf"));
            if (!FPaths::FileExists(Mono)) return {};

            // Bayon has no U+00B7. The desktop controls legend's existing IBM Plex face supplies only that glyph.
            auto Combined = MakeShared<FCompositeFont>(*Bayon);
            auto& Separator = Combined->SubTypefaces.AddDefaulted_GetRef();
            Separator.Typeface.AppendFont(NAME_None, Mono, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            Separator.CharacterRanges.Emplace(0x00b7);
            return Combined;
        }();
        if (BayonWithMiddleDot) Font.CompositeFont = BayonWithMiddleDot;
        return Font;
    }

    FString PromptWords(Prompt::Line Line, const AFrontRoomsCampaignController& Player,
        const Prompt::Frame& Frame, bool bGamepad)
    {
        using Device = FrontRoomsTitleControlsLegend::EInputDevice;
        const FString Language = FrontRoomsPhoneText::Language();
        const auto DeviceKind = bGamepad ? FrontRoomsTitleDevice(&Player, EFrontRoomsTitleInput::Gamepad) : Device::KeyboardMouse;
        const auto Word = [&Language](FStringView Key) { return FrontRoomsPhoneText::Translate(Key, Language); };
        const auto Pair = [&Word](FStringView Control, FStringView Verb) { return FString(Control) + TEXT("  ·  ") + Word(Verb); };

        switch (Line)
        {
        case Prompt::Line::Back:
            return Pair(FrontRoomsTitleControlsLegend::GetBackKey(DeviceKind, &Player), TEXTVIEW("BACK"));
        case Prompt::Line::Closer:
            if (Frame.touch) return Word(TEXTVIEW("TAP  ·  CLOSER"));
            switch (DeviceKind)
            {
            // The native landing read currently enters full view on mouse click, using either button.
            case Device::KeyboardMouse: return Pair(TEXT("LMB"), TEXTVIEW("CLOSER"));
            case Device::PlayStation: return Pair(TEXT("R2"), TEXTVIEW("CLOSER"));
            case Device::Nintendo: return Pair(TEXT("ZR"), TEXTVIEW("CLOSER"));
            default: return Pair(TEXT("RT"), TEXTVIEW("CLOSER"));
            }
        case Prompt::Line::Phone:
            switch (DeviceKind)
            {
            case Device::KeyboardMouse: return Pair(TEXT("TAB"), TEXTVIEW("PHONE"));
            case Device::PlayStation: return Pair(TEXT("R1"), TEXTVIEW("PHONE"));
            case Device::Nintendo: return Pair(TEXT("R"), TEXTVIEW("PHONE"));
            default: return Pair(TEXT("RB"), TEXTVIEW("PHONE"));
            }
        default: return {};
        }
    }
}

class SFrontRoomsStoredPlanPrompt final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFrontRoomsStoredPlanPrompt) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }

    void Present(const FString& Text, float Opacity, bool bInHandheld, FVector2D ViewportPixels, FStringView Language)
    {
        Words = Text;
        Alpha = Opacity;
        bHandheld = bInHandheld;
        Pixels = ViewportPixels;
        Font = PromptFont(Language, bHandheld ? 17.f : 20.f);
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        if (Words.IsEmpty() || Alpha <= 0.f || Pixels.GetMin() <= 0. ||
            Geometry.GetLocalSize().GetMin() <= 0. || !FSlateApplication::IsInitialized()) return Layer;

        const auto Canvas = Geometry.GetLocalSize();
        const auto Renderer = FSlateApplication::Get().GetRenderer();
        if (!Renderer) return Layer;
        const float Density = bHandheld ? FrontRoomsTouchDisplay::Query(Pixels).PixelsPerPoint :
            float(FMath::Sqrt(Pixels.X / 1920. * Pixels.Y / 1080.));
        const auto Ratio = Canvas * FMath::Max(Density, .01f) / Pixels;
        auto Label = Font;
        Label.Size *= .75f * float(Ratio.Y);
        const FVector2D Extent = Renderer->GetFontMeasureService()->Measure(Words, Label);
        const FVector2D Centre(Canvas.X * .5, Canvas.Y - Prompt::CentreFromBottom * Ratio.Y);
        const float InkAlpha = Alpha * Style.GetColorAndOpacityTint().A;
        const auto Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232)).CopyWithNewOpacity(InkAlpha);
        const auto Keyline = FLinearColor::FromSRGBColor(FColor(20, 20, 20)).CopyWithNewOpacity(.7763932f * InkAlpha);
        const auto Draw = [&](FVector2D Offset, FLinearColor Color)
        {
            FSlateDrawElement::MakeText(Elements, uint32(Layer),
                Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Centre - Extent * .5 + Offset * Ratio)),
                Words, Label, ESlateDrawEffect::None, Color);
        };

        ++Layer;
        const float Stroke = bHandheld ? 1.f : 2.f;
        for (const float X : {-Stroke, Stroke})
            for (const float Y : {-Stroke, Stroke})
                Draw({X, Y}, Keyline);
        ++Layer;
        Draw(FVector2D::ZeroVector, Paper);
        return Layer;
    }

private:
    FString Words;
    FSlateFontInfo Font;
    FVector2D Pixels = FVector2D::ZeroVector;
    float Alpha = 0.f;
    bool bHandheld = false;
};

FFrontRoomsStoredPlanPresenter::~FFrontRoomsStoredPlanPresenter() { Detach(); }

void FFrontRoomsStoredPlanPresenter::SetRead(bool bReading, bool bFullView, bool bCanGetCloser, bool bPhoneOffered)
{
    Frame.reading = bReading;
    Frame.fullView = bFullView;
    Frame.closerOffered = bCanGetCloser;
    Frame.phoneOffered = bPhoneOffered;
}

void FFrontRoomsStoredPlanPresenter::ResetPresentation()
{
    Frame = {};
    State.ResetPresentation();
    LastWords.Reset();
#if WITH_DEV_AUTOMATION_TESTS
    TestSample = {};
#endif
    Detach();
}

void FFrontRoomsStoredPlanPresenter::Tick(AFrontRoomsCampaignController& Player, UGameViewportClient* Viewport,
    bool bMayShow, bool bTouch, bool bGamepad, float Delta)
{
#if WITH_DEV_AUTOMATION_TESTS
    TestSample = {};
#endif
    if (!bMayShow || !Viewport || !Viewport->Viewport || !FSlateApplication::IsInitialized())
    {
        State.ResetPresentation();
        LastWords.Reset();
        Detach();
        return;
    }

    Frame.delta = Delta;
    Frame.handheld = FrontRoomsTouchDisplay::WantsTouchControls();
    Frame.touch = bTouch;
    Frame.reducedMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();
    Frame.reduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
    const auto Pose = State.Advance(Frame);
#if WITH_DEV_AUTOMATION_TESTS
    TestSample.Pose = Pose;
    TestSample.FrameNumber = GFrameCounter;
    TestSample.QuietSeconds = State.QuietSecondsForTest();
    TestSample.bReading = Frame.reading;
    TestSample.bFullView = Frame.fullView;
    TestSample.bPhoneOffered = Frame.phoneOffered;
    TestSample.bTouch = Frame.touch;
    TestSample.bGamepad = bGamepad;
#endif
    if (!Pose.retained) LastWords = PromptWords(Pose.line, Player, Frame, bGamepad);
    if (Pose.alpha <= 0.f || LastWords.IsEmpty())
    {
        Detach();
        return;
    }

    if (!Widget || OwnerViewport.Get() != Viewport)
    {
        Detach();
        SAssignNew(Widget, SFrontRoomsStoredPlanPrompt);
        OwnerViewport = Viewport;
        Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), PromptLayer);
    }
    FVector2D ViewSize = FVector2D::ZeroVector;
    Viewport->GetViewportSize(ViewSize);
    Widget->Present(LastWords, Pose.alpha, Frame.handheld, ViewSize, FrontRoomsPhoneText::Language());
#if WITH_DEV_AUTOMATION_TESTS
    TestSample.bPresented = ViewSize.GetMin() > 0.;
    if (TestSample.bPresented) TestSample.PaintedWords = LastWords;
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
const FFrontRoomsStoredPlanPromptSample* FFrontRoomsStoredPlanPresenter::FreshSampleForTest() const
{
    const uint64 SampleFrame = TestSample.FrameNumber;
    return SampleFrame <= GFrameCounter && GFrameCounter - SampleFrame <= 1 ? &TestSample : nullptr;
}
#endif

void FFrontRoomsStoredPlanPresenter::Detach()
{
    if (Widget && OwnerViewport.IsValid())
        OwnerViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
    Widget.Reset();
    OwnerViewport.Reset();
}
