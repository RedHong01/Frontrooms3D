#include "FrontRoomsPhoneHintOverlaySubsystem.h"

#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopUseBinding.h"
#include "FrontRoomsKeyboardMovementBinding.h"
#include "FrontRoomsPhoneHintSlate.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsStoredPlanPresenter.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "Algo/AnyOf.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Widgets/SLeafWidget.h"

namespace Hints = frontrooms::migration::phone_hints;
namespace HintPaint = FrontRoomsPhoneHintSlate;
namespace TouchCues = frontrooms::migration::phone_touch_cues;

namespace
{
    constexpr TCHAR Section[] = TEXT("FrontRooms.Touch.Taught");
    constexpr TCHAR KeyboardPref[] = TEXT("PhoneKeys");
    constexpr TCHAR PadPref[] = TEXT("PhonePad");
    constexpr TCHAR BackKeyboardPref[] = TEXT("PhoneBackKeys");
    constexpr TCHAR BackPadPref[] = TEXT("PhoneBackPad");
    constexpr TCHAR MapLegendPref[] = TEXT("PhoneLegend");
    constexpr TCHAR TouchEdgePref[] = TEXT("PhoneEdge");
    constexpr TCHAR TouchAsidePref[] = TEXT("PhoneAside");
    constexpr TCHAR StickSlowPref[] = TEXT("Slow");
    constexpr TCHAR StickRunPref[] = TEXT("Run");
    constexpr int32 HintsLayer = 0; // Slate uses -1 as append; existing transcript and touch HUD use 31 and 32.

    Hints::Mask ReadMask(const TCHAR* Key)
    {
        int32 Value = 0;
        if (GConfig) GConfig->GetInt(Section, Key, Value, GGameUserSettingsIni);
        return static_cast<Hints::Mask>(Hints::Mask(Value) & Hints::AllBits);
    }

    FKey KeyboardUse(const APlayerController& Player)
    {
        const FKey Key = FrontRoomsDesktopUseBinding::Current(Player);
        return Key.IsValid() ? Key : FrontRoomsDesktopUseBinding::ProjectDefault();
    }

    FKey KeyboardBack(const APlayerController& Player)
    {
        using namespace FrontRoomsKeyboardMovementBinding;
        const auto Key = Current(Player, EDirection::Back);
        return Key.IsValid() ? Key : Default(EDirection::Back);
    }

    TArray<FKey, TInlineAllocator<3>> KeysFor(Hints::Hint Hint, Hints::Device Device, const APlayerController& Player)
    {
        using EHint = Hints::Hint;
        const bool bPad = Device == Hints::Device::Pad;
        switch (Hint)
        {
        case EHint::Phone: return {bPad ? EKeys::Gamepad_RightShoulder : EKeys::Tab};
        case EHint::Screens:
            if (bPad) return {EKeys::Gamepad_FaceButton_Top};
            return {EKeys::One, EKeys::Two, EKeys::Three};
        case EHint::Floor:
            if (bPad) return {EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right};
            return {EKeys::LeftBracket, EKeys::RightBracket};
        case EHint::Stamp: return {bPad ? EKeys::Gamepad_FaceButton_Left : EKeys::Q};
        case EHint::Place:
        case EHint::Open: return {bPad ? FrontRoomsDesktopPadBinding::Key(&Player, FrontRoomsDesktopPadBinding::EAction::Use) : KeyboardUse(Player)};
        case EHint::Back:
            if (bPad) return {FrontRoomsDesktopPadBinding::Key(&Player, FrontRoomsDesktopPadBinding::EAction::Back)};
            return {KeyboardUse(Player), KeyboardBack(Player)};
        case EHint::Page:
            if (bPad) return {EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down};
            return {EKeys::PageUp, EKeys::PageDown};
        case EHint::Zoom:
        case EHint::List:
            if (bPad) return {EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down};
            return {};
        default: return {};
        }
    }

    FString HintText(Hints::Hint Hint, bool bWords, FStringView Locale)
    {
        using EHint = Hints::Hint;
        // These stand beside the raised phone, so its own key puts it away.
        constexpr std::array<const TCHAR*, Hints::HintCount> Verbs{{
            TEXT("PUT AWAY"), TEXT("SCREENS"), TEXT("LEVEL"), TEXT("ZOOM"), TEXT("STAMP"), TEXT("PLACE"),
            TEXT(""), TEXT("{0}  OPEN"), TEXT("{0}  CHOOSE"), TEXT("BACK"), TEXT("PAGE")
        }};
        const TCHAR* Text = Verbs[std::size_t(Hint)];
        if (bWords)
        {
            if (Hint == EHint::Pointer) Text = TEXT("HOLD RIGHT CLICK  ·  POINTER");
            else if (Hint == EHint::Zoom) Text = TEXT("SCROLL  ·  ZOOM");
            else if (Hint == EHint::List) Text = TEXT("SCROLL  ·  CHOOSE");
        }
        FString Result = FrontRoomsPhoneText::Translate(Text, Locale);
        if (!bWords && (Hint == EHint::Open || Hint == EHint::List))
        {
            if (const int32 Value = Result.Find(TEXT("{0}")); Value != INDEX_NONE)
            {
                FString After = Result.Mid(Value + 3).TrimStartAndEnd();
                return After.IsEmpty() ? Result.Left(Value).TrimStartAndEnd() : MoveTemp(After);
            }
            Result.TrimStartAndEndInline();
        }
        return Result;
    }

    // Every key and button that raises the phone counts, also the pad's second one, which no hint names.
    Hints::Device PressedPhoneKey(const APlayerController& Player)
    {
        if (Player.WasInputKeyJustPressed(EKeys::Tab)) return Hints::Device::Keyboard;
        return Player.WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder) || Player.WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)
            ? Hints::Device::Pad : Hints::Device::None;
    }

    HintPaint::Layout::Rect CopyPixels(frontrooms::migration::phoneTouch::Rect Rect)
    {
        return {Rect.left, Rect.bottom, Rect.right, Rect.top};
    }
}

class SFrontRoomsPhoneHintOverlay final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFrontRoomsPhoneHintOverlay) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        SetVisibility(EVisibility::HitTestInvisible);
    }

    void Present(HintPaint::FView View, TArray<HintPaint::FRow, TInlineAllocator<3>> Rows)
    {
        Viewport = MoveTemp(View);
        DisplayRows = MoveTemp(Rows);
        Invalidate(EInvalidateWidgetReason::Paint);
    }

    void Fade(float Alpha)
    {
        for (auto& Row : DisplayRows) Row.Alpha = Alpha;
        Invalidate(EInvalidateWidgetReason::Paint);
    }

#if WITH_DEV_AUTOMATION_TESTS
    FString BackLineForTest(float& OutAlpha, FBox2D& OutPixels) const
    {
        if (!Viewport.bWayBack || DisplayRows.IsEmpty()) return {};
        const auto& Line = DisplayRows[0];
        const auto Painted = Painter.PaintedPixelsForTest();
        OutAlpha = Line.Alpha;
        OutPixels = FBox2D(FVector2D(Painted.left, Painted.bottom), FVector2D(Painted.right, Painted.top));
        FString Words = Line.Head;
        for (const auto& Cap : Line.Keys) Words += TEXT(" ") + Cap.Legend;
        return (Words + TEXT(" ") + Line.Verb).TrimStart();
    }
#endif

    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle&, bool) const override
    {
        return Painter.Paint(Geometry, Elements, Layer, Viewport, DisplayRows);
    }

private:
    HintPaint::FView Viewport;
    TArray<HintPaint::FRow, TInlineAllocator<3>> DisplayRows;
    HintPaint::FPainter Painter;
};

void UFrontRoomsPhoneHintOverlaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Saved = {ReadMask(KeyboardPref), ReadMask(PadPref)};
    Learning = FLearning(Saved);
    if (GConfig)
    {
        GConfig->GetBool(Section, TouchEdgePref, CachedTouchLearning.edge, GGameUserSettingsIni);
        GConfig->GetBool(Section, TouchAsidePref, CachedTouchLearning.aside, GGameUserSettingsIni);
        GConfig->GetBool(Section, StickSlowPref, CachedStickLearning.slow, GGameUserSettingsIni);
        GConfig->GetBool(Section, StickRunPref, CachedStickLearning.run, GGameUserSettingsIni);
        GConfig->GetInt(Section, BackKeyboardPref, CachedBackLearning.keyboard, GGameUserSettingsIni);
        GConfig->GetInt(Section, BackPadPref, CachedBackLearning.pad, GGameUserSettingsIni);
        GConfig->GetFloat(Section, MapLegendPref, CachedMapLegend, GGameUserSettingsIni);
    }
    TouchLearning = TouchCues::Learning(CachedTouchLearning);
    StickLearning = frontrooms::migration::stick_hints::Learning(CachedStickLearning);
    BackLearning = FBackLearning(CachedBackLearning);
    MapLegend = Hints::MapLegend(CachedMapLegend);
    // PostActorTick is skipped while paused. A raised phone reader still needs a real-time UI tick.
    WorldTickHandle = FWorldDelegates::OnWorldTickEnd.AddUObject(this, &ThisClass::TickWorld);
    BackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddUObject(this, &ThisClass::SaveIfPending);
    if (auto* Local = GetLocalPlayer())
        PlayerControllerChanged(Local->GetPlayerController(Local->GetWorld()));
}

void UFrontRoomsPhoneHintOverlaySubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldTickEnd.Remove(WorldTickHandle);
    FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(BackgroundHandle);
    PlayerControllerChanged(nullptr);
    Super::Deinitialize();
}

void UFrontRoomsPhoneHintOverlaySubsystem::PlayerControllerChanged(APlayerController* NewController)
{
    Super::PlayerControllerChanged(NewController);
    SaveIfPending();
    if (auto* Old = Controller.Get()) Old->GetOnNewPawnNotifier().Remove(PawnHandle);
    PawnHandle.Reset();
    DetachOverlay();
    if (StoredPlanPrompt) StoredPlanPrompt->ResetPresentation();
    Controller = Cast<AFrontRoomsCampaignController>(NewController);
    LastDevice = EDevice::None;
    SemanticDevice = EDevice::None;
    bWasSettingsPaused = false;
    if (auto* Player = Controller.Get())
    {
        PawnHandle = Player->GetOnNewPawnNotifier().AddUObject(this, &ThisClass::BindPawn);
        BindPawn(Player->GetPawn());
    }
    else BindPawn(nullptr);
}

void UFrontRoomsPhoneHintOverlaySubsystem::BindPawn(APawn* Pawn)
{
    SaveIfPending();
    if (auto* Old = Visuals.Get()) Old->OnPhoneHintUsed.Remove(ObserverHandle);
    ObserverHandle.Reset();
    BindPhone(nullptr);
    Visuals = Pawn ? Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>() : nullptr;
    if (auto* Held = Visuals.Get()) ObserverHandle = Held->OnPhoneHintUsed.AddUObject(this, &ThisClass::HintUsed);
    if (Overlay) Overlay->Present({}, {});
    if (StoredPlanPrompt) StoredPlanPrompt->ResetPresentation();
    HintState = {};
    BackState = {};
    InputClock = 0.;
    PressAt.Reset();
}

void UFrontRoomsPhoneHintOverlaySubsystem::BindPhone(UFrontRoomsPlayerPhoneComponent* Source)
{
    if (Phone.Get() == Source) return;
    if (auto* Old = Phone.Get())
    {
        Old->OnScreenChanged.Remove(ScreenHandle);
        Old->OnReaderChanged.Remove(ReaderHandle);
    }
    ScreenHandle.Reset();
    ReaderHandle.Reset();
    Phone = Source;
    bScreenEdge = true;
    bWasRaised = Source && Source->IsRaised();
    SeenMapRequest = Source ? Source->GetMapRequestRevision() : 0;
    if (Source)
    {
        ScreenHandle = Source->OnScreenChanged.AddUObject(this, &ThisClass::PhoneScreenChanged);
        ReaderHandle = Source->OnReaderChanged.AddUObject(this, &ThisClass::PhoneReaderChanged);
    }
}

void UFrontRoomsPhoneHintOverlaySubsystem::DetachOverlay()
{
    if (Overlay && OverlayViewport.IsValid() && GetLocalPlayer())
        OverlayViewport->RemoveViewportWidgetForPlayer(GetLocalPlayer(), Overlay.ToSharedRef());
    Overlay.Reset();
    OverlayViewport.Reset();
}

void UFrontRoomsPhoneHintOverlaySubsystem::SaveIfPending()
{
    const auto Current = Learning.Masks();
    if (!GConfig || (Current == Saved && !bTouchLearningNeedsFlush)) return;
    if (Current != Saved)
    {
        GConfig->SetInt(Section, KeyboardPref, Current.keyboard, GGameUserSettingsIni);
        GConfig->SetInt(Section, PadPref, Current.pad, GGameUserSettingsIni);
        Saved = Current;
    }
    GConfig->Flush(false, GGameUserSettingsIni);
    bTouchLearningNeedsFlush = false;
}

void UFrontRoomsPhoneHintOverlaySubsystem::SaveTouchLearningToCache()
{
    const auto Current = TouchLearning.Learned();
    if (!GConfig || Current == CachedTouchLearning) return;
    GConfig->SetBool(Section, TouchEdgePref, Current.edge, GGameUserSettingsIni);
    GConfig->SetBool(Section, TouchAsidePref, Current.aside, GGameUserSettingsIni);
    CachedTouchLearning = Current;
    bTouchLearningNeedsFlush = true;
}

void UFrontRoomsPhoneHintOverlaySubsystem::SaveStickLearningToCache()
{
    const auto Current = StickLearning.GetFlags();
    if (!GConfig || Current == CachedStickLearning) return;
    GConfig->SetBool(Section, StickSlowPref, Current.slow, GGameUserSettingsIni);
    GConfig->SetBool(Section, StickRunPref, Current.run, GGameUserSettingsIni);
    CachedStickLearning = Current;
    bTouchLearningNeedsFlush = true;
}

void UFrontRoomsPhoneHintOverlaySubsystem::SaveBackLearningToCache()
{
    const auto Current = BackLearning.Counts();
    if (!GConfig || Current == CachedBackLearning) return;
    GConfig->SetInt(Section, BackKeyboardPref, Current.keyboard, GGameUserSettingsIni);
    GConfig->SetInt(Section, BackPadPref, Current.pad, GGameUserSettingsIni);
    CachedBackLearning = Current;
    bTouchLearningNeedsFlush = true;
}

void UFrontRoomsPhoneHintOverlaySubsystem::SaveMapLegendToCache()
{
    if (!GConfig || MapLegend.Seconds() == CachedMapLegend) return;
    CachedMapLegend = MapLegend.Seconds();
    GConfig->SetFloat(Section, MapLegendPref, CachedMapLegend, GGameUserSettingsIni);
    bTouchLearningNeedsFlush = true;
}

int32 UFrontRoomsPhoneHintOverlaySubsystem::StepMapLegend(bool bMapUp, bool bDrawn, float Delta, int32 TypeScale)
{
    MapLegend.Step(bMapUp, bDrawn, Delta);
    if (!bMapUp) SaveMapLegendToCache();
    return MapLegend.Row(TypeScale);
}

bool UFrontRoomsPhoneHintOverlaySubsystem::StickHintsOn() const
{
    return StickLearning.Enabled(FrontRoomsTouchDisplay::ControlPreferences().bRunWithStick);
}

void UFrontRoomsPhoneHintOverlaySubsystem::SetStickHintsEnabled(bool bEnabled)
{
    StickLearning.SetEnabled(bEnabled);
    SaveStickLearningToCache();
}

frontrooms::migration::stick_hints::Output UFrontRoomsPhoneHintOverlaySubsystem::StepStickHints(
    frontrooms::migration::stick_hints::State& State, const frontrooms::migration::stick_hints::Input& Input)
{
    const auto Output = State.Step(Input, StickLearning);
    SaveStickLearningToCache();
    return Output;
}

bool UFrontRoomsPhoneHintOverlaySubsystem::PhoneHintsOn() const
{
    const auto* Player = Controller.Get();
    const bool bTouchMode = Player && Player->UsesHandsetTouchLayout();
    return HasUnlearnedHardwareHints(bTouchMode) || (bTouchMode && TouchLearning.HasUnlearned());
}

bool UFrontRoomsPhoneHintOverlaySubsystem::HasUnlearnedHardwareHints(bool bTouchMode) const
{
    if (bTouchMode)
    {
        Hints::Mask Keyboard = Hints::DesktopBound(EDevice::Keyboard);
#if PLATFORM_IOS
        Keyboard &= Hints::IOSKeyboardBits;
#endif
        return Learning.Unlearned(EDevice::Keyboard, Keyboard) != 0 || Learning.Unlearned(EDevice::Pad) != 0;
    }
    const auto ActiveDevice = LastDevice == EDevice::None ? EDevice::Keyboard : LastDevice;
    Hints::Mask Bound = Hints::DesktopBound(ActiveDevice);
#if PLATFORM_IOS
    if (ActiveDevice == EDevice::Keyboard) Bound &= Hints::IOSKeyboardBits;
#endif
    return Learning.Unlearned(ActiveDevice, Bound) != 0;
}

void UFrontRoomsPhoneHintOverlaySubsystem::SetPhoneHintsEnabled(bool bEnabled)
{
    Learning.SetAll(!bEnabled);
    TouchLearning.SetEnabled(bEnabled);
    BackLearning.SetAll(!bEnabled);
    MapLegend.SetTaught(!bEnabled);
    SaveTouchLearningToCache();
    SaveBackLearningToCache();
    SaveMapLegendToCache();
    SaveIfPending();
}

TouchCues::Chrome UFrontRoomsPhoneHintOverlaySubsystem::StepTouchPhoneCues(
    TouchCues::State& State, const TouchCues::Frame& Frame)
{
    const auto Chrome = State.Step(Frame, TouchLearning);
    SaveTouchLearningToCache();
    return Chrome;
}

void UFrontRoomsPhoneHintOverlaySubsystem::TouchPhoneStrokeCommitted(TouchCues::Stroke Stroke)
{
    TouchLearning.CommitStroke(Stroke);
    SaveTouchLearningToCache();
}

void UFrontRoomsPhoneHintOverlaySubsystem::HintUsed(EDevice Device, EHint Hint)
{
    Learning.MarkUsed(Device, Hint);
    if (Device != EDevice::None) SemanticDevice = Device;
}

void UFrontRoomsPhoneHintOverlaySubsystem::PhoneScreenChanged() { bScreenEdge = true; }
void UFrontRoomsPhoneHintOverlaySubsystem::PhoneReaderChanged(bool) { bScreenEdge = true; }

Hints::Device UFrontRoomsPhoneHintOverlaySubsystem::PollDevice(const AFrontRoomsCampaignController& Player)
{
    const EDevice SemanticInput = SemanticDevice;
    SemanticDevice = EDevice::None;
    if (Player.UsesHandsetTouchLayout()) return EDevice::None;
    if (SemanticInput != EDevice::None) return SemanticInput;

    const auto* Local = GetLocalPlayer();
    const auto* Devices = UInputDeviceSubsystem::Get();
    const auto Hardware = Local && Devices
        ? Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId()).PrimaryDeviceType
        : EHardwareDevicePrimaryType::Unspecified;

    // A recognized raw phone key can select a virtual device even when it has no native hardware identifier.
    const FKey Keyboard[] = {EKeys::Tab, EKeys::One, EKeys::Two, EKeys::Three, EKeys::LeftBracket, EKeys::RightBracket,
        KeyboardUse(Player), KeyboardBack(Player), EKeys::Q, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::LeftMouseButton,
        EKeys::RightMouseButton, EKeys::PageUp, EKeys::PageDown};
    const FKey Pad[] = {EKeys::Gamepad_RightShoulder, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_Special_Left,
        EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_FaceButton_Bottom,
        EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_DPad_Left,
        EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftShoulder,
        EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick, EKeys::Gamepad_Special_Right};
    const auto Pressed = [&Player](const FKey& Key) { return Player.WasInputKeyJustPressed(Key); };
    const auto* Input = Player.PlayerInput.Get();
    const auto Way = [Input](const FKey& X, const FKey& Y)
    {
        return Input ? FVector2f(Input->GetRawKeyValue(X), Input->GetRawKeyValue(Y)).Size() : 0.f;
    };
    const bool bTravelled = Mouse.Step(Way(EKeys::MouseX, EKeys::MouseY), float(FApp::GetDeltaTime()));
    if (Algo::AnyOf(Pad, Pressed) || Way(EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY) > Hints::HeldTilt ||
        Way(EKeys::Gamepad_RightX, EKeys::Gamepad_RightY) > Hints::HeldTilt) return EDevice::Pad;
    const auto Any = FrontRoomsTitleControlsLegend::GetPressedDevice(Player);
    if (Algo::AnyOf(Keyboard, Pressed) || bTravelled ||
        (Any && *Any == FrontRoomsTitleControlsLegend::EInputDevice::KeyboardMouse)) return EDevice::Keyboard;
    // The engine's last device also follows a stick that trembles and a nudged mouse. It is only asked before the first press, and
    // while the settings keep the input to themselves.
    if (LastDevice != EDevice::None && !bWasSettingsPaused) return LastDevice;
    if (Hardware == EHardwareDevicePrimaryType::Gamepad) return EDevice::Pad;
    if (Hardware == EHardwareDevicePrimaryType::KeyboardAndMouse) return EDevice::Keyboard;
    if (LastDevice != EDevice::None) return LastDevice;
    return Player.GetTitleInput() == EFrontRoomsTitleInput::Gamepad ? EDevice::Pad : EDevice::Keyboard;
}

void UFrontRoomsPhoneHintOverlaySubsystem::SetStoredPlanRead(bool bReading, bool bFullView,
    bool bCanGetCloser, bool bPhoneOffered)
{
    if (bReading && !StoredPlanPrompt) StoredPlanPrompt = MakeShared<FFrontRoomsStoredPlanPresenter>();
    if (StoredPlanPrompt) StoredPlanPrompt->SetRead(bReading, bFullView, bCanGetCloser, bPhoneOffered);
}

#if WITH_DEV_AUTOMATION_TESTS
const FFrontRoomsStoredPlanPromptSample* UFrontRoomsPhoneHintOverlaySubsystem::StoredPlanPromptForTest() const
{
    return StoredPlanPrompt ? StoredPlanPrompt->FreshSampleForTest() : nullptr;
}

FString UFrontRoomsPhoneHintOverlaySubsystem::BackLineForTest(float& OutAlpha, FBox2D& OutPixels) const
{
    return Overlay ? Overlay->BackLineForTest(OutAlpha, OutPixels) : FString();
}
#endif

void UFrontRoomsPhoneHintOverlaySubsystem::CountOwnRaise(const AFrontRoomsCampaignController& Player)
{
    const auto* Source = Phone.Get();
    const bool bRaised = Source && Source->IsRaised();
    const uint32 MapRequest = Source ? Source->GetMapRequestRevision() : 0;
    // A raise that the game makes, after the take or from a plan's close-up, asks for a map. It teaches nobody the key.
    if (bRaised && !bWasRaised && MapRequest == SeenMapRequest)
    {
        BackLearning.RaisedByOwnInput(PressedPhoneKey(Player));
        SaveBackLearningToCache();
    }
    bWasRaised = bRaised;
    SeenMapRequest = MapRequest;
}

void UFrontRoomsPhoneHintOverlaySubsystem::TickWorld(UWorld* World, ELevelTick, float)
{
    auto* Player = Controller.Get();
    auto* Local = GetLocalPlayer();
    if (!World || !Player || Player->GetWorld() != World || !Local) return;

    auto* Held = Visuals.Get();
    const auto* Mode = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
    auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
    auto* Source = Runtime ? Runtime->GetPhone() : nullptr;
    BindPhone(Source);
    CountOwnRaise(*Player);

    const bool bSettingsPaused = Mode && Mode->IsCampaignPaused();
    if (bSettingsPaused && !bWasSettingsPaused)
    {
        // The phone's own frames stop here. The map's view ends with them, so that PHONE HINTS in the sheet decides about the next.
        StepMapLegend(false, false, 0.f, 1);
        SaveIfPending();
    }
    bWasSettingsPaused = bSettingsPaused;
    const bool bCaught = Runtime && Runtime->IsRelayCaught();
    const bool bRun = Mode && !Mode->IsAtTitle() && Runtime && Player->GetPawn() && Player->GetViewTarget() == Player->GetPawn();
    const bool bReader = Held && Held->IsReaderOpen();

    LastDevice = PollDevice(*Player);
    auto* Viewport = Local->ViewportClient.Get();
    if (StoredPlanPrompt)
    {
        const bool bLocalReadView = bRun && !bSettingsPaused && !bCaught && Viewport && Viewport->GetWorld() == World;
        StoredPlanPrompt->Tick(*Player, Viewport, bLocalReadView, LastDevice == EDevice::None,
            LastDevice == EDevice::Pad, float(FApp::GetDeltaTime()));
    }
    // Keep the sheet sampled in touch-only mode without authorizing a physical hint set.
    const EDevice QueryDevice = LastDevice == EDevice::None ? EDevice::Keyboard : LastDevice;
    auto Frame = Held ? Held->GetPhoneHintFrame(QueryDevice) : Hints::Frame{};
    Frame.device = LastDevice;
    Frame.delta = float(FApp::GetDeltaTime());
    InputClock += Frame.delta;
    // Still sample raise and the event latch while gated, to match Unity's new set after a hidden transition.
    Frame.raised = Source && Source->GetPose() == EFrontRoomsPhonePose::Up;
    Frame.changed = bScreenEdge;
    bScreenEdge = false;
    Frame.reduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();

    const auto Geometry = Held ? Held->QueryPhoneTouchGeometry(*Player) : TOptional<FFrontRoomsPhoneTouchGeometry>{};
    const bool bOwnReaderPause = bReader && Source && Source->IsLiveForPhone();
    const bool bMayShow = bRun && !bSettingsPaused && !bCaught && Held && Source && Source->IsLiveForPhone() && !Source->IsDead() &&
        Geometry && Geometry->Body.right > Geometry->Body.left && Geometry->Glass.right > Geometry->Glass.left &&
        Geometry->Body.top > Geometry->Body.bottom && Geometry->Glass.top > Geometry->Glass.bottom;
    Frame.open = Frame.raised && bMayShow && (!World->IsPaused() || bOwnReaderPause) && Held->IsShowingHeld();
    const auto ModelRows = HintState.Advance(Frame, Learning);

    Hints::BackFrame Back;
    Back.delta = Frame.delta;
    Back.device = LastDevice;
    Back.raised = Source && Source->IsRaised();
    Back.open = bMayShow && !World->IsPaused() && Source->GetPose() == EFrontRoomsPhonePose::Away;
    Back.reduceFlashing = Frame.reduceFlashing;
    const float BackAlpha = BackState.Advance(Back, BackLearning);

    if (!Viewport || Viewport->GetWorld() != World)
    {
        DetachOverlay();
        return;
    }
    const bool bColumn = Frame.open && LastDevice != EDevice::None;
    if (!bColumn) PressAt.Reset();
    if (!bColumn && BackAlpha <= 0.f)
    {
        if (Overlay) Overlay->Present({}, {});
        return;
    }
    if (OverlayViewport.Get() != Viewport)
    {
        DetachOverlay();
        SAssignNew(Overlay, SFrontRoomsPhoneHintOverlay);
        OverlayViewport = Viewport;
        Viewport->AddViewportWidgetForPlayer(Local, Overlay.ToSharedRef(), HintsLayer);
    }
    // The column has no line yet while this one still goes.
    if (BackAlpha > 0.f && !BackState.Stands())
    {
        Overlay->Fade(BackAlpha);
        return;
    }

    HintPaint::FView View;
    View.ViewportPixels = {Geometry->Frame.x, Geometry->Frame.y};
    View.BodyPixels = CopyPixels(Geometry->Body);
    View.GlassPixels = CopyPixels(Geometry->Glass);
    View.Display = FrontRoomsTouchDisplay::Query(View.ViewportPixels);
    View.Language = FrontRoomsPhoneText::Language();
    View.bReducedMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();

    TArray<HintPaint::FRow, TInlineAllocator<3>> Rows;
    if (BackState.Stands())
    {
        View.bWayBack = true;
        auto& Line = Rows.AddDefaulted_GetRef();
        if (Source->UsesHoldToRaise()) Line.Head = FrontRoomsPhoneText::Translate(TEXT("HOLD"), View.Language);
        Line.Verb = FrontRoomsPhoneText::Translate(TEXT("PHONE"), View.Language);
        Line.Alpha = BackAlpha;
        const FKey Key = KeysFor(EHint::Phone, LastDevice, *Player)[0];
        const HintPaint::FBinding Binding{Key, {}, Player->IsInputKeyDown(Key)};
        Line.Keys = HintPaint::MakeKeyCaps(MakeArrayView(&Binding, 1), FrontRoomsTitleDevice(Player,
            LastDevice == EDevice::Pad ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse));
        Overlay->Present(MoveTemp(View), MoveTemp(Rows));
        return;
    }
    for (std::size_t Index = 0; Index < ModelRows.size(); ++Index)
    {
        const auto& SourceRow = ModelRows[Index];
        if (!SourceRow.reserved) continue;
        Rows.SetNum(FMath::Max(Rows.Num(), int32(Index + 1)));
        auto& Target = Rows[int32(Index)];
        const FString Words = HintText(SourceRow.hint, SourceRow.words, View.Language);
        Target.Alpha = SourceRow.alpha;
        Target.bPressed = SourceRow.Pressed();
        if (SourceRow.words)
        {
            Target.SetWords(Words);
            continue;
        }

        Target.Verb = Words;
        TArray<HintPaint::FBinding, TInlineAllocator<3>> Bindings;
        const auto Keys = KeysFor(SourceRow.hint, SourceRow.device, *Player);
        for (const FKey& Key : Keys)
        {
            const bool bDown = Player->IsInputKeyDown(Key);
            if (Player->WasInputKeyJustPressed(Key)) PressAt.FindOrAdd(Key) = InputClock;
            const auto* Latest = PressAt.Find(Key);
            const bool bPressed = bDown || (Latest && InputClock - *Latest < Hints::PressHold);
            Bindings.Add({Key, {}, bPressed || (SourceRow.Pressed() && Keys.Num() == 1)});
        }
        const auto Input = SourceRow.device == EDevice::Pad ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse;
        Target.Keys = HintPaint::MakeKeyCaps(Bindings, FrontRoomsTitleDevice(Player, Input));
    }
    Overlay->Present(MoveTemp(View), MoveTemp(Rows));
}
