#include "FrontRoomsCaughtTv.h"

#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsCaughtFrost.h"
#include "FrontRoomsCaughtTvMaterial.h"
#include "FrontRoomsCaughtTvStage.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsTouchDisplay.h"

#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Slate/WidgetRenderer.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/SLeafWidget.h"

namespace
{
    namespace Tv = frontrooms::migration::caughtTv;
    using Channel = Tv::back::Channel;
    using FLinear = FLinearColor;

    TAutoConsoleVariable<int32> CVarTv(TEXT("FrontRooms.Caught.Tv"), 1,
        TEXT("What a catch shows on desktop. 1: the old television. 0: the paper card."));

#if !UE_BUILD_SHIPPING
    TAutoConsoleVariable<float> CVarHold(TEXT("FrontRooms.Caught.TvHold"), 0.f,
        TEXT("Holds the caught television at this second of the catch, or of the way back. 0: it runs."), ECVF_Cheat);
#endif

    // Over the card (60), under a paper that is being read (180).
    constexpr int32 ScreenOrder = 61;

    // The phone needs about .4 s to sink. A frame that was asked for and does not come in this time never will.
    constexpr float PhoneSeconds = .45f, FrameSeconds = 1.f;
    // The clock's longest step: a slow frame holds the picture, it never jumps it.
    constexpr float LongestStep = .05f;
    // The wide frame: its lines, how many frames its new edges take to clear, and by when they must have.
    constexpr int32 WideLines = 1440, WideFrames = 10, WideFramesLeast = 3;
    constexpr float WideSeconds = .34f;
    // The mouse asks for its arrow once it has moved this share of the frame's height, but not in the first moments: the hand still turns.
    constexpr float ArrowTravel = .015f;
    constexpr double RetryDelay = .6;

    constexpr TCHAR ChannelFolder[] = TEXT("/Game/FrontRooms/UnityImported/Textures/UI/CaughtTv/");
    constexpr TCHAR ChangeSound[] = TEXT("event:/Screen/ChannelChange");

    FString ChannelPath(const FString& Name) { return FString(ChannelFolder) + Name + TEXT(".") + Name; }

    FString SaleName(FString Language)
    {
        Language.ReplaceCharInline(TEXT('-'), TEXT('_'));
        return TEXT("sale_") + Language;
    }

    // The digits as an old set draws them: five by seven blocks.
    TConstArrayView<uint8> Digit(int32 Value)
    {
        static constexpr uint8 One[]{4, 12, 4, 4, 4, 4, 14}, Four[]{2, 6, 10, 18, 31, 2, 2}, Six[]{6, 8, 16, 30, 17, 17, 14},
            Nought[]{14, 17, 19, 21, 25, 17, 14};
        return Value == 1 ? MakeArrayView(One) : Value == 4 ? MakeArrayView(Four) : Value == 6 ? MakeArrayView(Six) : MakeArrayView(Nought);
    }
}

// The game's camera drawn wider. The projection alone: nothing of the game ever reads another field, and the way round it is the renderer's.
class UFrontRoomsCaughtTv::FWideView final : public FWorldSceneViewExtension
{
public:
    FWideView(const FAutoRegister& Register, UWorld* InWorld, float InWider) : FWorldSceneViewExtension(Register, InWorld), Wider(InWider) {}

    // A paused world keeps its last frame's matrices, and a wider one would smear against them.
    void SetupViewFamily(FSceneViewFamily& Family) override { Family.bWorldIsPaused = false; }

    void SetupViewProjectionMatrix(FSceneViewProjectionData& Data) override
    {
        Data.ProjectionMatrix.M[0][0] /= Wider;
        Data.ProjectionMatrix.M[1][1] /= Wider;
    }

protected:
    bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override
    {
        return Context.Viewport && FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context);
    }

private:
    const float Wider;
};

// On the way back: every key, button and move of the mouse is kept from the game, whose next run is not the player's yet. Any press hurries.
class UFrontRoomsCaughtTv::FHush final : public IInputProcessor
{
public:
    bool TakePress()
    {
        const bool bWas = bPressed;
        bPressed = false;
        return bWas;
    }

    // What is still down when the run is the player's: a hand already on its way.
    TArray<FKey> Held;

    void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

    bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        if (!Event.IsRepeat())
        {
            bPressed = true;
            Held.AddUnique(Event.GetKey());
        }
        return true;
    }

    bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        Held.Remove(Event.GetKey());
        return true;
    }

    bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent&) override { return true; }
    bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent&) override { return true; }
    bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { return bPressed = true; }
    bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent&) override { return true; }
    bool HandleMouseButtonDoubleClickEvent(FSlateApplication&, const FPointerEvent&) override { return bPressed = true; }
    bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent&, const FPointerEvent*) override { return true; }
    const TCHAR* GetDebugName() const override { return TEXT("Caught television"); }

private:
    bool bPressed = false;
};

// The whole screen: the picture, and the words beside the set or under it.
class UFrontRoomsCaughtTv::SScreen final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SScreen) {}
        SLATE_ARGUMENT(UMaterialInstanceDynamic*, Material)
        SLATE_ARGUMENT(TSharedPtr<FFrontRoomsCaughtTvWords>, Words)
        SLATE_EVENT(FSimpleDelegate, OnRetry)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Picture.DrawAs = ESlateBrushDrawType::Image;
        Picture.SetResourceObject(Args._Material);
        Words = Args._Words;
        Retry = Args._OnRetry;
        ForceVolatile(true);
    }

    TOptional<FBox2D> Button;               // TRY AGAIN, of the screen, 0 to 1
    bool bArrow = false;

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer,
        const FWidgetStyle&, bool) const override
    {
        FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(), &Picture);
        if (!Words || Words->AreOnGlass() || Words->Sheet().X <= 0) return Layer;
        const FGeometry Page = Geometry.MakeChild(FVector2f(Words->Sheet()), FSlateLayoutTransform(Geometry.GetLocalSize().X / Words->Sheet().X));
        return Words->Paint(Page, Elements, Layer + 1);
    }

    FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        const FVector2D At = FVector2D(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) / FVector2D(Geometry.GetLocalSize());
        if (Event.GetEffectingButton() == EKeys::LeftMouseButton && Button && Button->IsInside(At)) Retry.ExecuteIfBound();
        return FReply::Handled();
    }

    FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override { return OnMouseButtonDown(Geometry, Event); }
    FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
    FReply OnMouseMove(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }

    FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override
    {
        return FCursorReply::Cursor(bArrow ? EMouseCursor::Default : EMouseCursor::None);
    }

protected:
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

private:
    FSlateBrush Picture;
    TSharedPtr<FFrontRoomsCaughtTvWords> Words;
    FSimpleDelegate Retry;
};

// What lies on the glass itself, drawn onto a target of its own: the desk monitor's words, or a channel's number.
class UFrontRoomsCaughtTv::SSheet final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SSheet) {}
        SLATE_ARGUMENT(TSharedPtr<FFrontRoomsCaughtTvWords>, Words)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Words = Args._Words;
        ForceVolatile(true);
    }

    int32 Number = INDEX_NONE;

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer,
        const FWidgetStyle&, bool) const override
    {
        if (Number < 0) return Words ? Words->Paint(Geometry, Elements, Layer) : Layer;

        // The number at the top right of the glass: blocks of four on a sheet 640 wide.
        constexpr int32 Block = 4, Right = 515, Top = 32;
        const float Scale = Geometry.GetLocalSize().X / 640.f;
        const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        const FLinear Lit(.92f, .92f, .92f, 1.f);
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const auto Rows = Digit(Index == 0 ? Number / 10 : Number % 10);
            for (int32 Y = 0; Y < 7; ++Y)
                for (int32 X = 0; X < 5; ++X)
                    if (Rows[Y] >> (4 - X) & 1)
                        FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(Block * Scale, Block * Scale),
                            FSlateLayoutTransform(FVector2f(Right - (2 - Index) * 6 * Block + Block + X * Block, Top + Y * Block) * Scale)),
                            White, ESlateDrawEffect::None, Lit);
        }
        return Layer;
    }

protected:
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

private:
    TSharedPtr<FFrontRoomsCaughtTvWords> Words;
};

// ---------------------------------------------------------------- before the catch

UFrontRoomsCaughtTv* UFrontRoomsCaughtTv::Get(const UWorld* World)
{
    auto* Game = World ? World->GetGameInstance() : nullptr;
    return Game ? Game->GetSubsystem<UFrontRoomsCaughtTv>() : nullptr;
}

void UFrontRoomsCaughtTv::Prepare(const UWorld* World)
{
    auto* Self = Get(World);
    if (!Self || !FApp::CanEverRender() || FrontRoomsTouchDisplay::WantsTouchControls() || CVarTv.GetValueOnGameThread() == 0) return;
    if (Self->Loading && Self->Loading->IsActive()) return;
    TArray<FSoftObjectPath> Assets = FFrontRoomsCaughtTvStage::Assets();
    Assets.Add(FSoftObjectPath(FrontRoomsCaughtTvMaterial::Path()));
    for (const FString& Name : {FString(TEXT("office")), FString(TEXT("ident")), SaleName(FrontRoomsPhoneText::Language())})
        Assets.Add(FSoftObjectPath(ChannelPath(Name)));
    Self->Loading = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Assets), FStreamableDelegate(),
        FStreamableManager::DefaultAsyncLoadPriority - 10);
}

void UFrontRoomsCaughtTv::PlaceIs(const UWorld* World, Tv::Set Set)
{
    if (auto* Self = Get(World)) Self->Place = Set;
}

void UFrontRoomsCaughtTv::HandOver(const UWorld* World, float Tube, TConstArrayView<FVector4f> Snow)
{
    auto* Self = Get(World);
    if (!Self || Self->IsOn()) return;
    Self->Before = {FMath::Clamp(Tube, 0.f, 1.f), Snow.Num() == UE_ARRAY_COUNT(FrontRoomsCaughtTvMaterial::Snow)};
    Self->BeforeSnow.Reset();
    if (Self->Before.snowing) Self->BeforeSnow.Append(Snow.GetData(), Snow.Num());
}

// ---------------------------------------------------------------- the catch

bool UFrontRoomsCaughtTv::Take(APlayerController& InPlayer, FCatch&& Catch)
{
    auto* View = GetGameInstance()->GetGameViewportClient();
    if (IsOn() || CVarTv.GetValueOnGameThread() == 0 || FrontRoomsTouchDisplay::WantsTouchControls() || !FApp::CanEverRender() ||
        !FSlateApplication::IsInitialized() || !View || !View->Viewport || View->GetWorld() != InPlayer.GetWorld())
        return false;

    // What PlaceIs and HandOver have said stays.
    Now = MoveTemp(Catch);
    Plan = Tv::PlanFor(Place.Get(Tv::Set::Cart));
    Client = View;
    World = InPlayer.GetWorld();
    Player = &InPlayer;
    CaughtAt = FPlatformTime::Seconds();
    MouseAt = FSlateApplication::Get().GetCursorPos();
    bStill = FrontRoomsTouchDisplay::PrefersReducedMotion();
    bSteady = FrontRoomsProceduralLighting::GetReduceFlashing();
    const auto* Mode = InPlayer.GetWorld()->GetAuthGameMode<AFrontRoomsProceduralPreviewMode>();
    const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
    const auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
    bSteady |= Phone && Phone->WantsReducedScreenEffects();
    Step = EStep::Live;
    // A raised phone sinks first: in the copy it would stop half way. Without one the world stands from this very frame.
    if (!Phone || Phone->GetLift() <= 0.f) InPlayer.SetPause(true);
    Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UFrontRoomsCaughtTv::Tick));
    return true;
}

bool UFrontRoomsCaughtTv::Tick(float Seconds)
{
    Seconds = FMath::Clamp(Seconds, 0.f, LongestStep);
#if !UE_BUILD_SHIPPING
    if (const float Hold = CVarHold.GetValueOnGameThread(); Hold > 0.f && (Step == EStep::Set || Step == EStep::Back))
        Seconds = FMath::Min(Seconds, FMath::Max(0.f, Hold - (Step == EStep::Back ? Back : Since)));
#endif
    Advance(Seconds);
    return IsOn();
}

void UFrontRoomsCaughtTv::Advance(float Seconds)
{
    auto* View = Client.Get();
    if (!View || !View->Viewport) return Release();
    // The level went without us: what stood over it goes too.
    if (Step != EStep::Back && View->GetWorld() != World.Get()) return Release();

    switch (Step)
    {
        case EStep::Live:
        {
            Waited += Seconds;
            const auto* Mode = World->GetAuthGameMode<AFrontRoomsProceduralPreviewMode>();
            const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
            const auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            if (Phone && Phone->GetLift() > 0.f && Waited < PhoneSeconds) return;
            if (Player.IsValid()) Player->SetPause(true);
            if (!Build(View->Viewport->GetSizeXY())) return Fail(TEXT("a part of the set is missing"));
            Kept = FFrontRoomsCaughtFrost::ArmLive(*View, *World, Frame, false);
            if (!Kept) return Fail(TEXT("the frame cannot be copied"));
            Waited = 0.f;
            Step = EStep::Copy;
            return;
        }
        case EStep::Copy:
        {
            if (Kept->FramesTaken() < 1)
            {
                Waited += Seconds;
                if (Waited > FrameSeconds) Fail(TEXT("the game drew no frame to copy"));
                return;
            }
            Kept->Cancel();
            if (!FeedWide(*World)) return Fail(TEXT("the wide frame cannot be taken"));
            Material->SetTextureParameterValue(FrontRoomsCaughtTvMaterial::Copy, Kept->Picture());
            Show(0.f, 0.f, 0.f);
            View->AddViewportWidgetContent(Screen.ToSharedRef(), ScreenOrder);
            Waited = 0.f;
            Step = EStep::Set;
            return;
        }
        case EStep::Set: return RunSet(Seconds);
        case EStep::Back: return RunBack(Seconds);
        default: return;
    }
}

bool UFrontRoomsCaughtTv::Build(FIntPoint Size)
{
    const double From = FPlatformTime::Seconds();
    if (Size.X <= 0 || Size.Y <= 0) return false;
    if (Loading && Loading->IsLoadingInProgress()) Loading->WaitUntilComplete();
    auto* Parent = FrontRoomsCaughtTvMaterial::Load();
    if (!Parent) return false;
    Frame = Size;
    Film = MakeShareable(FFrontRoomsCaughtTvStage::Build(Plan, Frame).Release());
    if (!Film) return false;
    Material.Reset(UMaterialInstanceDynamic::Create(Parent, GetTransientPackage()));
    Now.Facts.Key = Now.Key ? Now.Key() : FString();
    Words = MakeShared<FFrontRoomsCaughtTvWords>();
    Words->Lay(Plan, Now.Facts, Frame);
    Sheet = SNew(SSheet).Words(Words);
    Screen = SNew(SScreen).Tag(TEXT("FrontRooms.Caught.Television")).Material(Material.Get()).Words(Words)
        .OnRetry(FSimpleDelegate::CreateUObject(this, &UFrontRoomsCaughtTv::TryAgain));
    Painter = new FWidgetRenderer(false, true);
    HeldAspect = Film->Aspect();
    HeldFirst = Tv::First(Plan, HeldAspect);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms caught television: set %d, %d x %d, built in %.0f ms"), int32(Plan.set), Frame.X, Frame.Y,
        (FPlatformTime::Seconds() - From) * 1000.);
    return true;
}

// The window changed: a target and a framing for the new shape, and the words laid out again. The picture on the glass stays the catch's.
bool UFrontRoomsCaughtTv::Reshape()
{
    const FIntPoint Size = Client->Viewport->GetSizeXY();
    if (Size == Frame || Size.X <= 0 || Size.Y <= 0) return true;
    if (!Film->Resize(Size)) return false;
    Frame = Size;
    Words->Lay(Plan, Now.Facts, Frame);
    return true;
}

bool UFrontRoomsCaughtTv::FeedWide(UWorld& Run)
{
    const int32 Lines = FMath::Min(Frame.Y, WideLines);
    Wide = FFrontRoomsCaughtFrost::ArmLive(*Client, Run, FIntPoint(FMath::RoundToInt(double(Frame.X) * Lines / Frame.Y), Lines), true);
    if (!Wide) return false;
    // The black and white look is on the copy; the set shows the place without it.
    if (auto* Look = Run.GetSubsystem<UFrontRoomsWarnLookSubsystem>()) Look->Hide();
    Widener = FSceneViewExtensions::NewExtension<FWideView>(&Run, Tv::WideTangent(Plan, Film->Aspect(), 1.f));
    return true;
}

// The last wide frame stays; the game's camera has its own field again.
void UFrontRoomsCaughtTv::HoldWide()
{
    Widener.Reset();
    if (Wide) Wide->Cancel();
}

void UFrontRoomsCaughtTv::DrawWorld(bool bOn)
{
    if (auto* View = Client.Get()) View->bDisableWorldRendering = !bOn;
}

void UFrontRoomsCaughtTv::RunSet(float Seconds)
{
    if (!Reshape()) return Fail(TEXT("no target for the window's new size"));
    Since += Seconds;
    if (Widener)
    {
        const int32 Taken = Wide->FramesTaken();
        if (Taken < WideFramesLeast)
        {
            Since = FMath::Min(Since, Tv::MixAt);
            Waited += Seconds;
            if (Waited > FrameSeconds) return Fail(TEXT("the game drew no wide frame"));
        }
        else if (Taken >= WideFrames || Since >= WideSeconds)
        {
            HoldWide();
            DrawWorld(false);
        }
    }

    const FString Key = Now.Key ? Now.Key() : Now.Facts.Key;
    if (Key != Now.Facts.Key)
    {
        Now.Facts.Key = Key;
        Words->Lay(Plan, Now.Facts, Frame);
    }
    Words->Deal(Since - Tv::words::StartOf(Plan, bStill), bStill);

    const float Clock = bStill ? Tv::Settled : Since;
    const Tv::Tube Look = Tv::TubeAt(Plan, Clock, Before, bSteady);
    const Tv::Framing Framing = Tv::FramingAt(Plan, Film->Aspect(), Since, bStill);
    Film->Shoot(Framing, Tv::LightsAt(Plan, Film->Aspect(), Framing.size, Look.grey), Seconds);
    if (Words->AreOnGlass()) PaintSheet(INDEX_NONE);
    Dress(Look, Clock);
    const float Mix = Tv::MixOf(Since, bStill);
    Show(Mix, 0.f, Since);
    if (Mix >= 1.f && Kept)
    {
        Material->SetTextureParameterValue(FrontRoomsCaughtTvMaterial::Copy, Wide->Picture());
        Kept.Reset();
    }
    PlaceButton(Look.swell);
    PointArrow();
}

// ---------------------------------------------------------------- TRY AGAIN

void UFrontRoomsCaughtTv::TryAgain()
{
    if (!IsOn() || Step == EStep::Back || Step == EStep::Left) return;
    // From the first word on there is a way back to see; before it, and with reduced motion, the restart as ever, at once.
    const bool bWay = Step == EStep::Set && !Widener && !bStill && Since >= Plan.wordsAt;
    if (bWay)
    {
        const TCHAR* const Fixed[]{TEXT("office"), nullptr, TEXT("ident")};
        const FString Sale = SaleName(FrontRoomsPhoneText::Language());
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Channels); ++Index)
            Channels[Index].Reset(LoadObject<UTexture>(nullptr, *ChannelPath(Fixed[Index] ? FString(Fixed[Index]) : Sale), nullptr, LOAD_NoWarn));
        if (!Channels[1]) Channels[1].Reset(LoadObject<UTexture>(nullptr, *ChannelPath(TEXT("sale_en")), nullptr, LOAD_NoWarn));
        if (Channels[0] && Channels[1] && Channels[2]) return BeginBack();
    }
    HoldWide();
    if (Screen) Screen->Button.Reset();
    Step = EStep::Left;
    Restart();
}

void UFrontRoomsCaughtTv::Restart()
{
    bAsked = true;
    AskedAt = FPlatformTime::Seconds();
    DrawWorld(true);
    const auto Ask = MoveTemp(Now.Restart);
    Ask.ExecuteIfBound();
}

void UFrontRoomsCaughtTv::BeginBack()
{
    Step = EStep::Back;
    Back = Spent = Arrived = 0.f;
    Room = FadeFrom = -1.f;
    Glow = 1.f;
    ArrivedFrames = 0;
    Heard = Channel::Catch;
    Screen->Button.Reset();
    Screen->bArrow = false;
    Hush = MakeShared<FHush>();
    if (Player.IsValid() && Player->PlayerInput)
        for (const FInputAxisKeyMapping& Mapping : Player->PlayerInput->AxisMappings)
            if (Mapping.Key.IsDigital() && Player->PlayerInput->IsPressed(Mapping.Key)) Hush->Held.AddUnique(Mapping.Key);
    FSlateApplication::Get().RegisterInputPreProcessor(Hush);
}

// The world of the next run, once its player looks into it.
UWorld* UFrontRoomsCaughtTv::NextRun() const
{
    auto* Run = bAsked ? Client->GetWorld() : nullptr;
    if (!Run || Run == World.Get()) return nullptr;
    const auto* Mode = Run->GetAuthGameMode<AFrontRoomsCampaignMode>();
    const auto* Next = Run->GetFirstPlayerController();
    const APawn* Pawn = Next ? Next->GetPawn().Get() : nullptr;
    return Mode && !Mode->IsAtTitle() && Mode->GetRuntimeWorld() && Pawn && Next->GetViewTarget() == Pawn ? Run : nullptr;
}

void UFrontRoomsCaughtTv::RunBack(float Seconds)
{
    if (!Reshape()) return End();
    if (Hush->TakePress()) bHurried = true;
    Back += Seconds * (bHurried && Room >= 0.f ? Tv::back::Hurry : 1.f);
    if (bHurried && !bAsked) Back = FMath::Max(Back, Tv::back::AskAt);

    // The restart, under the ident: a still card by nature, so nobody sees the level load.
    if (!bAsked && Back >= Tv::back::AskAt) Restart();
    UWorld* Run = NextRun();
    if (bAsked && !Run && FPlatformTime::Seconds() - AskedAt > Tv::back::Patience)
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms caught television: no new run %.0f s after TRY AGAIN."), Tv::back::Patience);
        return End();
    }
    if (Run)
    {
        Spent += Seconds;
        if (Spent > Tv::back::Longest)
        {
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms caught television: the way back took over %.0f s."), Tv::back::Longest);
            return End();
        }
        if (Room < 0.f)
        {
            // A new run's first frames are its slowest; then its room is on once its camera has drawn it wide.
            ++ArrivedFrames;
            Arrived += Seconds;
            if (Widener)
            {
                if (Wide->FramesTaken() >= WideFramesLeast) Room = Back;
            }
            else if (ArrivedFrames >= Tv::back::SettleFrames && (Arrived >= Tv::back::Settle || bHurried) && !FeedWide(*Run)) return End();
        }
    }

    const FLook Shown = Tv::back::LookAt(Back, Room, bSteady);
    if (Shown.shown != Heard && Shown.shown != Channel::Ident)
    {
        FrontRoomsAudioBridge::FEventInfo Info;
        if (FrontRoomsAudioBridge::InspectEvent(ChangeSound, Info)) FrontRoomsAudioBridge::EmitEvent(Client->GetWorld(), ChangeSound);
    }
    Heard = Shown.shown;

    const float Push = Tv::back::PushOf(Back, Room);
    float Seen = 1.f;
    if (Push >= 1.f)
    {
        // The same camera at its own field again: its picture and ours are one, and ours gives way to it.
        if (FadeFrom < 0.f)
        {
            FadeFrom = Back;
            HoldWide();
        }
        Seen = 1.f - Tv::Smoother((Back - FadeFrom) / Tv::back::Over);
        if (Seen <= 0.f) return End();
    }

    if (!Words->AreOnGlass()) Words->Undeal(Back);
    Glow = FMath::Lerp(Glow, Tv::back::Glows[int32(Shown.shown)], 1.f - FMath::Exp(-Seconds / .05f));
    const float Held = Tv::back::HeldAt(Since, Back);
    const Tv::Framing Framing = Tv::back::FramingAt(Plan, Film->Aspect(), Held, Push, bStill);
    const Tv::Tube Look = Tv::back::TubeAt(Plan, Held, Push, Shown, bSteady);
    Film->Shoot(Framing, Tv::LightsAt(Plan, Film->Aspect(), Framing.size, Look.grey, Glow), Seconds);
    if (Shown.shown != Channel::Catch) PaintSheet(Tv::back::NumberOf(Shown.shown));
    DressBack(Look, Shown, Held);
    Show(1.f, Look.colour, Back, Seen);
}

UTexture* UFrontRoomsCaughtTv::ChannelPicture(Channel Shown) const
{
    switch (Shown)
    {
        case Channel::Office: return Channels[0].Get();
        case Channel::Sale: return Channels[1].Get();
        case Channel::Ident: return Channels[2].Get();
        default: return Wide ? Wide->Picture() : nullptr;
    }
}

// ---------------------------------------------------------------- the picture's numbers

void UFrontRoomsCaughtTv::SetVector(FName Name, float X, float Y, float Z, float W)
{
    Material->SetVectorParameterValue(Name, FLinear(X, Y, Z, W));
}

// The tube at the catch. Clock: the director's, or past every cue with reduced motion.
void UFrontRoomsCaughtTv::Dress(const Tv::Tube& Look, float Clock)
{
    namespace M = FrontRoomsCaughtTvMaterial;
    const auto* Out = Film->Picture();
    const float Spare = Tv::Spare(Plan, HeldAspect), Aspect = Plan.FaceAspect(), Ease = Look.worn;
    SetVector(M::GlassA, Look.swell, Plan.sagX, Plan.sagY, HeldFirst);
    SetVector(M::GlassB, Plan.halfW, Plan.halfH, HeldAspect, 0.f);
    SetVector(M::GlassC, Plan.greyLevel * Look.grey, Plan.falloffLevel * Look.falloff, Plan.reflectionLevel * Look.reflection, Look.signal);
    SetVector(M::GlassD, bSteady ? 0.f : Plan.snowLevel, Plan.snow.Read(Clock), 1.f - Plan.stripes.Read(Clock), Plan.lost);
    SetVector(M::GlassE, Plan.corner, Plan.bow, Plan.margin, Plan.rimLevel * Look.edge);
    SetVector(M::GlassF, Out->SizeX, Out->SizeY, Plan.humLevel * Look.hum, Look.edge);
    SetVector(M::GlassG, Aspect / HeldAspect / Spare, 1.f / Spare, FMath::Max(0.f, FMath::Log2(Wide->Picture()->SizeY / Spare / 48.f)),
        Words->AreOnGlass() ? 1.f : 0.f);

    // The old set's faults: the warning's own when it had begun them, else the same ones, eased in, for the frame before the catch had none.
    TStaticArray<FVector4f, UE_ARRAY_COUNT(M::Snow)> Faults(InPlace, FVector4f(0.f, 0.f, 0.f, 0.f));
    if (Before.snowing)
        for (int32 Index = 0; Index < Faults.Num(); ++Index) Faults[Index] = BeforeSnow[Index];
    else
    {
        Faults[0] = FVector4f(1.f, Plan.snowLevel * Ease, .08f * Ease, 0.f);
        Faults[2] = FVector4f(0.f, .15f, 0.f, 0.f);
        Faults[3] = FVector4f(0.f, 0.f, 0.f, .20f);
        Faults[4] = FVector4f(Out->SizeY * .5f, 1.5f, 0.f, 0.f);
        Faults[5] = FVector4f(.010f * Ease, 6.f, .007f * Ease, 0.f);
        Faults[6] = FVector4f(.35f, .85f, .6f, .0064f);
    }
    if (bSteady) Faults[0].Y = Faults[1].Y = Faults[2].X = Faults[5].X = Faults[5].Z = 0.f;
    Faults[0].W = FMath::Fmod(Faults[0].W + Since, 600.f);
    for (int32 Index = 0; Index < Faults.Num(); ++Index)
        SetVector(M::Snow[Index], Faults[Index].X, Faults[Index].Y, Faults[Index].Z, Faults[Index].W);
    SetVector(M::BackA, -1.f, 1.f, 1.f, 1.f);
    SetVector(M::BackB, 0.f, 0.f, 0.f, 0.f);
    SetVector(M::BackC, 1.f, 1.f, 0.f, 0.f);
    Material->SetTextureParameterValue(M::Picture, Wide->Picture());
    if (Ink) Material->SetTextureParameterValue(M::Words, Ink.Get());
}

// The way back: the wide frames lie on the glass by their middle, a channel's picture whole.
void UFrontRoomsCaughtTv::DressBack(const Tv::Tube& Look, const FLook& Shown, float Held)
{
    namespace M = FrontRoomsCaughtTvMaterial;
    const auto* Out = Film->Picture();
    const float Aspect = Film->Aspect(), Spare = Tv::Spare(Plan, Aspect);
    const FVector2f Middle(Plan.FaceAspect() / Aspect / Spare, 1.f / Spare), Whole(1.f, 1.f);
    const auto IsWide = [](Channel Of) { return Of == Channel::Catch || Of == Channel::Room; };
    const bool bNowWide = IsWide(Shown.shown), bOldWide = IsWide(Shown.before);
    const bool bOldSunk = Shown.before == Channel::Catch;       // the catch's picture had sunk by the time of the press
    const float Sunk = bOldSunk ? FMath::Lerp(1.f, Plan.signalEnd, Plan.signal.Read(Held)) : 1.f;
    const FVector2f NowShare = bNowWide ? Middle : Whole, OldShare = bOldWide ? Middle : Whole;
    UTexture* Picture = ChannelPicture(Shown.shown);
    UTexture* Old = ChannelPicture(Shown.before);
    const float Lines = Picture ? Picture->GetSurfaceHeight() * NowShare.Y : 48.f, Worn = bSteady ? 0.f : Look.worn;
    SetVector(M::GlassA, Look.swell, Plan.sagX, Plan.sagY, Tv::First(Plan, Aspect));
    SetVector(M::GlassB, Plan.halfW, Plan.halfH, Aspect, 0.f);
    SetVector(M::GlassC, Plan.greyLevel * Look.grey, Plan.falloffLevel * Look.falloff, Plan.reflectionLevel * Look.reflection, Look.signal);
    SetVector(M::GlassD, Plan.snowLevel * Worn, 1.f, 0.f, Plan.lost);
    SetVector(M::GlassE, Plan.corner, Plan.bow, Plan.margin, Plan.rimLevel);
    SetVector(M::GlassF, Out->SizeX, Out->SizeY, Plan.humLevel * Worn, 1.f);
    SetVector(M::GlassG, NowShare.X, NowShare.Y, FMath::Max(0.f, FMath::Log2(Lines / 48.f)),
        Shown.shown == Channel::Catch ? (Words->AreOnGlass() ? 1.f : 0.f) : Shown.number);
    SetVector(M::Snow[0], 1.f, Plan.snowLevel * Worn, .08f * Look.worn, FMath::Fmod(Back + 300.f, 600.f));
    SetVector(M::Snow[1], 0.f, 0.f, 0.f, 0.f);
    SetVector(M::Snow[2], 0.f, .15f * Look.worn, 0.f, 0.f);
    SetVector(M::Snow[3], 0.f, 0.f, 0.f, .20f * Look.worn);
    SetVector(M::Snow[4], Out->SizeY * .5f, 1.5f, 0.f, 0.f);
    SetVector(M::Snow[5], 0.f, 6.f, .007f * Worn, 0.f);
    SetVector(M::Snow[6], .35f, .85f, .6f, .0064f);
    SetVector(M::BackA, Shown.change, Tv::back::Gains[int32(Shown.shown)], Tv::back::Gains[int32(Shown.before)],
        Shown.change < 0.f && bOldSunk && bNowWide ? 1.f : Sunk);
    SetVector(M::BackB, Look.colour, 0.f, int32(Shown.shown) * 31.f + 5.f, Shown.roll);
    SetVector(M::BackC, OldShare.X, OldShare.Y, 0.f, 0.f);
    if (Picture) Material->SetTextureParameterValue(M::Picture, Picture);
    if (Old) Material->SetTextureParameterValue(M::Before, Old);
    if (Ink) Material->SetTextureParameterValue(M::Words, Ink.Get());
}

// The camera the film was just shot with, and how the screen shows it.
void UFrontRoomsCaughtTv::Show(float Mix, float Colour, float Clock, float Seen)
{
    namespace M = FrontRoomsCaughtTvMaterial;
    const auto& Eye = Film->View();
    const float Tilt = FMath::DegreesToRadians(Plan.tiltDegrees);
    SetVector(M::Eye, Eye.Eye.X, Eye.Eye.Y, Eye.Eye.Z, Frame.X);
    SetVector(M::RayX, Eye.Right.X, Eye.Right.Y, Eye.Right.Z, Frame.Y);
    SetVector(M::RayY, Eye.Up.X, Eye.Up.Y, Eye.Up.Z, 0.f);
    SetVector(M::RayZ, Eye.Forward.X, Eye.Forward.Y, Eye.Forward.Z, 0.f);
    SetVector(M::Open, Plan.openX, Plan.openY, Plan.recess, Eye.FloorBelow);
    SetVector(M::Lean, FMath::Cos(Tilt), FMath::Sin(Tilt), 0.f, 0.f);
    SetVector(M::Screen, Mix, Colour, FMath::FloorToFloat(Clock * 30.f), 1.f);
    Material->SetScalarParameterValue(M::Seen, Seen);
    Material->SetTextureParameterValue(M::Stage, Film->Picture());
}

// The words, or a channel's number, onto the sheet that lies on the glass.
void UFrontRoomsCaughtTv::PaintSheet(int32 Number)
{
    const bool bSame = Sheet->Number == Number && Number >= 0 && Ink;
    if (bSame) return;
    Sheet->Number = Number;
    const FIntPoint Size = Words->AreOnGlass() ? Words->Sheet() : FIntPoint(1920, 1080);
    if (!Ink || Ink->SizeX != Size.X || Ink->SizeY != Size.Y)
        Ink.Reset(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
    if (Ink) Painter->DrawWidget(Ink.Get(), Sheet.ToSharedRef(), FVector2D(Size), 0.f);
}

void UFrontRoomsCaughtTv::PlaceButton(float Swell)
{
    Screen->Button.Reset();
    if (!Words->AreWhole()) return;
    const FBox2D Box = Words->RetryBox();
    const FVector2D Page(Words->Sheet());
    if (!Words->AreOnGlass())
    {
        Screen->Button = FBox2D(Box.Min / Page, Box.Max / Page);
        return;
    }
    // The glass is the middle 4:3 of its sheet.
    FBox2D On(ForceInit);
    for (const FVector2D& Corner : {Box.Min, FVector2D(Box.Max.X, Box.Min.Y), Box.Max, FVector2D(Box.Min.X, Box.Max.Y)})
        On += Film->OnScreen(FVector2D((Corner.X / Page.X * 2. - 1.) / .75, 1. - Corner.Y / Page.Y * 2.), Swell);
    Screen->Button = On;
}

// The arrow stands in the middle of the picture from the catch on: gone until there is something to click, or the player asks for it.
void UFrontRoomsCaughtTv::PointArrow()
{
    if (Screen->bArrow) return;
    const FVector2D At = FSlateApplication::Get().GetCursorPos();
    if (FPlatformTime::Seconds() - CaughtAt < RetryDelay) MouseAt = At;
    Screen->bArrow = Words->HaveStarted() || FVector2D::Distance(At, MouseAt) > Frame.Y * ArrowTravel;
}

// ---------------------------------------------------------------- after

// Something is missing or broke: the paper card for the rest of this catch.
void UFrontRoomsCaughtTv::Fail(const TCHAR* Why)
{
    UE_LOG(LogTemp, Warning, TEXT("FrontRooms caught television: %s. The paper card stands in."), Why);
    if (Player.IsValid()) Player->SetPause(true);
    const FSimpleDelegate Card = MoveTemp(Now.Card);
    Release();
    Card.ExecuteIfBound();
}

// The next run is the player's, with the keys already under their hand. Without one there is still a way on: the card.
void UFrontRoomsCaughtTv::End()
{
    const TArray<FKey> Held = Hush ? Hush->Held : TArray<FKey>();
    UWorld* Run = NextRun();
    auto* Next = Run ? Run->GetFirstPlayerController() : nullptr;
    auto* View = Client.Get();
    const bool bStuck = View && View->GetWorld() == World.Get();
    const FSimpleDelegate Card = MoveTemp(Now.Card);
    Release();
    if (bStuck) Card.ExecuteIfBound();
    if (!Next || !Next->PlayerInput || !View) return;
    for (const FKey& Key : Held)
        if (Next->PlayerInput->AxisMappings.ContainsByPredicate([&](const FInputAxisKeyMapping& Mapping) { return Mapping.Key == Key; }))
            Next->InputKey(FInputKeyEventArgs(View->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, IE_Pressed, FPlatformTime::Cycles64()));
}

void UFrontRoomsCaughtTv::Release()
{
    if (Step != EStep::Off) DrawWorld(true);
    Step = EStep::Off;
    if (Ticker.IsValid()) FTSTicker::RemoveTicker(Ticker);
    Ticker.Reset();
    if (Hush && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Hush);
    Hush.Reset();
    if (auto* View = Client.Get(); View && Screen) View->RemoveViewportWidgetContent(Screen.ToSharedRef());
    HoldWide();
    if (Kept) Kept->Cancel();
    Kept.Reset();
    Wide.Reset();
    Screen.Reset();
    Sheet.Reset();
    Words.Reset();
    Film.Reset();
    if (Painter) BeginCleanup(Painter);
    Painter = nullptr;
    Material.Reset();
    Ink.Reset();
    for (auto& Picture : Channels) Picture.Reset();
    Now = {};
    Before = {};
    BeforeSnow.Reset();
    Place.Reset();
    Waited = Since = 0.f;
    bAsked = bHurried = false;
    World.Reset();
    Player.Reset();
    Client.Reset();
}

void UFrontRoomsCaughtTv::Deinitialize()
{
    Release();
    Loading.Reset();
    Super::Deinitialize();
}

#if WITH_DEV_AUTOMATION_TESTS
UFrontRoomsCaughtTv::FProof UFrontRoomsCaughtTv::ReadForTest() const
{
    FProof Proof;
    Proof.bStands = Step == EStep::Set && Tv::MixOf(Since, bStill) >= 1.f;
    Proof.bGoesBack = Step == EStep::Back;
    Proof.bWordsWhole = Words && Words->AreWhole();
    Proof.bInputHeld = Hush.IsValid();
    Proof.Since = Since;
    Proof.Back = Back;
    Proof.Room = Room;
    Proof.TubeBefore = Before.tube;
    if (Screen) Proof.Retry = Screen->Button;
    Proof.Copy = Kept ? Kept->Picture() : nullptr;
    Proof.Wide = Wide ? Wide->Picture() : nullptr;
    Proof.Film = Film ? Film->Picture() : nullptr;
    return Proof;
}
#endif
