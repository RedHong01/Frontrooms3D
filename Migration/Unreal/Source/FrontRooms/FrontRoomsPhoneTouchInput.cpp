#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsLandingTranscript.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneHintOverlaySubsystem.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsLostHelpComponent.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStreamedWindow.h"
#include "FrontRoomsTitleControlsLegend.h"
#include "FrontRoomsTouchHud.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerInput.h"
#include "GameTime.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"
#include "Framework/Application/SlateApplication.h"

namespace
{
    using namespace frontrooms::migration::phoneTouch;
    namespace touch = frontrooms::migration::touchGameplay;
    namespace hud = frontrooms::migration::touchHud;
    namespace cues = frontrooms::migration::phone_touch_cues;
    namespace cueSlate = FrontRoomsPhoneCueSlate;
    namespace transcript = frontrooms::migration::landingTranscript;

    using FrontRoomsTouchDisplay::WantsTouchControls;

    enum class EPhoneTouchRole : uint8
    {
        RaisedPending, Screen, BandPending, Drive, Hold, Look, Move, Use, Run, Pause, InspectBack, LandingReadTap, LandingText, LandingTextScroll, Terminal, Inert
    };

    struct FTouchView
    {
        FFrontRoomsPhoneTouchGeometry Phone;
        FrontRoomsTouchDisplay::FViewport Display;
        FrontRoomsTouchDisplay::FControlPreferences Preferences = FrontRoomsTouchDisplay::ControlPreferences();

        touch::Rect BringBackBand(const touch::Layout& Layout) const
        {
            TArray<touch::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
            for (const auto& Bounds : Display.Cutouts)
                Cutouts.Add({Bounds.X, Bounds.Y, Bounds.Z, Bounds.W});

            return Band({Layout.Frame(), Layout.BottomInset(), Layout.TopBandBottom(), Layout.PauseCentre().y,
                touch::Layout::PauseHitSize, Display.CornerPoints.Y, Display.CornerPoints.W,
                {Cutouts.GetData(), static_cast<std::size_t>(Cutouts.Num())}});
        }

        touch::Layout Layout(bool bPhoneRaised) const
        {
            const auto Frame = Phone.Frame;
            const auto& Safe = Display.Insets;
            return touch::Layout({Frame, {Safe.Left, Safe.Bottom, Frame.x - Safe.Right, Frame.y - Safe.Top}},
                touch::LayoutScale(float(Preferences.ScalePercent), Display.IsLarge()), PLATFORM_ANDROID ? 24.f : 0.f, bPhoneRaised ? Phone.Glass : touch::Rect{});
        }
    };

    FTouchView ViewGeometry(UFrontRoomsPhoneVisualsComponent& Visuals, APlayerController& Player)
    {
        FTouchView View;
        auto& Geometry = View.Phone;
        if (const auto Phone = Visuals.QueryPhoneTouchGeometry(Player))
            Geometry = *Phone;
        else
        {
            int32 Width = 0, Height = 0;
            Player.GetViewportSize(Width, Height);
            Geometry.Frame = {float(Width), float(Height)};
            Geometry.Travel = Geometry.Frame.x * .5f;
        }
        View.Display = FrontRoomsTouchDisplay::Query({Geometry.Frame.x, Geometry.Frame.y});
        const float ToPoints = 1.f / View.Display.PixelsPerPoint;
        const auto Convert = [ToPoints](touch::Rect Pixels)
        {
            return touch::Rect{Pixels.left * ToPoints, Pixels.bottom * ToPoints, Pixels.right * ToPoints, Pixels.top * ToPoints};
        };
        Geometry.Frame = {float(View.Display.Points.X), float(View.Display.Points.Y)};
        Geometry.Glass = Convert(Geometry.Glass);
        Geometry.Body = Convert(Geometry.Body);
        Geometry.Travel *= ToPoints;
        Geometry.Slop = FMath::Max(8.f, Geometry.Slop * ToPoints);
        return View;
    }

    struct FPhoneFinger
    {
        Trace<> TraceX;
        Point Start, Last;
        float At = 0.f;
        float Slop = 8.f, Cone = PushCone, StartLift = 0.f;
        Region Entry = Region::None;
        BandKind Band = BandKind::Play;
        EPhoneTouchRole Role = EPhoneTouchRole::Inert;
        bool bAside = false, bWasPinch = false, bButtonCancelled = false;
        bool bPhoneMark = false, bCanDriveFromBand = true;
        bool bPassedCommitDetent = false;
        bool bLookMoved = false, bStartedOnDepartingBody = false, bPhoneBack = false;

        bool IsPhoneCompany() const
        {
            return Role == EPhoneTouchRole::RaisedPending || Role == EPhoneTouchRole::Screen ||
                Role == EPhoneTouchRole::Hold || (Role == EPhoneTouchRole::Drive && bAside);
        }

        bool MovesPhone() const { return bAside || Band == BandKind::Play; }
        float Direction() const { return bAside ? 1.f : -1.f; }
        float DistanceAt(Point P) const { return (P.x - Start.x) * Direction(); }
        float SpeedAt(float Now) const { return TraceX.Speed(Now, VelocityWindow) * Direction(); }
    };
}

class FFrontRoomsPhoneTouchInput
{
public:
    ~FFrontRoomsPhoneTouchInput()
    {
        StopGyroscope();
        SetActivePhone(nullptr);
    }

    bool Input(AFrontRoomsCampaignController& Player, FTouchId Id, ETouchType::Type Type, FVector2D Location)
    {
        auto* World = Player.GetWorld();
        auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
        auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
        auto* Visuals = Pawn ? Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>() : nullptr;
        const bool bCloseUp = Pawn && Pawn->CanRecallPhoneFromTouchCloseUp();
        const auto Inspect = Pawn && WantsTouchControls() && (Type == ETouchType::Began || (Phone && !Phone->IsLiveForTouch()))
            ? Pawn->QueryTouchHudUse() : FFrontRoomsTouchUsePresentation{};
        const bool bHadFinger = Fingers.Contains(Id);
        if (!Pawn || !Mode || Mode->IsCampaignPaused() || !Phone || !Visuals || !(Phone->IsActive() || Phone->IsLying()) ||
            (Runtime && Runtime->IsRelayCaught()) || (!bCloseUp && !Inspect.bInspect && !Phone->IsLiveForTouch()))
        {
            Cancel();
            return bHadFinger;
        }

        if (ActivePhone.Get() != Phone || ActiveVisuals.Get() != Visuals || ActivePawn.Get() != Pawn)
        {
            Cancel();
            SetActivePhone(Phone);
            ActiveVisuals = Visuals;
            ActivePawn = Pawn;
            PoseRevision = Phone->GetPhonePoseRevision();
        }
        else if (PoseRevision != Phone->GetPhonePoseRevision()) InvalidateStrokes(*Phone, *Visuals);
        const auto View = ViewGeometry(*Visuals, Player);
        if (!AcceptViewport(View.Display)) return bHadFinger;
        const auto& Geometry = View.Phone;
        const auto Layout = View.Layout(Phone->IsRaised());

        // Slate supplies top-left viewport pixels. Gesture thresholds use bottom-left display points.
        const float PixelsPerPoint = View.Display.PixelsPerPoint;
        const Point At = touch::ToTouchPoints({float(Location.X), float(Location.Y)}, Geometry.Frame.y * PixelsPerPoint, PixelsPerPoint);
        const float Now = World->GetRealTimeSeconds();
        if (Type == ETouchType::Began)
        {
            if (Fingers.Contains(Id)) return true;
            // On a screen that is read a finger takes the controls back wherever it lands, also on the side that is otherwise only for looking.
            if (const auto* Terminal = Runtime->GetReadTerminal(); Terminal && Terminal->IsOnPicture(ShareOf(At, Geometry.Frame))) bExternal = false;
            return Begin(Player, *Pawn, *Phone, *Visuals, Id, At, Now, View, Layout, bCloseUp, Inspect);
        }
        auto* Finger = Fingers.Find(Id);
        if (!Finger) return false;
        if (Type == ETouchType::Ended)
        {
            const bool bPause = Finger->Role == EPhoneTouchRole::Pause && !Finger->bButtonCancelled &&
                touch::InSquare(Layout.PauseCentre(), touch::Layout::PauseHitSize + touch::Layout::ButtonCancelSlop, At);
            End(*Pawn, *Phone, *Visuals, Id, *Finger, At, Now, Geometry, Layout);
            Fingers.Remove(Id);
            if (bPause)
            {
                Mode->ToggleCampaignPause(Player);
                if (Mode->IsCampaignPaused())
                {
                    Cancel();
                    DetachHud();
                }
            }
        }
        else if (Type == ETouchType::Moved || Type == ETouchType::FirstMove || Type == ETouchType::Stationary)
            Move(Player, *Pawn, *Phone, *Visuals, Id, *Finger, At, Now, Geometry, Layout);
        return true;
    }

    void SubmitGameplay(AFrontRoomsCampaignController& Player, AFrontRoomsProceduralPreviewCharacter& Pawn)
    {
        const bool bDrawHud = WantsTouchControls() && Player.IsLocalController();
        if (!bDrawHud) DetachHud();
        const auto* Mode = Pawn.GetWorld() ? Pawn.GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        if (bDrawHud && Runtime && &Pawn != ActivePawn.Get())
        {
            Cancel();
            ActivePawn = &Pawn;
            SetActivePhone(Runtime->GetPhone());
            ActiveVisuals = Pawn.FindComponentByClass<UFrontRoomsPhoneVisualsComponent>();
            if (const auto* Phone = ActivePhone.Get()) PoseRevision = Phone->GetPhonePoseRevision();
        }
        if (&Pawn != ActivePawn.Get()) return;
        auto* Phone = ActivePhone.Get();
        auto* Visuals = ActiveVisuals.Get();
        if (!Phone || !Visuals || !Runtime || Mode->IsCampaignPaused() || Runtime->IsRelayCaught())
        {
            Cancel();
            DetachHud();
            return;
        }
        if (!Phone->IsLiveForTouch())
        {
            EndGameplay();
            return;
        }
        const auto View = ViewGeometry(*Visuals, Player);
        if (!AcceptViewport(View.Display)) return;
        if (UseFinger && Use.PromptChanged((bDrawHud && Pawn.QueryTouchHudUse().IsVisible()) || Pawn.CanPressUseWithTouch()))
        {
            Fingers.Remove(*UseFinger);
            UseFinger.Reset();
            Pawn.SendUseTouch(false);
        }
        const auto Layout = View.Layout(Phone->IsRaised());
        const bool bWinded = Pawn.IsPlayerWinded();
        if (bWinded && !bWasWinded) FrontRoomsMobileHaptics::Play(Player.GetWorld(), FrontRoomsMobileHaptics::FMoment::Winded);
        bWasWinded = bWinded;
        Stick.SetWinded(bWinded);
        Stick.SetRunByStick(View.Preferences.bRunWithStick);
        const auto Frame = static_cast<int64>(GFrameCounter);
        if (bRunReleased) Stick.RunButtonReleased(Frame, Phone->IsRaised());
        bRunReleased = false;
        const auto Motion = Stick.Update(Layout, Frame, Phone->IsRaised(), View.Preferences.bFloatingStick, false);
        Pawn.SetTouchLocomotion({Motion.move.y, Motion.move.x}, Motion.sprintHeld);
        if (Motion.running && !LastMotion.running)
            FrontRoomsMobileHaptics::Play(Player.GetWorld(), FrontRoomsMobileHaptics::FMoment::Run);
        LastMotion = Motion;
    }

    void ObservePhysicalInput(const FInputKeyEventArgs& Params)
    {
        if (Params.bIsTouchEvent || FrontRoomsTitleControlsLegend::IsHandsetButton(Params.Key)) return;
        const FKey& Key = Params.Key;
        // The engine also sends a stick's way as a button, from a quarter of it on. The sticks count below, from three tenths.
        const bool bStickAsButton = Key.IsGamepadKey() && Key.IsButtonAxis() && Key != EKeys::Gamepad_LeftTrigger && Key != EKeys::Gamepad_RightTrigger;
        if (Params.Event == IE_Pressed && !Key.IsAnalog() && !bStickAsButton &&
            (!Key.IsMouseButton() || !(PLATFORM_IOS || PLATFORM_ANDROID)))
        {
            bExternal = true;
            bExternalPad = Params.IsGamepad();
        }
        if (Params.Event != IE_Axis || !Params.IsGamepad()) return;

        const float Value = Params.AmountDepressed;
        if (Key == EKeys::Gamepad_LeftX) LeftPad.X = Value;
        else if (Key == EKeys::Gamepad_LeftY) LeftPad.Y = Value;
        else if (Key == EKeys::Gamepad_RightX) RightPad.X = Value;
        else if (Key == EKeys::Gamepad_RightY) RightPad.Y = Value;
        else if ((Key == EKeys::Gamepad_LeftTriggerAxis || Key == EKeys::Gamepad_RightTriggerAxis) && Value > .3f)
            bExternal = bExternalPad = true;
        if (LeftPad.SizeSquared() > .09 || RightPad.SizeSquared() > .09) bExternal = bExternalPad = true;
    }

    bool UsesTouchPrompt() const { return bOwnsPrompt; }
    bool HasExternalInput() const { return bExternal; }
    bool HasExternalPad() const { return bExternal && bExternalPad; }
    const SFrontRoomsTouchHud* GetHud() const { return TouchHud.Get(); }

    void DetachHud()
    {
        if (TouchHud && HudViewport.IsValid() && HudPlayer.IsValid())
            HudViewport->RemoveViewportWidgetForPlayer(HudPlayer.Get(), TouchHud.ToSharedRef());
        if (TranscriptCanvas && HudViewport.IsValid() && HudPlayer.IsValid())
            HudViewport->RemoveViewportWidgetForPlayer(HudPlayer.Get(), TranscriptCanvas.ToSharedRef());
        TranscriptCanvas.Reset();
        TranscriptScroll.Reset();
        TranscriptSlot = nullptr;
        PresentedTranscript.Reset();
        TouchHud.Reset();
        HudViewport.Reset();
        HudPlayer.Reset();
        HudAlpha.Snap(0.f);
        OutsideInspect.Snap(1.f);
        LastStickFeet.Reset();
        bOwnsPrompt = false;
    }

    void Tick(AFrontRoomsCampaignController& Player)
    {
        if (!ActivePawn.IsValid())
        {
            StopGyroscope();
            return;
        }
        auto* Phone = ActivePhone.Get();
        auto* Visuals = ActiveVisuals.Get();
        auto* World = Player.GetWorld();
        const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
        const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        if (!Phone || !Visuals || !Runtime || !Pawn || Pawn != ActivePawn.Get() || Mode->IsCampaignPaused() ||
            Runtime->IsRelayCaught())
        {
            if (World && Phone) StepHiddenCues(Player, World->GetRealTimeSeconds());
            Cancel();
            DetachHud();
            return;
        }
        if (PoseRevision != Phone->GetPhonePoseRevision()) InvalidateStrokes(*Phone, *Visuals);
        const bool bDrawHud = WantsTouchControls() && Player.IsLocalController();
        const auto Prompt = bDrawHud ? Pawn->QueryTouchHudUse() : FFrontRoomsTouchUsePresentation{};
        if (!Phone->IsLiveForTouch() && !Pawn->CanRecallPhoneFromTouchCloseUp() && !Prompt.bInspect)
        {
            Cancel();
            DetachHud();
            return;
        }
        if (!bDrawHud || (!Phone->IsLiveForTouch() && !Prompt.bInspect))
        {
            StopGyroscope();
            StepHiddenCues(Player, World->GetRealTimeSeconds());
            DetachHud();
            return;
        }
        const auto View = ViewGeometry(*Visuals, Player);
        if (!AcceptViewport(View.Display)) return;
        const auto Layout = View.Layout(Phone->IsRaised());
        if (Phone->IsActive() && !Phone->IsRaised() &&
            (Prompt.bInspect ? Pawn->CanRecallPhoneFromTouchCloseUp() : Phone->IsLiveForPhone()))
            FrontRoomsTouchDisplay::ClaimRightEdge(View.BringBackBand(Layout), Layout.Frame().y, Layout.UseCentre().y);
        else
            FrontRoomsTouchDisplay::ClearRightEdge();
        const bool bPlaying = !Prompt.bInspect;
        const bool bGyroPlaying = bPlaying && Phone->IsLiveForTouch() && !World->IsPaused() &&
            !Mode->IsAtTitle() && !Player.IsLookInputIgnored() && Player.GetViewTarget() == Pawn;
        ApplyGyroscope(*Pawn, bGyroPlaying, World->GetTime().GetDeltaRealTimeSeconds());
        StepPhoneCues(Player, *Phone, *Visuals, View, bPlaying);
        if (const auto* Relay = Runtime->GetRelay()) bStickRelayReleased |= Relay->IsReleased();
        ShowHud(Player, *Pawn, Layout, LastMotion, Prompt, MakeCueFrame(View, Layout), View.Preferences, *Runtime);
    }

    void Cancel()
    {
        StopGyroscope();
        FrontRoomsTouchDisplay::ClearRightEdge();
        if (auto* Phone = ActivePhone.Get())
        {
            Phone->EndPhoneTouch();
            if (Hold) Phone->HandlePhoneInput(false, false);
        }
        if (auto* Visuals = ActiveVisuals.Get()) Visuals->CancelPhoneScreenTouch();
        EndGameplay();
        Fingers.Reset();
        Driver.Reset();
        Hold.Reset();
        Look.Reset();
        Screen.Reset();
        Pinch.Reset();
        LookLiftAt = -1000.f;
        LookLiftSpeed = 0.f;
        LeftPad = RightPad = FVector2D::ZeroVector;
    }

private:
    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> ActivePhone;
    FDelegateHandle RaiseCueHandle, LowerCueHandle;
    cues::State CueState;
    cues::Chrome CueChrome;
    cues::Glass LastCueGlass;
    bool bCueOriginKnown = false;
    TSharedRef<cueSlate::FPainter> CuePainter = MakeShared<cueSlate::FPainter>();
    TWeakObjectPtr<UFrontRoomsPhoneVisualsComponent> ActiveVisuals;
    TWeakObjectPtr<AFrontRoomsProceduralPreviewCharacter> ActivePawn;
    TMap<FTouchId, FPhoneFinger> Fingers;
    touch::Stick Stick;
    touch::StickFrame LastMotion;
    TOptional<FVector> LastStickFeet;
    double LastStickGameSeconds = 0.;
    bool bStickRelayReleased = false;
    touch::UseHold Use;
    FrontRoomsTouchDisplay::FViewport LastViewport;
    TOptional<FTouchId> MoveFinger, UseFinger;
    bool bRunReleased = false;
    TOptional<FTouchId> Driver, Hold, Look, Screen, Pinch;
    float PinchSpread = 0.f;
    uint32 PoseRevision = 0;
    float LookLiftAt = -1000.f, LookLiftSpeed = 0.f;
    TSharedPtr<SFrontRoomsTouchHud> TouchHud;
    TSharedPtr<SConstraintCanvas> TranscriptCanvas;
    SConstraintCanvas::FSlot* TranscriptSlot = nullptr;
    TSharedPtr<SScrollBox> TranscriptScroll;
    TSharedPtr<const FFrontRoomsLandingTranscript> PresentedTranscript;
    inline static TMap<FString, TSharedPtr<FCompositeFont>> TranscriptFonts;
    TWeakObjectPtr<UGameViewportClient> HudViewport;
    TWeakObjectPtr<ULocalPlayer> HudPlayer;
    hud::Tween HudAlpha{0.f}, OutsideInspect{1.f};
    FVector2D LeftPad = FVector2D::ZeroVector, RightPad = FVector2D::ZeroVector;
    bool bExternal = false, bExternalPad = false, bOwnsPrompt = false;
    bool bWasWinded = false;
    bool bGyroTracking = false;

    void StopGyroscope()
    {
        if (!bGyroTracking) return;
        FrontRoomsTouchDisplay::ReadGyroscope(false);
        bGyroTracking = false;
    }

    void ApplyGyroscope(AFrontRoomsProceduralPreviewCharacter& Pawn, bool bPlaying, float RealDeltaSeconds)
    {
        const auto Mode = FrontRoomsTouchDisplay::GyroLookPreference().Get(touch::GyroMode::Off);
        if (!bPlaying || Mode == touch::GyroMode::Off)
        {
            StopGyroscope();
            return;
        }

        bGyroTracking = true;
        const auto ScreenRate = FrontRoomsTouchDisplay::ReadGyroscope(true);
        if (!ScreenRate || !touch::AppliesGyro(Mode, bPlaying, Look.IsSet(), UseFinger.IsSet(), MoveFinger.IsSet()) ||
            !FMath::IsFinite(ScreenRate->X) || !FMath::IsFinite(ScreenRate->Y)) return;

        // A resumed or stalled frame should not integrate a newly arrived sample across the stall.
        if (RealDeltaSeconds <= 0.f || RealDeltaSeconds > .25f) return;
        const auto Degrees = touch::GyroLookDegrees(
            {static_cast<float>(ScreenRate->X), static_cast<float>(ScreenRate->Y)}, RealDeltaSeconds,
            Pawn.IsLookPitchInverted());
        Pawn.AddTouchLook({Degrees.x, Degrees.y});
    }

    void SetActivePhone(UFrontRoomsPlayerPhoneComponent* Phone)
    {
        if (Phone && Phone == ActivePhone.Get()) return;
        if (auto* OldPhone = ActivePhone.Get())
        {
            OldPhone->OnRaiseStarted.Remove(RaiseCueHandle);
            OldPhone->OnLowered.Remove(LowerCueHandle);
        }
        ActivePhone = Phone;
        LastStickFeet.Reset();
        bStickRelayReleased = false;
        CueState = {};
        CueChrome = {};
        LastCueGlass = {};
        bCueOriginKnown = false;
        if (!Phone) return;

        RaiseCueHandle = Phone->OnRaiseStarted.AddRaw(this, &FFrontRoomsPhoneTouchInput::PhoneCueRaised);
        LowerCueHandle = Phone->OnLowered.AddRaw(this, &FFrontRoomsPhoneTouchInput::PhoneCueLowered);
        if (Phone->IsRaised()) PhoneCueRaised();
    }

    void PhoneCueRaised()
    {
        if (auto* Phone = ActivePhone.Get(); Phone && Phone->GetWorld())
        {
            CueState.PlanStoredOrRaised(Phone->GetWorld()->GetRealTimeSeconds());
            bCueOriginKnown = true;
            LastCueGlass = {};
        }
    }

    void PhoneCueLowered()
    {
        if (auto* Phone = ActivePhone.Get(); Phone && Phone->GetWorld())
        {
            CueState.Lowered(Phone->GetWorld()->GetRealTimeSeconds(), LastCueGlass);
            bCueOriginKnown = true;
        }
    }

    static UFrontRoomsPhoneHintOverlaySubsystem* CueOwner(const APlayerController* Player)
    {
        auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
        return Local ? Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>() : nullptr;
    }

    void StepHiddenCues(const AFrontRoomsCampaignController& Player, float Now)
    {
        if (auto* Owner = CueOwner(&Player))
        {
            cues::Frame Hidden;
            Hidden.now = Now;
            CueChrome = Owner->StepTouchPhoneCues(CueState, Hidden);
        }
    }

    void StepPhoneCues(const AFrontRoomsCampaignController& Player, UFrontRoomsPlayerPhoneComponent& Phone,
        const UFrontRoomsPhoneVisualsComponent& Visuals, const FTouchView& View, bool bPlaying)
    {
        auto* Owner = CueOwner(&Player);
        if (!Owner) return;
        cues::Frame Sample;
        Sample.now = Player.GetWorld()->GetRealTimeSeconds();
        Sample.delta = float(FApp::GetDeltaTime());
        Sample.opacity = FMath::Clamp(View.Preferences.OpacityPercent / 34.f, .5f, 1.9f);
        if (!bCueOriginKnown && Phone.GetRecords().HasStoredPlan())
        {
            CueState.PlanStoredOrRaised(Sample.now);
            bCueOriginKnown = true;
        }
        Sample.playing = bPlaying;
        Sample.touch = !bExternal;
        Sample.phoneByTap = Phone.UsesPhoneByTap();
        Sample.phoneLive = Phone.IsLiveForPhone();
        Sample.bandLive = Phone.IsActive() && Sample.phoneLive && !Phone.IsRaised();
        Sample.phoneUp = Phone.GetPose() == EFrontRoomsPhonePose::Up;
        Sample.phoneMoving = Phone.UsesAsideLift() && Phone.GetLift() < 1.f;
        const auto Glass = View.Phone.Glass;
        const auto Body = View.Phone.Body;
        Sample.validBounds = Visuals.IsShowingHeld() && Glass.right > Glass.left && Glass.top > Glass.bottom &&
            Body.right > Body.left && Body.top > Body.bottom;
        if (Phone.IsRaised() && Sample.validBounds)
            LastCueGlass = {.5f * (Glass.top + Glass.bottom), Glass.top - Glass.bottom};
        if (const auto* Stroke = Driver ? Fingers.Find(*Driver) : nullptr)
        {
            Sample.bringBackDriving = !Stroke->bAside;
            Sample.asideDriving = Stroke->bAside;
        }
        for (const auto& Pair : Fingers)
        {
            const auto& Finger = Pair.Value;
            Sample.bandTouched |= Finger.bCanDriveFromBand && Finger.Role == EPhoneTouchRole::BandPending;
        }
        Sample.reduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
        CueChrome = Owner->StepTouchPhoneCues(CueState, Sample);
    }

    cueSlate::FFrame MakeCueFrame(const FTouchView& View, const touch::Layout& Layout) const
    {
        cueSlate::FFrame Frame;
        const float Scale = Layout.StickRadius() / 60.f;
        Frame.View = {Layout.Frame(), Layout.UseCentre(), View.BringBackBand(Layout), View.Phone.Body, View.Phone.Glass,
            Layout.RightInset(), 36.f * Scale, Layout.UseHitRadius(), Scale, View.Display.IsLarge()};
        Frame.Chrome = CueChrome;
        Frame.Language = FrontRoomsPhoneText::Language();
        Frame.PixelsPerPoint = View.Display.PixelsPerPoint;
        return Frame;
    }

    void ShowHud(AFrontRoomsCampaignController& Player, const AFrontRoomsProceduralPreviewCharacter& Pawn,
        const touch::Layout& Layout, const touch::StickFrame& Motion, const FFrontRoomsTouchUsePresentation& Prompt,
        const cueSlate::FFrame& PhoneCues, const FrontRoomsTouchDisplay::FControlPreferences& Preferences,
        const AFrontRoomsProceduralWorld& Runtime)
    {
        auto* Local = Player.GetLocalPlayer();
        UGameViewportClient* Viewport = Local ? Local->ViewportClient.Get() : nullptr;
        if (!Viewport || !FSlateApplication::IsInitialized() || !FApp::CanEverRender())
        {
            DetachHud();
            return;
        }
        if (!TouchHud || HudViewport.Get() != Viewport || HudPlayer.Get() != Local)
        {
            DetachHud();
            TouchHud = SNew(SFrontRoomsTouchHud).PhoneCuePainter(CuePainter);
            Viewport->AddViewportWidgetForPlayer(Local, TouchHud.ToSharedRef(), 32);
            HudViewport = Viewport;
            HudPlayer = Local;
        }

        const float Now = Player.GetWorld()->GetRealTimeSeconds();
        const bool bShowControls = !bExternal;
        HudAlpha.Retarget(Now, bShowControls ? 1.f : 0.f, bShowControls ? .18f : .12f,
            bShowControls ? hud::Ease::CubicOut : hud::Ease::CubicIn);
        OutsideInspect.Retarget(Now, Prompt.bInspect ? 0.f : 1.f, Prompt.bInspect ? .12f : .18f,
            Prompt.bInspect ? hud::Ease::CubicIn : hud::Ease::CubicOut);
        FFrontRoomsTouchHudFrame Frame;
        Frame.HudAlpha = HudAlpha.At(Now);
        Frame.OutsideInspect = OutsideInspect.At(Now);
        Frame.UseVerb = Prompt.Verb;
        Frame.bLocalizedVerb = Prompt.bLocalizedVerb;
        Frame.PointScale = PhoneCues.PixelsPerPoint;
        Frame.PhoneCues = PhoneCues;
        if (PhoneCues.Chrome.edge.hit)
        {
            const auto Centre = CuePainter->Measure(PhoneCues).edgeBars[1].centre;
            Frame.PhoneGroove = FVector2D(Centre.x, Centre.y);
        }
        Frame.bInspect = Prompt.bInspect;
        Frame.ReadTerminal = Runtime.GetReadTerminal();
        const auto Reading = Pawn.VisibleLandingTranscript();
        if (Pawn.OffersLandingTranscript())
        {
            const auto TextLayout = FrontRoomsLandingTranscript::Layout(LastViewport, Layout);
            if (bShowControls)
            {
                Frame.LandingTextCentre = FVector2D(TextLayout.Chip.x, TextLayout.Chip.y);
                Frame.LandingTextLabel = FText::FromString(FrontRoomsPhoneText::Translate(TEXT("TEXT"), FrontRoomsPhoneText::Language()));
                Frame.bLandingTextOn = Reading.IsValid();
            }
            PresentTranscript(*Viewport, *Local, TextLayout.Panel, Layout.Frame(), Reading);
        }
        else if (TranscriptCanvas) TranscriptCanvas->SetVisibility(EVisibility::Collapsed);
        if (!Pawn.HasLandingRead() && PresentedTranscript.IsValid())
        {
            PresentedTranscript.Reset();
            TranscriptScroll->ClearChildren();
        }
        auto& Controls = Frame.Controls;
        // The controller may paint the new contact before the pawn has submitted its first movement frame.
        Controls.origin = MoveFinger.IsSet() ? Stick.ContactOrigin() : Motion.origin;
        Controls.thumb = Motion.thumb;
        Controls.now = Now;
        Controls.delta = static_cast<float>(FApp::GetDeltaTime());
        Controls.runReach = Motion.runReach;
        Controls.holdProgress = Prompt.Progress;
        Controls.touched = MoveFinger.IsSet() && !Prompt.bInspect;
        Controls.running = Motion.running;
        Controls.winded = Pawn.IsPlayerWinded();
        Controls.slow = Motion.gait == frontrooms::migration::PlayerGait::Slow;
        Controls.reduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
        Controls.runWithStick = Preferences.bRunWithStick;
        Controls.opacityPercent = float(Preferences.OpacityPercent);
        Controls.useVisible = Prompt.IsVisible();
        Controls.useHeld = Use.IsHeld();
        Controls.useHold = Prompt.bHold;
        Controls.useRefused = Prompt.bRefused;

        Frame.StickHintOwner = CueOwner(&Player);
        Frame.bStickBodyDoors = Runtime.bBodyDoors;
        if (const auto* Mode = Player.GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>())
            Frame.bStickCaptions = Mode->AreSoundCaptionsEnabled();
        auto& Slot = Frame.StickHintInput;
        Slot.now = Now;
        Slot.scale = Layout.StickRadius() / 60.f;
        Slot.touched = Controls.touched;
        Slot.running = Controls.running;
        Slot.runReach = Controls.runReach;
        Slot.winded = Controls.winded;
        Slot.slow = Controls.slow;
        Slot.reduced = Controls.reduced;
        Slot.runWithStick = Controls.runWithStick;
        Slot.relayReleased = bStickRelayReleased;
        const auto* Phone = ActivePhone.Get();
        Slot.phoneRaised = Phone && Phone->IsRaised();

        // Between samples the real pawn has resolved its movement, including wall contact. Use game time for learning.
        const double GameSeconds = Player.GetWorld()->GetTimeSeconds();
        const FVector Feet = Pawn.GetActorLocation();
        if (LastStickFeet && GameSeconds > LastStickGameSeconds && !Player.GetWorld()->IsPaused() && !Prompt.bInspect)
        {
            Slot.delta = float(GameSeconds - LastStickGameSeconds);
            Slot.creepCounts = Pawn.GetPlayerGait() == frontrooms::migration::PlayerGait::Slow && !Controls.winded &&
                (Feet - *LastStickFeet).Size2D() >= frontrooms::migration::stick_hints::MinCreepCmPerSecond * Slot.delta;
        }
        LastStickFeet = Feet;
        LastStickGameSeconds = GameSeconds;
        if (!Controls.runWithStick)
        {
            for (const auto& Pair : Fingers)
                Controls.runPressed |= Pair.Value.Role == EPhoneTouchRole::Run && !Pair.Value.bButtonCancelled;
        }

        TouchHud->Present(Layout, Frame);
        bOwnsPrompt = TouchHud->IsShowingActionPrompt();
    }

    static FSlateFontInfo TranscriptFont(FStringView Language, bool bHeading)
    {
        const TCHAR* Face = bHeading ? TEXT("IBMPlexMono-Regular.ttf") : TEXT("SourceSerif4-Variable.ttf");
        if (Language == TEXTVIEW("zh-Hans")) Face = TEXT("NotoSerifSC-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hant")) Face = TEXT("NotoSerifTC-Regular.otf");
        if (Language == TEXTVIEW("ja")) Face = TEXT("NotoSerifJP-Regular.otf");
        if (Language == TEXTVIEW("ko")) Face = TEXT("NotoSerifKR-Regular.otf");
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() /
            TEXT("FrontRooms/RuntimeData/Fonts") / Face);
        const float Size = bHeading ? 11.f : 17.f;
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
        auto& Font = TranscriptFonts.FindOrAdd(Path);
        if (!Font) Font = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        return FSlateFontInfo(Font, Size);
    }

    void PresentTranscript(UGameViewportClient& Viewport, ULocalPlayer& Local, transcript::Rect Panel, Point Frame,
        TSharedPtr<const FFrontRoomsLandingTranscript> Reading)
    {
        if (!Reading || Panel.top <= Panel.bottom || Panel.right <= Panel.left || Frame.x <= 0.f || Frame.y <= 0.f)
        {
            if (TranscriptCanvas) TranscriptCanvas->SetVisibility(EVisibility::Collapsed);
            return;
        }
        if (!TranscriptCanvas)
        {
            TranscriptCanvas = SNew(SConstraintCanvas);
            TranscriptCanvas->AddSlot().Expose(TranscriptSlot).Offset(FMargin(0.f))
            [
                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                .BorderBackgroundColor(FLinearColor(.004f, .004f, .004f, .97f)).Padding(16.f)
                [
                    SAssignNew(TranscriptScroll, SScrollBox)
                    .ScrollBarVisibility(EVisibility::Collapsed)
                    .AllowOverscroll(EAllowOverscroll::No)
                ]
            ];
            Viewport.AddViewportWidgetForPlayer(&Local, TranscriptCanvas.ToSharedRef(), 31);
        }
        TranscriptCanvas->SetVisibility(EVisibility::HitTestInvisible);
        TranscriptSlot->SetAnchors(FAnchors(Panel.left / Frame.x, 1.f - Panel.top / Frame.y,
            Panel.right / Frame.x, 1.f - Panel.bottom / Frame.y));
        if (PresentedTranscript == Reading) return;
        PresentedTranscript = MoveTemp(Reading);
        TranscriptScroll->ClearChildren();
        TranscriptScroll->ScrollToStart();
        const auto Body = TranscriptFont(PresentedTranscript->Language, false);
        const auto Heading = TranscriptFont(PresentedTranscript->Language, true);
        for (const auto& Line : PresentedTranscript->Lines)
        {
            const bool bHeading = Line.Kind == transcript::LineKind::Heading;
            const bool bGlow = Line.Kind == transcript::LineKind::Phosphor;
            const FLinearColor Ink = bGlow ? FLinearColor(.68f, .86f, .56f) : FLinearColor(.92f, .89f, .81f);
            TranscriptScroll->AddSlot().Padding(0.f, bHeading ? 8.f : 0.f, 0.f, 4.f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, bGlow ? 6.f : 0.f, 0.f)
                [
                    SNew(SBox).WidthOverride(bGlow ? 2.f : 0.f)
                    [
                        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                        .BorderBackgroundColor(Ink).Padding(0.f)
                    ]
                ]
                + SHorizontalBox::Slot().FillWidth(1.f)
                [
                    SNew(STextBlock).Font(bHeading ? Heading : Body)
                    .Text(FText::FromString(bHeading ? Line.Text.ToUpper() : Line.Text)).AutoWrapText(true)
                    .ColorAndOpacity(Ink)
                ]
            ];
        }
    }

    bool AcceptViewport(const FrontRoomsTouchDisplay::FViewport& Viewport)
    {
        if (LastViewport.Points.GetMin() > 0. && LastViewport != Viewport) Cancel();
        LastViewport = Viewport;
        return Viewport.Points.GetMin() > 0.;
    }

    void EndGameplay()
    {
        const bool bReleaseUse = Use.End();
        if (auto* Pawn = ActivePawn.Get())
        {
            Pawn->SetTouchLocomotion({}, false);
            if (bReleaseUse) Pawn->SendUseTouch(false);
        }
        Stick.Cancel();
        LastMotion = {};
        MoveFinger.Reset();
        UseFinger.Reset();
        bRunReleased = false;
    }

    void InvalidateStrokes(UFrontRoomsPlayerPhoneComponent& Phone, UFrontRoomsPhoneVisualsComponent& Visuals)
    {
        Phone.EndPhoneTouch();
        Visuals.CancelPhoneScreenTouch();
        for (auto& Pair : Fingers)
        {
            const auto Role = Pair.Value.Role;
            if (Role != EPhoneTouchRole::Look && Role != EPhoneTouchRole::Move && Role != EPhoneTouchRole::Use &&
                Role != EPhoneTouchRole::Run && Role != EPhoneTouchRole::Pause)
                Pair.Value.Role = EPhoneTouchRole::Inert;
        }
        Driver.Reset();
        Hold.Reset();
        Screen.Reset();
        Pinch.Reset();
        PoseRevision = Phone.GetPhonePoseRevision();
    }

    static FVector2D ShareOf(Point At, Point Frame)
    {
        return FVector2D(At.x / FMath::Max(1.f, Frame.x), 1.f - At.y / FMath::Max(1.f, Frame.y));
    }

    static void LookBy(APlayerController& Player, Point Delta)
    {
        if (Player.IsLookInputIgnored() || (Player.GetWorld() && Player.GetWorld()->IsPaused())) return;
        if (auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn()))
        {
            const auto Speed = FrontRoomsTouchDisplay::ControlPreference(FrontRoomsTouchDisplay::EControlPreference::LookSpeed);
            const auto Degrees = touch::LookDegrees(Delta, float(Speed), Pawn->IsLookPitchInverted());
            Pawn->AddTouchLook({Degrees.x, Degrees.y});
        }
    }

    void TakeLook(APlayerController& Player, FTouchId Id, FPhoneFinger& F, Point At, float Now, const touch::Layout& Layout)
    {
        // Preserve the displacement held while the gesture was undecided.
        if (Look || !Layout.InLookZone(F.Start))
        {
            F.Role = EPhoneTouchRole::Inert;
            return;
        }
        F.bLookMoved = F.Role == EPhoneTouchRole::RaisedPending || F.Role == EPhoneTouchRole::BandPending;
        F.Role = EPhoneTouchRole::Look;
        Look = Id;
        LookBy(Player, At - F.Start);
        F.TraceX.Clear();
        F.TraceX.Add(Now, At.x);
    }

    bool Begin(APlayerController& Player, AFrontRoomsProceduralPreviewCharacter& Pawn, UFrontRoomsPlayerPhoneComponent& Phone,
        UFrontRoomsPhoneVisualsComponent& Visuals, FTouchId Id, Point At, float Now,
        const FTouchView& View, const touch::Layout& Layout, bool bCloseUp,
        const FFrontRoomsTouchUsePresentation& Prompt)
    {
        const auto& G = View.Phone;
        FPhoneFinger F;
        F.Start = F.Last = At;
        F.At = Now;
        const float Lift = Phone.GetLift();
        if (!Phone.IsRaised() && Phone.UsesAsideLift() && Lift > 0.f && Lift < 1.f)
        {
            const float Shift = (1.f - Lift) * G.Travel;
            F.bStartedOnDepartingBody = At.x >= G.Body.left + Shift && At.x <= G.Body.right + Shift && At.y <= G.Body.top;
        }
        bool bCompany = false;
        for (const auto& Pair : Fingers) bCompany |= Pair.Value.IsPhoneCompany();
        F.Entry = Visuals.ClassifyPhoneTouch(G, At, F.Cone);
        if (!Layout.InLookZone(At) && F.Entry == Region::None) bExternal = false;
        // The band brings the phone back. Before the player has one, a finger there looks round, as it does beside it.
        const bool bInBand = Phone.IsActive() && View.BringBackBand(Layout).Contains(At);
        bool bMarkHit = false;
        if (!Prompt.bInspect && !bExternal)
        {
            const auto Placement = CuePainter->Measure(MakeCueFrame(View, Layout));
            if (F.Entry == Region::Plastic && CueChrome.aside.hit && Placement.asideHit.Contains(At))
                F.Entry = Region::Cue;
            if (!Phone.IsRaised() && Phone.IsLiveForPhone() && (CueChrome.edge.hit || Phone.UsesPhoneByTap()))
                bMarkHit = Placement.edgeTap.Contains(At);
        }
        if (Prompt.bInspect && touch::InCircle(Layout.InspectBackCentre(), Layout.UseHitRadius(), At))
        {
            F.Role = EPhoneTouchRole::InspectBack;
            F.bPhoneBack = Prompt.bPhoneBack;
        }
        else if (Pawn.OffersLandingTranscript() && touch::InSquare(
            FrontRoomsLandingTranscript::Layout(LastViewport, Layout).Chip, transcript::ChipHit, At))
            F.Role = EPhoneTouchRole::LandingText;
        else if (Pawn.VisibleLandingTranscript() && FrontRoomsLandingTranscript::Layout(LastViewport, Layout).Panel.Contains(At))
            F.Role = EPhoneTouchRole::LandingTextScroll;
        else if (Pawn.HasLandingRead() && !bInBand) F.Role = EPhoneTouchRole::LandingReadTap;
        else if (Pawn.IsReadingTerminal()) F.Role = EPhoneTouchRole::Terminal;
        else if (Prompt.bInspect && !Prompt.bPhoneBack && !bCloseUp) return false;
        else if (!bCloseUp && touch::InSquare(Layout.PauseCentre(), touch::Layout::PauseHitSize, At))
        {
            F.Role = EPhoneTouchRole::Pause;
        }
        else if (F.Entry != Region::None)
        {
            const bool bOnGlass = F.Entry == Region::Glass || F.Entry == Region::Margin || F.Entry == Region::Plan;
            F.Slop = bOnGlass ? G.Slop : PlasticSlop;
            F.Role = bOnGlass && (bCompany || F.Entry == Region::Plan) ? EPhoneTouchRole::Screen : EPhoneTouchRole::RaisedPending;
            if (bOnGlass && !Screen && Visuals.BeginPhoneScreenTouch(G, At)) Screen = Id;
            else if (F.Entry == Region::Plan && Screen && !Pinch)
            {
                if (auto* Other = Fingers.Find(*Screen); Other && Other->Entry == Region::Plan)
                {
                    Pinch = Id;
                    PinchSpread = (Other->Last - At).Magnitude();
                    Other->bWasPinch = F.bWasPinch = true;
                }
            }

            if (bCompany)
            {
                for (auto& Pair : Fingers)
                {
                    auto& Previous = Pair.Value;
                    if (Previous.Role != EPhoneTouchRole::RaisedPending) continue;
                    if (Previous.Entry == Region::Glass || Previous.Entry == Region::Margin)
                    {
                        Previous.Role = EPhoneTouchRole::Screen;
                        if (Screen == Pair.Key) Visuals.MovePhoneScreenTouch(G, Previous.Last);
                    }
                    else TakeLook(Player, Pair.Key, Previous, Previous.Last, Now, Layout);
                }
                if (!bOnGlass) F.Role = EPhoneTouchRole::Inert;
            }
        }
        else if (!bCloseUp && !Phone.IsRaised() && !UseFinger &&
            touch::InCircle(Layout.UseCentre(), Layout.UseHitRadius(), At) && Use.Begin(At, Prompt.IsVisible() || Pawn.CanPressUseWithTouch()))
        {
            F.Role = EPhoneTouchRole::Use;
            UseFinger = Id;
        }
        else if (!bCloseUp && !View.Preferences.bRunWithStick &&
            touch::InCircle(Layout.RunCentre(), Layout.RunHitRadius(), At))
        {
            F.Role = EPhoneTouchRole::Run;
        }
        else if (!Phone.IsRaised() && (bInBand || bMarkHit))
        {
            F.Band = bCloseUp ? BandKind::CloseUp : Phone.IsDocked() ? BandKind::Dock : BandKind::Play;
            bool bPending = false;
            for (const auto& Pair : Fingers) bPending |= Pair.Value.Role == EPhoneTouchRole::BandPending;
            if (Driver || Hold || bPending) F.Role = EPhoneTouchRole::Inert;
            else if (ClassifyBand({}, 0.f, Now - LookLiftAt, LookLiftSpeed, Look.IsSet()) == Verdict::Look)
                TakeLook(Player, Id, F, At, Now, Layout);
            else if (bInBand && bMarkHit && Phone.UsesPhoneByTap() && Phone.UsesHoldToRaise())
            {
                F.Role = EPhoneTouchRole::Hold;
                Hold = Id;
                Pawn.SendPhoneTouchButton(true);
                PoseRevision = Phone.GetPhonePoseRevision();
            }
            else
            {
                F.Role = EPhoneTouchRole::BandPending;
                F.bPhoneMark = bMarkHit;
                F.bCanDriveFromBand = bInBand;
            }
        }
        else if (!bCloseUp && !MoveFinger && Layout.InMoveZone(At))
        {
            F.Role = EPhoneTouchRole::Move;
            MoveFinger = Id;
            Stick.Begin(Layout, At, View.Preferences.bFloatingStick, false);
        }
        else if (!bCloseUp && Layout.InLookZone(At))
            TakeLook(Player, Id, F, At, Now, Layout);
        else return false;

        // Start the least-squares trace at the actual touch-down.
        if (F.Role != EPhoneTouchRole::Look) F.TraceX.Add(Now, At.x);
        const bool bUseTouch = UseFinger == Id;
        const bool bBackTouch = F.Role == EPhoneTouchRole::InspectBack;
        Fingers.Add(Id, MoveTemp(F));
        if (bUseTouch || bBackTouch)
            FrontRoomsMobileHaptics::Play(Pawn.GetWorld(), FrontRoomsMobileHaptics::FMoment::Use);
        if (bUseTouch) Pawn.SendUseTouch(true);
        return true;
    }

    void Move(APlayerController& Player, AFrontRoomsProceduralPreviewCharacter& Pawn, UFrontRoomsPlayerPhoneComponent& Phone,
        UFrontRoomsPhoneVisualsComponent& Visuals, FTouchId Id, FPhoneFinger& F, Point At, float Now,
        const FFrontRoomsPhoneTouchGeometry& G, const touch::Layout& Layout)
    {
        if (F.Role == EPhoneTouchRole::Inert || F.Role == EPhoneTouchRole::Hold) return;
        const Point Previous = F.Last;
        F.Last = At;
        if (F.Role == EPhoneTouchRole::Move)
        {
            Stick.Move(At);
            return;
        }
        if (F.Role == EPhoneTouchRole::Use)
        {
            const auto Degrees = Use.Move(At, 100.f, false);
            Pawn.AddTouchLook({Degrees.x, Degrees.y});
            return;
        }
        if (F.Role == EPhoneTouchRole::Run)
        {
            F.bButtonCancelled |= !touch::InCircle(Layout.RunCentre(), Layout.RunHitRadius() + touch::Layout::ButtonCancelSlop, At);
            return;
        }
        if (F.Role == EPhoneTouchRole::LandingText)
        {
            F.bButtonCancelled |= !touch::InSquare(FrontRoomsLandingTranscript::Layout(LastViewport, Layout).Chip,
                transcript::ChipHit + touch::Layout::ButtonCancelSlop, At);
            return;
        }
        if (F.Role == EPhoneTouchRole::LandingTextScroll)
        {
            if (TranscriptScroll && Pawn.VisibleLandingTranscript())
                TranscriptScroll->SetScrollOffset(FMath::Clamp(
                    TranscriptScroll->GetScrollOffset() + At.y - Previous.y, 0.f, TranscriptScroll->GetScrollOffsetOfEnd()));
            return;
        }
        if (F.Role == EPhoneTouchRole::LandingReadTap)
        {
            F.bButtonCancelled |= (At - F.Start).Magnitude() > 8.f;
            return;
        }
        if (F.Role == EPhoneTouchRole::InspectBack)
        {
            F.bButtonCancelled |= !touch::InCircle(Layout.InspectBackCentre(), Layout.UseHitRadius() + touch::Layout::ButtonCancelSlop, At);
            return;
        }
        if (F.Role == EPhoneTouchRole::Pause)
        {
            F.bButtonCancelled |= !touch::InSquare(Layout.PauseCentre(), touch::Layout::PauseHitSize + touch::Layout::ButtonCancelSlop, At);
            return;
        }
        if (F.Role == EPhoneTouchRole::Screen)
        {
            if (Pinch && Screen && (Screen == Id || Pinch == Id))
            {
                const auto* Other = Fingers.Find(Screen == Id ? *Pinch : *Screen);
                if (Other && (At - F.Start).Magnitude() > F.Slop && PinchSpread > 1.f)
                {
                    const float Spread = (At - Other->Last).Magnitude();
                    const float Ratio = Spread / PinchSpread;
                    if (Ratio > 1.35f || Ratio < .74f)
                    {
                        Visuals.HandleRecordWheel(Ratio > 1.35f ? 1 : -1);
                        PinchSpread = Spread;
                    }
                }
            }
            else if (Screen == Id) Visuals.MovePhoneScreenTouch(G, At);
            return;
        }
        F.TraceX.Add(Now, At.x);
        if (F.Role == EPhoneTouchRole::Look)
        {
            F.bLookMoved |= touch::LengthSquared(At - F.Start) > 8.f * 8.f;
            if (Look == Id) LookBy(Player, At - Previous);
            return;
        }
        if (F.Role == EPhoneTouchRole::RaisedPending || F.Role == EPhoneTouchRole::BandPending)
        {
            const bool bBand = F.Role == EPhoneTouchRole::BandPending;
            const Point Delta = At - F.Start;
            const Verdict Resolved = bBand ? ClassifyBand(Delta, Now - F.At, 1e6f, 0.f, false) :
                ClassifyUp(F.Entry, Delta, Now - F.At, F.Slop, F.TraceX.Speed(Now, DeliberateWindow), F.Cone, false);
            if (Resolved == Verdict::Pending) return;
            if (Resolved == Verdict::Push || (Resolved == Verdict::BringBack && F.bCanDriveFromBand))
            {
                if (Driver) { F.Role = EPhoneTouchRole::Inert; return; }
                F.Role = EPhoneTouchRole::Drive;
                F.bAside = Resolved == Verdict::Push;
                F.StartLift = F.bAside ? 1.f : Phone.GetLift();
                Driver = Id;
                if (Screen == Id)
                {
                    Visuals.CancelPhoneScreenTouch();
                    Screen.Reset();
                }
            }
            else if (Screen == Id)
            {
                F.Role = EPhoneTouchRole::Screen;
                Visuals.MovePhoneScreenTouch(G, At);
                return;
            }
            else
            {
                TakeLook(Player, Id, F, At, Now, Layout);
                return;
            }
        }

        if (Driver != Id) return;
        const float Distance = F.DistanceAt(At);
        const float PointOfCommit = CommitPoint(G.Travel);
        if (!F.bPassedCommitDetent && Distance >= PointOfCommit)
        {
            F.bPassedCommitDetent = true;
            FrontRoomsMobileHaptics::Play(Pawn.GetWorld(), FrontRoomsMobileHaptics::FMoment::PhoneCommit);
        }
        else if (F.bPassedCommitDetent && Distance < PointOfCommit - 8.f)
            F.bPassedCommitDetent = false;
        if (F.MovesPhone()) Phone.DrivePhoneTouch(DriveLift(F.StartLift, Distance, F.Slop, G.Travel, F.bAside));
        if (!F.bAside && F.Band != BandKind::CloseUp && Phone.UsesHoldToRaise() && Distance >= CommitPoint(G.Travel))
        {
            Commit(Pawn, Phone, F, Now, G.Travel);
            F.Role = EPhoneTouchRole::Hold;
            Hold = Id;
        }
        else if (F.bAside && EdgeCommit(Distance, G.Frame.x - At.x))
        {
            Commit(Pawn, Phone, F, Now, G.Travel);
            F.Role = EPhoneTouchRole::Inert;
        }
    }

    void Commit(AFrontRoomsProceduralPreviewCharacter& Pawn, UFrontRoomsPlayerPhoneComponent& Phone,
        FPhoneFinger& F, float Now, float Travel)
    {
        Driver.Reset();
        if (!F.bPassedCommitDetent)
            FrontRoomsMobileHaptics::Play(Pawn.GetWorld(), FrontRoomsMobileHaptics::FMoment::PhoneCommit);
        F.bPassedCommitDetent = true;
        bool bCommitted = false;
        if (F.MovesPhone())
            bCommitted = Phone.CommitPhoneTouch(!F.bAside, F.SpeedAt(Now), Travel);
        else
        {
            const bool bWasRaised = Phone.IsRaised();
            Pawn.SendPhoneTouchButton(true);
            bCommitted = !bWasRaised && Phone.IsRaised();
        }
        if (bCommitted && WantsTouchControls())
        {
            if (auto* Owner = CueOwner(Cast<APlayerController>(Pawn.GetController())))
                Owner->TouchPhoneStrokeCommitted(F.bAside ? cues::Stroke::SetAside : cues::Stroke::ReturnFromBand);
        }
        PoseRevision = Phone.GetPhonePoseRevision();
    }

    void End(AFrontRoomsProceduralPreviewCharacter& Pawn, UFrontRoomsPlayerPhoneComponent& Phone,
        UFrontRoomsPhoneVisualsComponent& Visuals, FTouchId Id, FPhoneFinger& F, Point At, float Now,
        const FFrontRoomsPhoneTouchGeometry& G, const touch::Layout& Layout)
    {
        if (MoveFinger == Id)
        {
            MoveFinger.Reset();
            Stick.End();
        }
        if (UseFinger == Id)
        {
            UseFinger.Reset();
            const auto Degrees = Use.Move(At, 100.f, false);
            Pawn.AddTouchLook({Degrees.x, Degrees.y});
            if (Use.End()) Pawn.SendUseTouch(false);
        }
        if (F.Role == EPhoneTouchRole::LandingText && !F.bButtonCancelled &&
            touch::InSquare(FrontRoomsLandingTranscript::Layout(LastViewport, Layout).Chip,
                transcript::ChipHit + touch::Layout::ButtonCancelSlop, At))
            Pawn.ToggleLandingTranscript();
        if (F.Role == EPhoneTouchRole::LandingReadTap && !F.bButtonCancelled &&
            Now - F.At <= .22f && (At - F.Start).Magnitude() <= 8.f)
            Pawn.ToggleLandingFullView();
        if (F.Role == EPhoneTouchRole::Terminal)
        {
            // A tap, or a swipe along its main axis: up or to the left is the next page. Anything between does nothing.
            const Point Across = At - F.Start;
            const float Held = Now - F.At;
            const auto Frame = Layout.Frame();
            if (Held <= .22f && Across.Magnitude() <= 8.f) Pawn.TouchTerminal(ShareOf(At, Frame), 0);
            else if (Held <= .35f && Across.Magnitude() >= 40.f)
                Pawn.TouchTerminal(ShareOf(F.Start, Frame), (FMath::Abs(Across.y) >= FMath::Abs(Across.x) ? Across.y > 0.f : Across.x < 0.f) ? 1 : -1);
        }
        if (F.Role == EPhoneTouchRole::InspectBack && !F.bButtonCancelled &&
            touch::InCircle(Layout.InspectBackCentre(), Layout.UseHitRadius() + touch::Layout::ButtonCancelSlop, At))
        {
            if (F.bPhoneBack) Visuals.HandleRecordBack();
            else Pawn.SendUseTouch(true);
        }
        if (F.Role == EPhoneTouchRole::Run && !F.bButtonCancelled &&
            touch::InCircle(Layout.RunCentre(), Layout.RunHitRadius() + touch::Layout::ButtonCancelSlop, At))
            bRunReleased = true;
        if (Driver == Id)
        {
            const bool bHoldToRaise = !F.bAside && F.Band != BandKind::CloseUp && Phone.UsesHoldToRaise();
            const float Speed = F.SpeedAt(Now);
            if (!bHoldToRaise && Release(F.DistanceAt(At), Speed, G.Travel, G.Frame.x - At.x, F.bAside).commit)
                Commit(Pawn, Phone, F, Now, G.Travel);
            else if (F.MovesPhone()) Phone.EndPhoneTouch(Speed, G.Travel);
            Driver.Reset();
        }
        if (Hold == Id)
        {
            Hold.Reset();
            Pawn.SendPhoneTouchButton(false);
            PoseRevision = Phone.GetPhonePoseRevision();
        }
        if (Pinch && Screen && (Screen == Id || Pinch == Id))
        {
            const FTouchId Remaining = Screen == Id ? *Pinch : *Screen;
            const auto* Other = Fingers.Find(Remaining);
            Visuals.CancelPhoneScreenTouch();
            Pinch.Reset();
            Screen.Reset();
            if (Other && Visuals.BeginPhoneScreenTouch(G, Other->Last)) Screen = Remaining;
        }
        else if (Screen == Id)
        {
            const bool bTap = !F.bWasPinch && (At - F.Start).Magnitude() <= F.Slop && Now - F.At < .5f;
            Visuals.EndPhoneScreenTouch(G, At, bTap);
            Screen.Reset();
        }
        const bool bTapOnMark = F.Role == EPhoneTouchRole::BandPending && F.bPhoneMark &&
            !Phone.IsRaised() && (At - F.Start).Magnitude() <= F.Slop && Now - F.At < .5f;
        const bool bTapOnPlastic = F.Role == EPhoneTouchRole::RaisedPending &&
            (F.Entry == Region::Plastic || F.Entry == Region::Cue) && Now - F.At < .5f;
        if (Phone.UsesPhoneByTap() && (bTapOnPlastic || (bTapOnMark && !Phone.UsesHoldToRaise())))
        {
            Pawn.SendPhoneTouchButton(true);
            Pawn.SendPhoneTouchButton(false);
            PoseRevision = Phone.GetPhonePoseRevision();
        }
        else if (bTapOnMark) CueState.TeachingMarkTapped();
        if ((F.Role == EPhoneTouchRole::Look || F.Role == EPhoneTouchRole::BandPending) &&
            !F.bPhoneMark && !F.bStartedOnDepartingBody && !Phone.IsRaised() &&
            touch::IsLookTap(F.Start, At, Now - F.At, F.bLookMoved, false))
        {
            const auto Frame = Layout.Frame();
            Pawn.TryTouchWorld({At.x / FMath::Max(1.f, Frame.x), At.y / FMath::Max(1.f, Frame.y)}, {Frame.x, Frame.y});
        }
        if (Look == Id)
        {
            LookLiftAt = Now;
            LookLiftSpeed = F.TraceX.Speed(Now, VelocityWindow);
            Look.Reset();
        }
    }
};

bool AFrontRoomsCampaignController::InputTouch(const FTouchId Id, const ETouchType::Type Type,
    const FVector2D& Location, const float Force, const uint64 Timestamp)
{
    const auto* World = GetWorld();
    const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
    const bool bTitleTouch = IsLocalController() && WantsTouchControls() && Mode && Mode->IsAtTitle();
    if (bTitleTouch || TitleFingers.Contains(Id))
    {
        if (bTitleTouch && Type == ETouchType::Began)
        {
            TitleInput = EFrontRoomsTitleInput::Touch;
            TitleFingers.Add(Id);
        }
        if (Type == ETouchType::Ended && TitleFingers.Remove(Id) > 0 && bTitleTouch)
            StartCampaign();
        return true;
    }

    if (!PhoneTouchInput) PhoneTouchInput = MakeShared<FFrontRoomsPhoneTouchInput>();
    if (PhoneTouchInput->Input(*this, Id, Type, Location)) return true;
    return Super::InputTouch(Id, Type, Location, Force, Timestamp);
}

void AFrontRoomsCampaignController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (PhoneTouchInput) PhoneTouchInput->Tick(*this);
}

bool AFrontRoomsCampaignController::InputKey(const FInputKeyEventArgs& Params)
{
    if (IsLocalController() && Params.Event == IE_Pressed && !Params.bIsTouchEvent)
        if (auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            Mode && Mode->HandleDesktopSettingsPreviewKey(Params.Key)) return true;
    if (IsLocalController() && WantsTouchControls())
    {
        if (!PhoneTouchInput) PhoneTouchInput = MakeShared<FFrontRoomsPhoneTouchInput>();
        PhoneTouchInput->ObservePhysicalInput(Params);
        if (Params.Event == IE_Pressed && (Params.Key == EKeys::T || Params.Key == EKeys::Gamepad_FaceButton_Top))
        {
            auto* Reader = Cast<AFrontRoomsProceduralPreviewCharacter>(GetPawn());
            if (Reader && Reader->ToggleLandingTranscript()) return true;
        }
    }
    if (IsLocalController() && !Params.bIsTouchEvent)
    {
        if (SettingsPadRelease.IsValid() && Params.Key == SettingsPadRelease)
        {
            if (Params.Event == IE_Repeat) return true;
            SettingsPadRelease = FKey();
            if (Params.Event == IE_Released) return true;
        }
        const auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        if (Mode && Mode->IsCampaignPaused() && Params.IsGamepad())
        {
            using namespace FrontRoomsDesktopPadBinding;
            // Slate owns these buttons during Settings, including the release after a board folds.
            if (Params.Key == Key(this, EAction::Use) || Params.Key == Key(this, EAction::Back)) return true;
        }
        if (auto* Camera = Cast<AFrontRoomsTitleCamera>(GetViewTarget()))
        {
            if (Params.Event == IE_Pressed && !Params.Key.IsAnalog() && !FrontRoomsTitleControlsLegend::IsHandsetButton(Params.Key))
            {
                TitleInput = Params.IsGamepad() ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse;
                if (!WantsTouchControls()) Camera->NotifyTitleControlPressed();
            }
            else if (Params.Event == IE_Axis && Params.IsGamepad() && FMath::Abs(Params.AmountDepressed) > .3f)
                TitleInput = EFrontRoomsTitleInput::Gamepad;
        }
    }
    return Super::InputKey(Params);
}

EFrontRoomsTitleInput AFrontRoomsCampaignController::GetTitleInput() const
{
    return TitleInput.Get(WantsTouchControls() ? EFrontRoomsTitleInput::Touch : EFrontRoomsTitleInput::KeyboardMouse);
}

void AFrontRoomsCampaignController::SubmitGameplayTouchFrame(AFrontRoomsProceduralPreviewCharacter& ControlledCharacter)
{
    if (!PhoneTouchInput && WantsTouchControls()) PhoneTouchInput = MakeShared<FFrontRoomsPhoneTouchInput>();
    if (PhoneTouchInput) PhoneTouchInput->SubmitGameplay(*this, ControlledCharacter);
}

bool AFrontRoomsCampaignController::UsesHandsetPad() const
{
    return WantsTouchControls() && PhoneTouchInput && PhoneTouchInput->HasExternalPad();
}

bool AFrontRoomsCampaignController::UsesHandsetTouchLayout() const
{
    return WantsTouchControls() && (!PhoneTouchInput || !PhoneTouchInput->HasExternalInput());
}

bool AFrontRoomsCampaignController::UsesTouchActionPrompt() const
{
    return PhoneTouchInput && PhoneTouchInput->UsesTouchPrompt();
}

#if WITH_DEV_AUTOMATION_TESTS
const SFrontRoomsTouchHud* AFrontRoomsCampaignController::GetTouchHudForTest() const
{
    return PhoneTouchInput ? PhoneTouchInput->GetHud() : nullptr;
}
#endif

void AFrontRoomsCampaignController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (PhoneTouchInput)
    {
        PhoneTouchInput->Cancel();
        PhoneTouchInput->DetachHud();
        PhoneTouchInput.Reset();
    }
    Super::EndPlay(Reason);
}

void AFrontRoomsCampaignController::FlushPressedKeys()
{
    TitleFingers.Reset();
    if (PhoneTouchInput) PhoneTouchInput->Cancel();
    Super::FlushPressedKeys();
}

bool AFrontRoomsProceduralPreviewCharacter::CanRecallPhoneFromTouchCloseUp() const
{
    return static_cast<bool>(LostRead);
}

void AFrontRoomsProceduralPreviewCharacter::SendPhoneTouchButton(bool bPressed)
{
    if (bPressed) PressPhoneInput(EKeys::Invalid);
    else ReleasePhoneInput(EKeys::Invalid);
}

FFrontRoomsTouchUsePresentation AFrontRoomsProceduralPreviewCharacter::QueryTouchHudUse() const
{
    auto* Runtime = RuntimeForPlayer();
    auto* Player = Cast<APlayerController>(GetController());
    if (!Runtime || !Player || Runtime->IsRelayCaught() || ActiveVault) return {};
    const auto* Phone = Runtime->GetPhone();
    const auto* Gate = Runtime->GetReception();
    const auto* Exit = Runtime->GetExitInteraction();
    if (!Phone || !Gate || !Exit) return {};

    const auto* Station = Runtime->GetOpeningStation();
    const auto* Tv = Station ? Station->Television.Get() : nullptr;
    const bool bPhoneReader = PhoneVisuals && PhoneVisuals->IsReaderOpen();
    if (Gate->IsCloseUpOpen() || DoorPeek.IsOpen() || LostRead || IsReadingCharger() || (Tv && Tv->IsWatching()) || bPhoneReader || IsReadingTerminal())
    {
        const FText Back = FText::FromString(FrontRoomsPhoneText::Translate(TEXT("BACK"), FrontRoomsPhoneText::Language()));
        return {Back, 0.f, false, false, true, bPhoneReader};
    }
    if (!Phone->IsLiveForTouch() || Phone->IsRaised() || Gate->IsShowingKeyTurn() || Exit->IsUnlockInProgress())
        return {};

    const FVector Eye = FrontRoomsCamera->GetComponentLocation();
    const FVector Facing = FrontRoomsCamera->GetForwardVector();
    FHitResult Hit;
    const auto* Door = AimDoor(Eye, Facing, Hit);
    if (!DoorPeek.IsPresenting() && AimDoorPeek(*Runtime,Eye,Facing,Hit))
        return {NSLOCTEXT("FrontRoomsTouchHud","Peek","PEEK")};
    const auto* HitComponent = Hit.GetComponent();
    const auto Locked = [](bool bHasKey)
    {
        return FFrontRoomsTouchUsePresentation{bHasKey ? NSLOCTEXT("FrontRoomsTouchHud", "Unlock", "UNLOCK") :
            NSLOCTEXT("FrontRoomsTouchHud", "Locked", "LOCKED"), 0.f, false, !bHasKey};
    };
    const FText Take = NSLOCTEXT("FrontRoomsTouchHud", "Take", "TAKE");
    const FText Read = NSLOCTEXT("FrontRoomsTouchHud", "Read", "READ");

    if (Door && Door->IsBroken())
        return {Door->IsBrokenTouchFeedbackActive() ? NSLOCTEXT("FrontRoomsTouchHud", "WontShut", "WON'T SHUT") :
            NSLOCTEXT("FrontRoomsTouchHud", "Broken", "BROKEN")};
    if (!Exit->DescribeAim(Eye, Hit).IsEmpty())
        return Door ? Locked(Exit->HasStairKey()) : FFrontRoomsTouchUsePresentation{Take};
    if (Gate->IsActive() && HitComponent && Hit.Distance <= 240.f)
    {
        if (Door && Gate->IsDoorLocked(Door->GetEdgeKey())) return Locked(Gate->HasKey());
        if (Station && HitComponent == Station->PlacardTarget.Get() && Gate->GetPlanTexture() &&
            !Runtime->RelayInterruptsWatch()) return {Read};
        if (Station && HitComponent == Station->KeyTarget.Get() && !Gate->IsKeyTaken())
            return Gate->IsPlanRequiredForKey() ? FFrontRoomsTouchUsePresentation{} : FFrontRoomsTouchUsePresentation{Take};
    }
    if (const auto* Window = Cast<AFrontRoomsStreamedWindow>(Hit.GetActor()); Window &&
        Hit.Distance <= AFrontRoomsStreamedWindow::Reach && Window->AimTarget(HitComponent) != EFrontRoomsWindowTarget::None)
        return {bTapWindows ? NSLOCTEXT("FrontRoomsTouchHud", "Tap", "TAP") :
            NSLOCTEXT("FrontRoomsTouchHud", "Break", "BREAK"), VisibleWindowProgress, true};

    const double UseReach = Hit.bBlockingHit ? Hit.Distance : AFrontRoomsStreamedDoor::Reach;
    if (Runtime->IsRunSideDoorHit(HitComponent) || Runtime->FindTitleEntranceLeaf(Eye, Facing, UseReach)) return Locked(false);
    if (Runtime->AimLandingPrint(Eye, Facing, this) || Runtime->AimLostSheet(Eye, Facing)) return {Read};
    if (!AimingWindow.IsValid())
    {
        const auto Say = [](FStringView Words)
        {
            FFrontRoomsTouchUsePresentation Use{FText::FromString(FrontRoomsPhoneText::Translate(Words, FrontRoomsPhoneText::Language()))};
            Use.bLocalizedVerb = true;
            return Use;
        };
        if (const auto* Terminal = Runtime->AimOfficeTerminal(*Player, Eye, Facing))
        {
            return FStringView(Runtime->DescribeTerminalUse(*Terminal)) == TEXTVIEW("READ SCREEN") ? FFrontRoomsTouchUsePresentation{Read} :
                Say(TEXTVIEW("SIGN IN"));
        }
        if (Runtime->AimDeskPhone(Eye, Facing, this)) return Say(TEXTVIEW("TAKE"));
    }
    // Phone targets use the world HUD's resolved prompt after other aim targets have been handled.
    if (Gate->IsOverlayVisible() && FrontRoomsPhoneText::IsTakeChargerPrompt(Gate->GetPrompt()))
    {
        FFrontRoomsTouchUsePresentation Charger;
        Charger.Verb = FText::FromString(FrontRoomsPhoneText::Translate(TEXTVIEW("TAKE"), FrontRoomsPhoneText::Language()));
        Charger.bLocalizedVerb = true;
        return Charger;
    }
    return {};
}

bool AFrontRoomsProceduralPreviewCharacter::IsReadingTerminal() const
{
    const auto* Runtime = RuntimeForPlayer();
    return Runtime && Runtime->GetReadTerminal();
}

void AFrontRoomsProceduralPreviewCharacter::TouchTerminal(FVector2D Share, int32 Pages)
{
    const auto* Runtime = RuntimeForPlayer();
    if (auto* Terminal = Runtime ? Runtime->GetReadTerminal() : nullptr) Terminal->TouchScreen(Share, Pages);
}

bool AFrontRoomsProceduralPreviewCharacter::CanPressUseWithTouch() const
{
    const auto* Runtime = RuntimeForPlayer();
    const auto* Reception = Runtime ? Runtime->GetReception() : nullptr;
    if (DoorPeek.IsOpen()) return true;
    if (Runtime && !Runtime->IsRelayCaught() && !ActiveVault && !Runtime->GetPhone()->IsRaised())
    {
        const FVector Eye=FrontRoomsCamera->GetComponentLocation(), Forward=FrontRoomsCamera->GetForwardVector();
        FHitResult Hit;
        AimDoor(Eye,Forward,Hit);
        if (!DoorPeek.IsPresenting() && AimDoorPeek(*Runtime,Eye,Forward,Hit)) return true;
    }
    return Runtime && !Runtime->IsRelayCaught() && !ActiveVault && !Runtime->GetPhone()->IsRaised() &&
        Reception && Reception->IsOverlayVisible() && !Reception->GetPrompt().IsEmpty();
}

void AFrontRoomsProceduralPreviewCharacter::SendUseTouch(bool bPressed)
{
    if (!bPressed)
    {
        ReleasePreviewUse();
        return;
    }
    if (DoorPeek.IsPresenting())
    {
        DispatchPreviewUse(false);
        return;
    }
    const auto* Runtime = RuntimeForPlayer();
    if (auto* Terminal = Runtime ? Runtime->GetReadTerminal() : nullptr)
    {
        Terminal->CloseReader();
        return;
    }
    const auto* Reception = Runtime ? Runtime->GetReception() : nullptr;
    if (Runtime && !Runtime->GetPhone()->IsRaised() && !(Reception && Reception->IsCloseUpOpen()) &&
        !LostRead.IsValid() && !IsReadingCharger())
    {
        FHitResult Hit;
        auto* Door = AimDoor(FrontRoomsCamera->GetComponentLocation(), FrontRoomsCamera->GetForwardVector(), Hit);
        if (Door && Door->IsBroken())
        {
            Door->ReportBrokenTouchAttempt();
            return;
        }
    }
    DispatchPreviewUse(false);
}

void AFrontRoomsProceduralPreviewCharacter::TurnWithStick()
{
    const auto* Player = Cast<APlayerController>(GetController());
    const UPlayerInput* Input = Player ? Player->PlayerInput.Get() : nullptr;
    if (!Input) return;
    const FVector2D Turn = FrontRoomsLookPreferences::StickTurn(
        {Input->GetRawKeyValue(EKeys::Gamepad_RightX), Input->GetRawKeyValue(EKeys::Gamepad_RightY)});
    if (!Turn.IsZero()) AddTouchLook(Turn * FApp::GetDeltaTime());
}

void AFrontRoomsProceduralPreviewCharacter::AddTouchLook(FVector2D Degrees)
{
    if (HasLandingRead()) return;
    APlayerController* Player = Cast<APlayerController>(GetController());
    if (!Player || Player->IsLookInputIgnored() || !GetWorld() || GetWorld()->IsPaused() || Degrees.IsNearlyZero()) return;
    const float Scale = PreviewLookScale() / LookPreference;
    if (DoorPeek.Look(Degrees*Scale) || WindowGlassShot.CaptureLook(static_cast<float>((Degrees*Scale).Size()))) return;
    if (auto* Campaign = Cast<AFrontRoomsCampaignController>(Player))
        Campaign->RecordKeyTouchLook(Degrees * Scale);
    auto Facing = Player->GetControlRotation();
    Facing.Yaw += Degrees.X * Scale;
    Facing.Pitch = FMath::ClampAngle(Facing.Pitch + Degrees.Y * Scale, -89.f, 89.f);
    Player->SetControlRotation(Facing);
}
