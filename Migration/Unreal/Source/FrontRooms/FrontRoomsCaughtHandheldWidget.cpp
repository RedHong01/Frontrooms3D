#include "FrontRoomsCaughtHandheldWidget.h"

#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Containers/StringConv.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Internationalization/BreakIterator.h"
#include "Internationalization/IBreakIterator.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
    namespace Model = frontrooms::migration::caughtHandheld;
    namespace Touch = frontrooms::migration::touchHud;
    using FLines = TArray<FString, TInlineAllocator<4>>;

    FString TextKey(std::string_view Value)
    {
        return FString(int32(Value.size()), ANSI_TO_TCHAR(Value.data()));
    }

    FSlateFontInfo SerifOrMono(FStringView Culture, float Size, bool bMono = false)
    {
        constexpr struct { const TCHAR* Language; const TCHAR* File; } Cjk[] = {
            {TEXT("zh-Hans"), TEXT("NotoSerifSC-Regular.ttf")}, {TEXT("zh-Hant"), TEXT("NotoSerifTC-Regular.otf")},
            {TEXT("ja"), TEXT("NotoSerifJP-Regular.otf")}, {TEXT("ko"), TEXT("NotoSerifKR-Regular.otf")}
        };
        const TCHAR* File = bMono ? TEXT("IBMPlexMono-Regular.ttf") : TEXT("SourceSerif4-Variable.ttf");
        if (!bMono)
            for (const auto& Type : Cjk)
                if (Culture == Type.Language) { File = Type.File; break; }
        static TMap<FString, TSharedPtr<const FCompositeFont>> Faces;
        const auto* Face = Faces.Find(File);
        if (!Face)
        {
            const auto Path = FPaths::ConvertRelativePathToFull(
                FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
            if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(bMono ? TEXT("Mono") : TEXT("Regular"), Size);
            Face = &Faces.Add(File, MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
        }
        return FSlateFontInfo(*Face, Size);
    }

    FLines Lines(const FString& Text, const FSlateFontInfo& Font, const FSlateFontMeasure& Measure, float Width)
    {
        FLines Output;
        if (Measure.Measure(Text, Font).X <= Width)
        {
            Output.Add(Text);
            return Output;
        }

        auto Breaks = FBreakIterator::CreateLineBreakIterator();
        Breaks->SetStringRef(Text);
        int32 Start = 0;
        while (Start < Text.Len())
        {
            int32 End = Start;
            for (int32 At = Breaks->MoveToCandidateAfter(Start); At != INDEX_NONE; At = Breaks->MoveToNext())
            {
                if (Measure.Measure(Text.Mid(Start, At - Start).TrimEnd(), Font).X > Width) break;
                End = At;
            }
            if (End == Start)
            {
                const auto At = Measure.FindLastWholeCharacterIndexBeforeOffset(Text, Start, Text.Len(),
                    Font, FMath::Max(1, FMath::FloorToInt32(Width)), false);
                End = FMath::Clamp(At + 1, Start + 1, Text.Len());
                if (End < Text.Len() && StringConv::IsLowSurrogate(Text[End])) ++End;
            }
            Output.Add(Text.Mid(Start, End - Start).TrimEnd());
            Start = End;
            while (Start < Text.Len() && FChar::IsWhitespace(Text[Start])) ++Start;
        }
        return Output;
    }

    Model::Point TouchPoint(const FGeometry& Geometry, const FPointerEvent& Event, FVector2D PointsToSlate)
    {
        const auto Point = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) / PointsToSlate;
        return {float(Point.X), float(Point.Y)};
    }

    FVector2D Vec(Model::Point Point) { return {Point.x, Point.y}; }
    FLinearColor WithAlpha(FLinearColor Color, float Alpha) { return Color.CopyWithNewOpacity(FMath::Clamp(Alpha, 0.f, 1.f)); }

    const FLinearColor Ink(FColor(10, 10, 10));
    const FLinearColor Accent(FColor(244, 223, 59));
    const FLinearColor Paper(FColor(237, 235, 224));

    int32 PaintCurtain(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        FVector2D FramePoints, FVector2D PointToSlate, const FSlateBrush* Camera, const FSlateBrush* PaperTile,
        bool bOpaqueWarmPass, float Alpha)
    {
        const auto Draw = [&](FVector2D TopLeft, FVector2D Size, const FSlateBrush* Brush, FLinearColor Color,
            ESlateDrawEffect Effects = ESlateDrawEffect::None)
        {
            if (Color.A <= 0.f || Size.GetMin() <= 0.) return;
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size * PointToSlate,
                FSlateLayoutTransform(TopLeft * PointToSlate)), Brush, Effects, Color);
        };

        if (Camera)
            Draw({}, FramePoints, Camera, WithAlpha(FLinearColor::White, Alpha), ESlateDrawEffect::IgnoreTextureAlpha);
        const auto Mode = Camera ? Model::Backdrop::FrozenCamera :
            bOpaqueWarmPass ? Model::Backdrop::WarmPass : Model::Backdrop::NoCamera;
        ++Layer;
        const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        Draw({}, FramePoints, White, WithAlpha(Paper, Alpha * Model::FrostVeilAlpha(Mode)));
        if (PaperTile)
        {
            ++Layer;
            Elements.PushClip(FSlateClippingZone(Geometry));
            constexpr double TileWidth = 280., TileHeight = 420.;
            for (double Y = 0.; Y < FramePoints.Y; Y += TileHeight)
                for (double X = 0.; X < FramePoints.X; X += TileWidth)
                    Draw({X, Y}, {TileWidth, TileHeight}, PaperTile, WithAlpha(FLinearColor::White, Alpha));
            Elements.PopClip();
        }
        return Layer;
    }

    // Viewport content is independent of game mode EndPlay. This temporary layer owns only
    // the frozen brushes and never acquires focus, captures a new scene, or controls retry.
    class SFrontRoomsCaughtExitCurtain final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFrontRoomsCaughtExitCurtain) {}
        SLATE_END_ARGS()

        void Construct(const FArguments&) { ForceVolatile(true); }

        static bool Attach(UGameViewportClient& Client, const FSoftObjectPath& RetryMap,
            TSharedPtr<const FSlateBrush> Camera, TSharedPtr<const FSlateBrush> PaperTile,
            bool bOpaqueWarmPass, float Alpha)
        {
            auto* World = Client.GetWorld();
            if (!Client.Viewport || !IsValid(World) || !Client.GetGameInstance() ||
                !FrontRoomsTouchDisplay::WantsTouchControls() || Alpha <= 0.f)
                return false;

            auto Curtain = SNew(SFrontRoomsCaughtExitCurtain)
                .Visibility(EVisibility::HitTestInvisible)
                .Tag(TEXT("FrontRooms.Caught.RetryCurtain"));
            Curtain->Viewport = &Client;
            Curtain->Surface = Client.Viewport;
            Curtain->VisibleWorld = World;
            Curtain->RetryPackage = RetryMap.GetLongPackageName();
            Curtain->Camera = MoveTemp(Camera);
            Curtain->PaperTile = MoveTemp(PaperTile);
            if (Curtain->Camera) Curtain->CameraTexture.Reset(Curtain->Camera->GetResourceObject());
            if (Curtain->PaperTile) Curtain->PaperTexture.Reset(Curtain->PaperTile->GetResourceObject());
            Curtain->bOpaqueWarmPass = bOpaqueWarmPass;
            Curtain->InitialAlpha = Alpha;
            Curtain->Clock = Model::CurtainLift(FPlatformTime::Seconds());

            // The Caught overlay is at 60 and keeps drawing its card until travel removes it.
            Client.AddViewportWidgetContent(Curtain, 59);
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(Curtain, &SFrontRoomsCaughtExitCurtain::Advance));
            return true;
        }

#if WITH_DEV_AUTOMATION_TESTS
        SFrontRoomsCaughtHandheld::FRetryCurtainProof Proof() const
        {
            return {CameraTexture.Get(), AlphaOnRetryMap};
        }
#endif

    protected:
        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            const auto* Client = Viewport.Get();
            const auto* World = DrawableWorld(Client);
            if (!World) return Layer;
            const auto Size = Surface->GetSizeXY();
            const auto Display = FrontRoomsTouchDisplay::Query(FVector2D(Size.X, Size.Y));
            if (Display.Points.GetMin() <= 0. || Geometry.GetLocalSize().GetMin() <= 0.) return Layer;
            const float Alpha = Clock.Alpha(InitialAlpha) * Style.GetColorAndOpacityTint().A;
#if WITH_DEV_AUTOMATION_TESTS
            if ((bHandedOff || World != VisibleWorld.Get()) && Alpha > 0.f && !AlphaOnRetryMap.IsSet())
                AlphaOnRetryMap = Alpha;
#endif
            return PaintCurtain(Geometry, Elements, Layer, Display.Points, Geometry.GetLocalSize() / Display.Points,
                Camera.Get(), PaperTile.Get(), bOpaqueWarmPass, Alpha);
        }

    private:
        UWorld* DrawableWorld(const UGameViewportClient* Client) const
        {
            if (!Client || Client->Viewport != Surface || !FrontRoomsTouchDisplay::WantsTouchControls()) return nullptr;
            auto* World = Client->GetWorld();
            if (!IsValid(World) || World->GetGameInstance() != Client->GetGameInstance()) return nullptr;
            if (World == VisibleWorld.Get()) return World;

            // Only the expected, explicitly retried map may reuse the frozen image.
            if (bHandedOff || !World->URL.HasOption(TEXT("Retry")) ||
                UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) != RetryPackage)
                return nullptr;
            return World;
        }

        bool Advance(float)
        {
            auto* Client = Viewport.Get();
            if (auto* World = DrawableWorld(Client))
            {
                const bool bNewWorld = World != VisibleWorld.Get();
                Clock.Advance(FPlatformTime::Seconds(), bNewWorld);
                if (!Clock.IsFinished())
                {
                    if (bNewWorld)
                    {
                        VisibleWorld = World;
                        bHandedOff = true;
                    }
                    return true;
                }
            }

            auto KeepAlive = SharedThis(this);
            if (Client) Client->RemoveViewportWidgetContent(KeepAlive);
            Camera.Reset();
            PaperTile.Reset();
            CameraTexture.Reset();
            PaperTexture.Reset();
            return false;
        }

        TWeakObjectPtr<UGameViewportClient> Viewport;
        TWeakObjectPtr<UWorld> VisibleWorld;
        FViewport* Surface = nullptr;
        FString RetryPackage;
        TSharedPtr<const FSlateBrush> Camera, PaperTile;
        TStrongObjectPtr<UObject> CameraTexture, PaperTexture;
        Model::CurtainLift Clock;
        float InitialAlpha = 0.f;
        bool bOpaqueWarmPass = false, bHandedOff = false;
#if WITH_DEV_AUTOMATION_TESTS
        mutable TOptional<float> AlphaOnRetryMap;
#endif
    };

    bool KeyboardConfirm(FKey Key) { return Key == EKeys::Enter || Key == EKeys::SpaceBar; }

    bool GamepadConfirm(FKey Key, Model::Device Mode)
    {
        const auto Input = Model::RetryFor(Mode, Model::RetryDelay);
        return Key == (Input.control == Model::ConfirmControl::PadEast ?
            EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom);
    }
}

void SFrontRoomsCaughtHandheld::Construct(const FArguments& Args)
{
    Stats = Args._Stats;
    Language = Args._Language.IsEmpty() ? FrontRoomsPhoneText::Language() : Args._Language;
    const auto Localize = [&](std::string_view Key) { return FrontRoomsPhoneText::Translate(TextKey(Key), Language); };
    Title = Localize(Model::Title);
    Subtitle = Localize(Model::Subtitle);
    Retry = Localize(Model::Retry);
    if (!Args._Location.IsEmpty())
        Location = FrontRoomsPhoneText::Format(TextKey(Model::LocationFormat), Args._Location, Language);
    for (std::size_t I = 0; I < Labels.size(); ++I) Labels[I] = Localize(Model::StatLabels[I]);

    Display = Args._Display;
    Device = Args._Device;
    GamepadDevice = Args._GamepadDevice;
    ReduceMotion = Args._ReduceMotion;
    Now = Args._Now;
    StartedAt = Args._StartedAt >= 0. ? Args._StartedAt : Clock();
    InitialWash = FMath::Clamp(Args._InitialWash, 0.f, 1.f);
    if (FSlateApplication::IsInitialized())
        EntryLead = FMath::Clamp(FSlateApplication::Get().GetDeltaTime(), 0.f, 1.f / 60.f);
    bOpaqueWarmPass = Args._OpaqueWarmPass;
    PaperBrush = Args._PaperBrush;
    FrozenSceneBrush = Args._FrozenSceneBrush;
    OnRetry = Args._OnRetry;
    ForceVolatile(true);
}

void SFrontRoomsCaughtHandheld::LiftCurtain(UGameViewportClient& Client, const FSoftObjectPath& RetryMap)
{
    if (bCurtainForwarded) return;
    const float Wash = Model::WashIn(Age() + EntryLead, InitialWash);
    bCurtainForwarded = SFrontRoomsCaughtExitCurtain::Attach(Client, RetryMap, FrozenSceneBrush.Get(nullptr),
        PaperBrush, bOpaqueWarmPass, Wash);
}

double SFrontRoomsCaughtHandheld::Clock() const { return Now.IsSet() ? Now.Get() : FPlatformTime::Seconds(); }
float SFrontRoomsCaughtHandheld::Age() const { return float(FMath::Max(0., Clock() - StartedAt)); }

bool SFrontRoomsCaughtHandheld::Reduced() const
{
    if (ReduceMotion.IsSet()) return ReduceMotion.Get();
    return FrontRoomsTouchDisplay::PrefersReducedMotion();
}

auto SFrontRoomsCaughtHandheld::ActiveDevice() const -> EDevice
{
    return LocalDevice.Get(Device.Get(EDevice::Touch));
}

auto SFrontRoomsCaughtHandheld::ResolveGamepad() const -> EDevice
{
    return GamepadDevice.Get(EDevice::Xbox);
}

auto SFrontRoomsCaughtHandheld::LayoutFor(const FGeometry& Geometry) const -> TOptional<FLayout>
{
    const auto Size = Geometry.GetLocalSize();
    const FDisplay View = Display.Get(FDisplay{});
    if (View.Points.GetMin() <= 0. || Size.GetMin() <= 0.) return {};

    const FVector2D Ratio = Size / View.Points;
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    auto Font = FrontRoomsLocalizedControlFont(Language, Model::RetryPoints);
    Font.Size *= float(Ratio.Y) * .75f;
    const float RetryWidth = float(Measure->Measure(Retry, Font).X / Ratio.X);
    const float Height = float(View.Points.Y);
    const Model::View Points{float(View.Points.X), Height, View.Insets.Left, View.Insets.Top,
        View.Insets.Right, View.Insets.Bottom, View.IsLarge()};
    TArray<Model::Cutout, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
    for (const auto& Cut : View.Cutouts)
        Cutouts.Add({Cut.X, Height - Cut.W, Cut.Z, Height - Cut.Y});
    const Model::Shape Shape{{View.CornerPoints.X, View.CornerPoints.Y, View.CornerPoints.Z, View.CornerPoints.W},
        std::span<const Model::Cutout>(Cutouts.GetData(), Cutouts.Num())};
    const auto Card = Model::Place(Points, Shape, RetryWidth, Language == TEXT("en"));
    return FLayout{Card, Ratio, View.Points, Card.retry.centre.x - Points.width * .5f,
        frontrooms::migration::titlePrompt::MenuWidth(Points)};
}

FVector2D SFrontRoomsCaughtHandheld::ComputeDesiredSize(float) const
{
    return Display.Get(FDisplay{}).Points;
}

void SFrontRoomsCaughtHandheld::Tick(const FGeometry& Geometry, const double, const float)
{
    const auto At = float(Clock() - StartedAt);
    const bool bReduced = Reduced();
    ChipScale = Press.Step(At, Pointer && Pointer->bStillOnChip, bReduced);
    if (const auto Layout = LayoutFor(Geometry))
    {
        const auto Offset = Layout->ChipClearance;
        if (!bClearanceSet || bReduced || Model::RetryCard(At, bReduced, Layout->MenuWidth).alpha <= .001f)
            Clearance.Snap(Offset);
        else Clearance.Retarget(At, Offset, .28f, Touch::Ease::CubicOut);
        bClearanceSet = true;
    }
}

bool SFrontRoomsCaughtHandheld::Owns(const FPointerEvent& Event) const
{
    return Pointer && Pointer->User == Event.GetUserIndex() && Pointer->Index == Event.GetPointerIndex() &&
        Pointer->bTouch == Event.IsTouchEvent();
}

FReply SFrontRoomsCaughtHandheld::Begin(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (!Event.IsTouchEvent() && Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Handled();
    LocalDevice = Event.IsTouchEvent() ? EDevice::Touch : EDevice::Keyboard;
    const auto Layout = LayoutFor(Geometry);
    if (!Pointer && !bRetryAccepted && Layout &&
        Model::BeginRetryTouch(Layout->Card, TouchPoint(Geometry, Event, Layout->PointsToSlate), Age()))
    {
        Pointer = FPointer{Event.GetUserIndex(), Event.GetPointerIndex(), Event.IsTouchEvent(), true};
        return FReply::Handled().CaptureMouse(AsShared());
    }
    return FReply::Handled();
}

FReply SFrontRoomsCaughtHandheld::Move(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (Owns(Event))
    {
        const auto Layout = LayoutFor(Geometry);
        Pointer->bStillOnChip = Layout && Layout->Card.retryKeep.Contains(TouchPoint(Geometry, Event, Layout->PointsToSlate));
    }
    return FReply::Handled();
}

FReply SFrontRoomsCaughtHandheld::End(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (!Event.IsTouchEvent() && Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Handled();
    if (!Owns(Event)) return FReply::Handled();
    const auto Layout = LayoutFor(Geometry);
    const bool bRetry = Pointer->bStillOnChip && Layout &&
        Layout->Card.retryKeep.Contains(TouchPoint(Geometry, Event, Layout->PointsToSlate));
    Pointer.Reset();
    if (bRetry) RequestRetry();
    return FReply::Handled().ReleaseMouseCapture();
}

FReply SFrontRoomsCaughtHandheld::RequestRetry()
{
    if (!bRetryAccepted && Model::RetryReady(Age()) && OnRetry.IsBound())
    {
        bRetryAccepted = true;
        if (!OnRetry.Execute()) bRetryAccepted = false;
    }
    return FReply::Handled();
}

FReply SFrontRoomsCaughtHandheld::HandlePlatformBack() { return RequestRetry(); }

FReply SFrontRoomsCaughtHandheld::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    const auto Key = Event.GetKey();
    if (Key == EKeys::Android_Back)
        return Event.IsRepeat() ? FReply::Handled() : HandlePlatformBack();

    LocalDevice = Key.IsGamepadKey() ? ResolveGamepad() : EDevice::Keyboard;
    if (Event.IsRepeat() || !(KeyboardConfirm(Key) || GamepadConfirm(Key, ActiveDevice()))) return FReply::Handled();
    ConfirmAt = Clock();
    return RequestRetry();
}

FReply SFrontRoomsCaughtHandheld::OnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent& Event)
{
    if (Event.GetKey().IsGamepadKey() && FMath::Abs(Event.GetAnalogValue()) > .3f)
        LocalDevice = ResolveGamepad();
    return FReply::Handled();
}

FReply SFrontRoomsCaughtHandheld::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) { return Begin(G, E); }
FReply SFrontRoomsCaughtHandheld::OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) { return Begin(G, E); }
FReply SFrontRoomsCaughtHandheld::OnMouseMove(const FGeometry& G, const FPointerEvent& E) { return Move(G, E); }
FReply SFrontRoomsCaughtHandheld::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) { return End(G, E); }
FReply SFrontRoomsCaughtHandheld::OnTouchStarted(const FGeometry& G, const FPointerEvent& E) { return Begin(G, E); }
FReply SFrontRoomsCaughtHandheld::OnTouchMoved(const FGeometry& G, const FPointerEvent& E) { return Move(G, E); }
FReply SFrontRoomsCaughtHandheld::OnTouchEnded(const FGeometry& G, const FPointerEvent& E) { return End(G, E); }
void SFrontRoomsCaughtHandheld::OnMouseCaptureLost(const FCaptureLostEvent&) { Pointer.Reset(); }

int32 SFrontRoomsCaughtHandheld::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const
{
    const auto Layout = LayoutFor(Geometry);
    if (!Layout) return Layer;
    const auto& Card = Layout->Card;
    const auto PointToSlate = Layout->PointsToSlate;
    const float FontScale = float(PointToSlate.Y) * .75f;
    const float Group = Style.GetColorAndOpacityTint().A;
    const auto AgeSeconds = Age();
    const bool bReduced = Reduced();
    const auto Motion = Model::Sample(AgeSeconds, EntryLead, bReduced, Stats, InitialWash, Layout->MenuWidth);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

    const auto Draw = [&](FVector2D TopLeft, FVector2D Size, const FSlateBrush* Brush, FLinearColor Color,
        ESlateDrawEffect Effects = ESlateDrawEffect::None)
    {
        if (Color.A <= 0.f || Size.GetMin() <= 0.) return;
        FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size * PointToSlate,
            FSlateLayoutTransform(TopLeft * PointToSlate)), Brush, Effects, Color);
    };
    const auto Box = [&](const Model::Box& Bounds, FLinearColor Color)
    {
        const auto Size = Vec(Bounds.size);
        Draw(Vec(Bounds.centre) - Size * .5, Size, White, Color);
    };
    const auto Text = [&](const FString& Value, Model::Box Bounds, Model::Item Animation,
        float Size, float MinSize, bool bSerif, bool bWrap, float Inset = 0.f)
    {
        if (Value.IsEmpty() || Animation.alpha <= 0.f) return;
        FLines TextLines;
        FSlateFontInfo Font;
        const auto Available = Vec(Bounds.size) * PointToSlate;
        float Height = 0.f;
        for (float Points = Size; Points >= MinSize; Points -= 1.f)
        {
            if (bSerif) Font = SerifOrMono(Language, Points * FontScale);
            else
            {
                Font = FrontRoomsLocalizedControlFont(Language, Points);
                Font.Size *= FontScale;
            }
            TextLines.Reset();
            if (bWrap) TextLines = Lines(Value, Font, *Measure, float(Available.X));
            else TextLines.Add(Value);
            Height = Measure->GetMaxCharacterHeight(Font);
            if ((TextLines.Num() * Height <= Available.Y && Measure->Measure(TextLines[0], Font).X <= Available.X) || Points == MinSize)
                break;
        }
        const auto Centre = (Vec(Bounds.centre) + FVector2D(Animation.offsetX, 0.)) * PointToSlate;
        double Y = Centre.Y - TextLines.Num() * Height * .5 + Inset * PointToSlate.Y;
        for (const auto& Line : TextLines)
        {
            const auto Extent = Measure->Measure(Line, Font);
            FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(Extent,
                FSlateLayoutTransform(FVector2D(Centre.X - Extent.X * .5, Y))), Line, Font,
                ESlateDrawEffect::None, WithAlpha(Ink, Animation.alpha * Group));
            Y += Height;
        }
    };

    if (!bCurtainForwarded)
    {
        const auto Camera = FrozenSceneBrush.Get(nullptr);
        Layer = PaintCurtain(Geometry, Elements, Layer, Layout->FramePoints, PointToSlate, Camera.Get(), PaperBrush.Get(),
            bOpaqueWarmPass, Motion.wash * Group);
    }

    ++Layer;
    Text(Title, Card.title, Motion.title, Model::TitlePoints, Model::MinTitlePoints, false, true);
    Text(Subtitle, Card.subtitle, Motion.subtitle, Model::SubtitlePoints, Model::MinLabelPoints, false, true);
    for (std::size_t I = 0; I < Labels.size(); ++I)
    {
        FString Number = LexToString(Motion.value[I]);
        if (I == 0) Number = FrontRoomsPhoneText::Format(TextKey(Model::SecondsFormat), Number, Language);
        Text(Number, Card.numbers[I], Motion.number[I], Model::StatPoints, Model::StatPoints, true, false);
        Text(Labels[I], Card.labels[I], Motion.label[I], Model::StatLabelPoints, Model::MinLabelPoints, false, true);
    }
    auto Rule = Card.rule;
    Rule.centre.x += Motion.rule.offsetX;
    Box(Rule, WithAlpha(Ink, Motion.rule.alpha * Group * Model::RuleAlpha));
    Text(Location, Card.location, Motion.location, Model::LocationPoints, Model::LocationPoints, true, Card.compact);

    if (Motion.retry.alpha <= 0.f) return Layer;
    const auto Current = Model::RetryFor(ActiveDevice(), AgeSeconds);
    const float ClearanceX = bClearanceSet ? Clearance.At(AgeSeconds) - Layout->ChipClearance : 0.f;
    const float MovedX = ClearanceX + Motion.retry.offsetX;
    auto Chip = Card.retry;
    Chip.centre.x += MovedX;
    Chip.size.x *= ChipScale;
    Chip.size.y *= ChipScale;
    const bool bPressed = Pointer && Pointer->bStillOnChip;
    const float ChipAlpha = Motion.retry.alpha * Group;
    const float GlyphAlpha = Current.glyphAlpha * ChipAlpha;
    const auto Fill = bPressed && Current.glyph == Model::ConfirmGlyph::None ? FMath::Lerp(Accent, Ink, .08f) : Accent;
    ++Layer;
    Box(Chip, WithAlpha(Fill, ChipAlpha));
    ++Layer;
    Text(Retry, Chip, {Motion.retry.alpha, 0.f}, Model::RetryPoints, Model::RetryPoints, false, false, -1.f);
    if (Current.glyph == Model::ConfirmGlyph::None) return Layer;

    const bool bKeyboard = Current.glyph == Model::ConfirmGlyph::Enter;
    const bool bCross = Current.glyph == Model::ConfirmGlyph::PlayStationCross;
    const FString Mark = bKeyboard ? TEXT("ENTER") : TEXT("A");
    const auto Face = SerifOrMono(Language, 13.f * Model::KeycapScale * FontScale, true);
    const auto Extent = Measure->Measure(Mark, Face);
    const float Band = 24.f * Model::KeycapScale;
    const float Width = bKeyboard ? FMath::Max(Band,
        FMath::RoundHalfToEven(float(Extent.X / PointToSlate.X / Model::KeycapScale) + 16.f) * Model::KeycapScale) : Band;
    const bool bTap = Clock() - ConfirmAt < .12;
    const float Drop = bTap && !bReduced ? Model::KeycapScale : 0.f;
    const FVector2D Centre(Card.retryGlyphRight.x + MovedX - Width * .5f, Chip.centre.y + Drop);
    const auto Line = [&](TArray<FVector2D> Vertices, FLinearColor Color, float Size)
    {
        for (auto& Vertex : Vertices) Vertex = Vertex * PointToSlate;
        FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Vertices, ESlateDrawEffect::None,
            Color, true, Size * float(PointToSlate.Y));
    };

    const FVector2D Half(Width * .5, Band * .5);

    const auto Rim = WithAlpha(Ink, GlyphAlpha * (bTap ? 1.f : .85f));
    if (bKeyboard)
    {
        if (bTap) Draw(Centre - Half, FVector2D(Width, Band), White, WithAlpha(Ink, GlyphAlpha));
        else Line({Centre - Half, Centre + FVector2D(Half.X, -Half.Y), Centre + Half, Centre + FVector2D(-Half.X, Half.Y),
            Centre - Half}, Rim, Model::KeycapScale);
    }
    else
    {
        if (bTap)
        {
            static const FSlateRoundedBoxBrush Circle(FLinearColor::White);
            Draw(Centre - Half, FVector2D(Width, Band), &Circle, WithAlpha(Ink, GlyphAlpha));
        }
        else
        {
            TArray<FVector2D> RimVertices;
            constexpr int32 Segments = 32;
            RimVertices.Reserve(Segments + 1);
            for (int32 I = 0; I <= Segments; ++I)
            {
                const float Angle = UE_TWO_PI * I / Segments;
                RimVertices.Add(Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Half.X);
            }
            Line(MoveTemp(RimVertices), Rim, Model::KeycapScale);
        }
    }
    ++Layer;
    const auto MarkColor = WithAlpha(bTap ? Paper : Ink, GlyphAlpha);
    if (bCross)
    {
        const float H = 5.f * Model::KeycapScale;
        Line({Centre - FVector2D(H, H), Centre + FVector2D(H, H)}, MarkColor, 1.1f * Model::KeycapScale);
        Line({Centre - FVector2D(H, -H), Centre + FVector2D(H, -H)}, MarkColor, 1.1f * Model::KeycapScale);
    }
    else
    {
        FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(Extent,
            FSlateLayoutTransform(Centre * PointToSlate - Extent * .5)), Mark, Face, ESlateDrawEffect::None, MarkColor);
    }
    return Layer;
}

#if WITH_DEV_AUTOMATION_TESTS
SFrontRoomsCaughtHandheld::FRetryCurtainProof SFrontRoomsCaughtHandheld::RetryCurtainForTest(const SWidget& Curtain)
{
    return static_cast<const SFrontRoomsCaughtExitCurtain&>(Curtain).Proof();
}

UObject* SFrontRoomsCaughtHandheld::FrozenResourceForTest() const
{
    const auto Camera = FrozenSceneBrush.Get(nullptr);
    return Camera ? Camera->GetResourceObject() : nullptr;
}

TOptional<FVector2D> SFrontRoomsCaughtHandheld::RetryPositionForTest() const
{
    const auto& Geometry = GetCachedGeometry();
    const auto Layout = LayoutFor(Geometry);
    if (!Layout) return {};
    return FVector2D(Geometry.LocalToAbsolute(Vec(Layout->Card.retry.centre) * Layout->PointsToSlate));
}
#endif
