#include "FrontRoomsThreatReadout.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "Layout/Clipping.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/SLeafWidget.h"
#include "../../../UnrealCore/FrontRoomsThreatReadoutLayout.hpp"

namespace
{
    namespace Layout = frontrooms::migration::threat_readout;
    namespace Hud = frontrooms::migration::touchHud;
    using EState = EFrontRoomsRelayRigState;

    const TCHAR* StateKey(EState State)
    {
        switch (State)
        {
        case EState::Dormant: return TEXT("DORMANT");
        case EState::Listen: return TEXT("LISTEN");
        case EState::Hunt: return TEXT("HUNT");
        case EState::Search: return TEXT("SEARCH");
        case EState::Chase: return TEXT("CHASE");
        case EState::BreakDoor: return TEXT("BREAKING DOOR");
        case EState::Wander: return TEXT("WANDER");
        case EState::Away: return TEXT("AWAY");
        case EState::Arrive: return TEXT("ARRIVE");
        case EState::Withdraw: return TEXT("WITHDRAW");
        }
        return TEXT("");
    }

    struct FReadout
    {
        FString State, Distance;
    };

    FReadout FormatReadout(EState State, int32 Metres, int32 Tier, FStringView Language)
    {
        using namespace FrontRoomsPhoneText;
        return {
            State == EState::BreakDoor ? Translate(TEXTVIEW("IT  /  BREAKING DOOR"), Language)
                : Format(TEXTVIEW("IT  /  {0}"), Translate(StateKey(State), Language), Language),
            Format(TEXTVIEW("IT  {0} M"), LexToString(Metres), Language) + TEXT("  /  ") +
                Format(TEXTVIEW("TIER {0}"), LexToString(Tier), Language)
        };
    }

    int32 PlanarMetres(FVector Player, FVector Relay)
    {
        // Unity Vector2.Distance uses horizontal metres, with RoundToInt's even midpoint.
        return int32(FMath::RoundHalfToEven(FVector::Dist2D(Player, Relay) * .01));
    }

    FSlateFontInfo DetailFont(FStringView Language, float Size)
    {
        const TCHAR* Face = TEXT("IBMPlexMono-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hans")) Face = TEXT("NotoSansSC-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hant")) Face = TEXT("NotoSansTC-Regular.otf");
        if (Language == TEXTVIEW("ja")) Face = TEXT("NotoSansJP-Regular.otf");
        if (Language == TEXTVIEW("ko")) Face = TEXT("NotoSansKR-Regular.otf");
        static TMap<FString, TSharedPtr<FCompositeFont>> Fonts;
        if (const auto* Cached = Fonts.Find(Face)) return FSlateFontInfo(*Cached, Size);
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Face;
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
        const auto& Font = Fonts.Add(Face, MakeShared<FCompositeFont>(
            NAME_None, FPaths::ConvertRelativePathToFull(Path), EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
        return FSlateFontInfo(Font, Size);
    }

    class SFrontRoomsThreatReadout final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFrontRoomsThreatReadout) {}
            SLATE_ARGUMENT(TWeakObjectPtr<AFrontRoomsCampaignMode>, Campaign)
            SLATE_ATTRIBUTE(bool, GameHud)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Campaign = Args._Campaign;
            GameHud = Args._GameHud;
            SetTag(FName(TEXT("FrontRooms.Hud.ThreatReadout")));
            SetVisibility(EVisibility::HitTestInvisible);
            ForceVolatile(true);
        }

#if WITH_DEV_AUTOMATION_TESTS
        const FrontRoomsThreatReadout::FPaintSample& ReadPaintSample() const { return PaintSample; }
#endif

    protected:
        void Tick(const FGeometry&, double Time, float Delta) override
        {
            Clock = float(Time);
            if (GameHud.Get(false))
                Opacity = FMath::Min(Opacity + FMath::Max(Delta, 0.f) / .9f, 1.f);
            else
            {
                Opacity = 0.f;
                bPlaced = false;
            }
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
            FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
        {
#if WITH_DEV_AUTOMATION_TESTS
            ++PaintSample.Paint;
            PaintSample.StateText.Reset();
            PaintSample.DistanceText.Reset();
#endif
            const auto* Mode = Campaign.Get();
            const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
            const auto* Relay = Runtime ? Runtime->GetRelay() : nullptr;
            auto* World = Mode ? Mode->GetWorld() : nullptr;
            const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const APawn* Pawn = Player ? Player->GetPawn().Get() : nullptr;
            const auto Local = Geometry.GetLocalSize();
            const float Alpha = Opacity * Style.GetColorAndOpacityTint().A;
            if (!GameHud.Get(false) || Alpha <= 0.f || !Pawn || !Relay || !Relay->IsReleased() ||
                Local.GetMin() <= 0. || !FSlateApplication::IsInitialized())
                return Layer;

            const auto& Frame = Relay->ReadRigFrame();
            const FString Language = FrontRoomsPhoneText::Language();
            const FVector PlayerLocation = Pawn->GetActorLocation();
            const int32 Tier = Runtime->GetLiveTier();
            const auto Readout = FormatReadout(Frame.State, PlanarMetres(PlayerLocation, Frame.Feet), Tier, Language);

            Layout::Layout At = Layout::Desktop({float(Local.X), float(Local.Y)});
            FVector2D Ratio(1., 1.);
            const bool bHandheld = FrontRoomsTouchDisplay::WantsTouchControls();
            Layout::screen::View Handheld;
            TArray<Layout::screen::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
            if (bHandheld)
            {
                const auto* Client = World->GetGameViewport();
                const FIntPoint Pixels = Client && Client->Viewport ? Client->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
                const auto View = FrontRoomsTouchDisplay::Query({double(Pixels.X), double(Pixels.Y)});
                if (View.Points.GetMin() <= 0.) return Layer;
                const auto& Safe = View.BleedInsets;
                Handheld.size = {float(View.Points.X), float(View.Points.Y)};
                Handheld.safe = {Safe.Left, Safe.Bottom, Handheld.size.x - Safe.Right, Handheld.size.y - Safe.Top};
                Handheld.corners = {View.CornerPoints.X, View.CornerPoints.Y, View.CornerPoints.Z, View.CornerPoints.W};
                for (const auto& Bounds : View.Cutouts) Cutouts.Add({Bounds.X, Bounds.Y, Bounds.Z, Bounds.W});
                Handheld.cutouts = {Cutouts.GetData(), static_cast<std::size_t>(Cutouts.Num())};
                At = Layout::MobileBase(Handheld);
                Ratio = Local / View.Points;
            }

            // The source UI sizes type in canvas pixels or handset points, while Slate uses typographic points.
            constexpr float PointsPerPixel = .75f;
            const float FontScale = float(Ratio.Y) * PointsPerPixel;
            const float StateReference = bHandheld ? 11.f : 20.f;
            auto StateFont = FrontRoomsLocalizedControlFont(Language, StateReference);
            StateFont.Size *= (At.statePixels / StateReference) * FontScale;
            const auto MetresFont = DetailFont(Language, At.distancePixels * FontScale);
            const auto Renderer = FSlateApplication::Get().GetRenderer();
            if (!Renderer) return Layer;
            const auto Measure = Renderer->GetFontMeasureService();
            const FVector2D StateSize = Measure->Measure(Readout.State, StateFont);
            const FVector2D DistanceSize = Measure->Measure(Readout.Distance, MetresFont);

            if (bHandheld)
            {
                const auto Give = Layout::MobileGiveWay(Handheld, At, float(FMath::Max(StateSize.X, DistanceSize.X) / Ratio.X));
                if (!bPlaced || FrontRoomsTouchDisplay::PrefersReducedMotion())
                {
                    GiveX.Snap(Give.x);
                    GiveY.Snap(Give.y);
                    bPlaced = true;
                }
                else
                {
                    GiveX.Retarget(Clock, Give.x, .28f, Hud::Ease::CubicOut);
                    GiveY.Retarget(Clock, Give.y, .28f, Hud::Ease::CubicOut);
                }
                At.right += GiveX.At(Clock);
                At.top += GiveY.At(Clock);
            }

            auto Row = [&](const FString& Words, const FSlateFontInfo& Font, FVector2D TextSize, float Top,
                float ClipHeight, FColor Ink)
            {
                const FVector2D Edge(At.right * Ratio.X, Top * Ratio.Y);
                if (bHandheld)
                {
                    const FVector2D ClipStart = Edge - FVector2D(At.width * Ratio.X, 0.);
                    const auto Clip = Geometry.MakeChild(
                        FVector2D(At.width * Ratio.X, ClipHeight * Ratio.Y), FSlateLayoutTransform(ClipStart));
                    Elements.PushClip(FSlateClippingZone(Clip));
                }
                FSlateDrawElement::MakeText(Elements, ++Layer,
                    Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Edge - FVector2D(TextSize.X, 0.))),
                    Words, Font, ESlateDrawEffect::None, FLinearColor::FromSRGBColor(Ink).CopyWithNewOpacity(Alpha));
                if (bHandheld) Elements.PopClip();
            };
            Row(Readout.State, StateFont, StateSize, At.top, 18.f, FColor(244, 223, 59));
            Row(Readout.Distance, MetresFont, DistanceSize, At.top + At.rowPitch, 18.f, FColor(189, 186, 176));
#if WITH_DEV_AUTOMATION_TESTS
            PaintSample.Player = PlayerLocation;
            PaintSample.Relay = Frame.Feet;
            PaintSample.State = Frame.State;
            PaintSample.Tier = Tier;
            PaintSample.StateText = Readout.State;
            PaintSample.DistanceText = Readout.Distance;
#endif
            return Layer;
        }

    private:
        TWeakObjectPtr<AFrontRoomsCampaignMode> Campaign;
        TAttribute<bool> GameHud;
        float Clock = 0.f, Opacity = 0.f;
        mutable Hud::Tween GiveX{0.f}, GiveY{0.f};
        mutable bool bPlaced = false;
#if WITH_DEV_AUTOMATION_TESTS
        mutable FrontRoomsThreatReadout::FPaintSample PaintSample;
#endif
    };
}

TSharedRef<SWidget> FrontRoomsThreatReadout::Make(AFrontRoomsCampaignMode& Campaign, TAttribute<bool> GameHud)
{
    return SNew(SFrontRoomsThreatReadout).Campaign(&Campaign).GameHud(MoveTemp(GameHud));
}

#if WITH_DEV_AUTOMATION_TESTS
const FrontRoomsThreatReadout::FPaintSample* FrontRoomsThreatReadout::ReadPaintSample(const SWidget& Widget)
{
    return Widget.GetType() == FName(TEXT("SFrontRoomsThreatReadout"))
        ? &static_cast<const SFrontRoomsThreatReadout&>(Widget).ReadPaintSample() : nullptr;
}
#endif
