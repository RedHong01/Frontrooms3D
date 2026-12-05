#include "FrontRoomsCampaign.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsLostHelpComponent.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStreamedWindow.h"
#include "FrontRoomsTouchHud.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"

namespace
{
    using namespace frontrooms::migration::phoneTouch;
    namespace touch = frontrooms::migration::touchGameplay;
    namespace hud = frontrooms::migration::touchHud;

    TAutoConsoleVariable<int32> TouchRunWithStick(TEXT("FrontRooms.Touch.RunWithStick"), 1,
        TEXT("1 runs beyond the touch stick; 0 uses the separate RUN button."));
    TAutoConsoleVariable<int32> TouchFloatingStick(TEXT("FrontRooms.Touch.FloatingStick"), 1,
        TEXT("1 starts the touch stick at the finger; 0 uses the fixed safe-area control."));

    TAutoConsoleVariable<int32> TouchHudPreview(TEXT("FrontRooms.Touch.HudPreview"), 0,
        TEXT("Enable the handheld touch HUD on desktop for the local viewport."));

    bool TouchHudRequested()
    {
        return PLATFORM_IOS || PLATFORM_ANDROID || TouchHudPreview.GetValueOnGameThread() != 0;
    }

    enum class EPhoneTouchRole : uint8
    {
        RaisedPending, Screen, BandPending, Drive, Hold, Look, Move, Use, Run, Pause, InspectBack, Inert
    };

    touch::Layout GameplayLayout(const FFrontRoomsPhoneTouchGeometry& Geometry, bool bPhoneRaised)
    {
        const auto Frame = Geometry.Frame;
        FMargin Safe;
#if PLATFORM_IOS || PLATFORM_ANDROID
        if (FSlateApplication::IsInitialized())
            FSlateApplication::Get().GetSafeZoneSize(Safe, FVector2D(Frame.x, Frame.y));
#endif
        return touch::Layout({Frame, {float(Safe.Left), float(Safe.Bottom), Frame.x - float(Safe.Right), Frame.y - float(Safe.Top)}},
            1.f, PLATFORM_ANDROID ? 24.f : 0.f, bPhoneRaised ? Geometry.Glass : frontrooms::migration::phoneTouch::Rect{});
    }

    FFrontRoomsPhoneTouchGeometry ViewGeometry(UFrontRoomsPhoneVisualsComponent& Visuals, APlayerController& Player)
    {
        if (const auto Phone = Visuals.QueryPhoneTouchGeometry(Player)) return *Phone;
        int32 Width = 0, Height = 0;
        Player.GetViewportSize(Width, Height);
        FFrontRoomsPhoneTouchGeometry Geometry;
        Geometry.Frame = {float(Width), float(Height)};
        Geometry.Travel = Geometry.Frame.x * .5f;
        return Geometry;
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
    bool Input(AFrontRoomsCampaignController& Player, FTouchId Id, ETouchType::Type Type, FVector2D Location)
    {
        auto* World = Player.GetWorld();
        auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
        auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
        auto* Visuals = Pawn ? Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>() : nullptr;
        const bool bCloseUp = Pawn && Pawn->CanRecallPhoneFromTouchCloseUp();
        const auto Inspect = Pawn && TouchHudRequested() && (Type == ETouchType::Began || (Phone && !Phone->IsLiveForPhone()))
            ? Pawn->QueryTouchHudUse() : FFrontRoomsTouchUsePresentation{};
        const bool bHadFinger = Fingers.Contains(Id);
        if (!Pawn || !Mode || Mode->IsCampaignPaused() || !Phone || !Visuals || !Phone->IsActive() ||
            (Runtime && Runtime->IsRelayCaught()) || (!bCloseUp && !Inspect.bInspect && !Phone->IsLiveForPhone()))
        {
            Cancel();
            return bHadFinger;
        }

        if (ActivePhone.Get() != Phone || ActiveVisuals.Get() != Visuals || ActivePawn.Get() != Pawn)
        {
            Cancel();
            ActivePhone = Phone;
            ActiveVisuals = Visuals;
            ActivePawn = Pawn;
            PoseRevision = Phone->GetPhonePoseRevision();
        }
        else if (PoseRevision != Phone->GetPhonePoseRevision()) InvalidateStrokes(*Phone, *Visuals);
        const auto Geometry = ViewGeometry(*Visuals, Player);
        if (!AcceptFrameSize(Geometry.Frame)) return bHadFinger;
        const auto Layout = GameplayLayout(Geometry, Phone->IsRaised());

        // Unreal's viewport origin is top-left. This path consumes the Windows source's one pixel per point.
        const Point At = touch::ToTouchPoints({float(Location.X), float(Location.Y)}, Geometry.Frame.y, 1.f);
        const float Now = World->GetRealTimeSeconds();
        if (Type == ETouchType::Began)
        {
            if (Fingers.Contains(Id)) return true;
            return Begin(Player, *Pawn, *Phone, *Visuals, Id, At, Now, Geometry, Layout, bCloseUp, Inspect);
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
        const bool bDrawHud = TouchHudRequested() && Player.IsLocalController();
        if (!bDrawHud) DetachHud();
        const auto* Mode = Pawn.GetWorld() ? Pawn.GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        if (bDrawHud && Runtime && &Pawn != ActivePawn.Get())
        {
            Cancel();
            ActivePawn = &Pawn;
            ActivePhone = Runtime->GetPhone();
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
        if (!Phone->IsLiveForPhone())
        {
            EndGameplay();
            return;
        }
        const auto Geometry = ViewGeometry(*Visuals, Player);
        if (!AcceptFrameSize(Geometry.Frame)) return;
        if (UseFinger && Use.PromptChanged((bDrawHud && Pawn.QueryTouchHudUse().IsVisible()) || Pawn.CanPressUseWithTouch()))
        {
            Fingers.Remove(*UseFinger);
            UseFinger.Reset();
            Pawn.SendUseTouch(false);
        }
        const auto Layout = GameplayLayout(Geometry, Phone->IsRaised());
        const bool bWinded = Pawn.IsPlayerWinded();
        if (bWinded && !bWasWinded) FrontRoomsMobileHaptics::Play(Player.GetWorld(), FrontRoomsMobileHaptics::FMoment::Winded);
        bWasWinded = bWinded;
        Stick.SetWinded(bWinded);
        Stick.SetRunByStick(TouchRunWithStick.GetValueOnGameThread() != 0);
        const auto Frame = static_cast<int64>(GFrameCounter);
        if (bRunReleased) Stick.RunButtonReleased(Frame, Phone->IsRaised());
        bRunReleased = false;
        const auto Motion = Stick.Update(Layout, Frame, Phone->IsRaised(), TouchFloatingStick.GetValueOnGameThread() != 0, false);
        Pawn.SetTouchLocomotion({Motion.move.y, Motion.move.x}, Motion.sprintHeld);
        if (Motion.running && !LastMotion.running)
            FrontRoomsMobileHaptics::Play(Player.GetWorld(), FrontRoomsMobileHaptics::FMoment::Run);
        LastMotion = Motion;
    }

    void ObservePhysicalInput(const FInputKeyEventArgs& Params)
    {
        if (Params.bIsTouchEvent) return;
        const FKey& Key = Params.Key;
        if (Params.Event == IE_Pressed && !Key.IsAnalog() &&
            (!Key.IsMouseButton() || !(PLATFORM_IOS || PLATFORM_ANDROID)))
            bExternal = true;
        if (Params.Event != IE_Axis || !Params.IsGamepad()) return;

        const float Value = Params.AmountDepressed;
        if (Key == EKeys::Gamepad_LeftX) LeftPad.X = Value;
        else if (Key == EKeys::Gamepad_LeftY) LeftPad.Y = Value;
        else if (Key == EKeys::Gamepad_RightX) RightPad.X = Value;
        else if (Key == EKeys::Gamepad_RightY) RightPad.Y = Value;
        else if ((Key == EKeys::Gamepad_LeftTriggerAxis || Key == EKeys::Gamepad_RightTriggerAxis) && Value > .3f)
            bExternal = true;
        bExternal |= LeftPad.SizeSquared() > .09 || RightPad.SizeSquared() > .09;
    }

    bool UsesTouchPrompt() const { return bOwnsPrompt; }
    const SFrontRoomsTouchHud* GetHud() const { return TouchHud.Get(); }

    void DetachHud()
    {
        if (TouchHud && HudViewport.IsValid() && HudPlayer.IsValid())
            HudViewport->RemoveViewportWidgetForPlayer(HudPlayer.Get(), TouchHud.ToSharedRef());
        TouchHud.Reset();
        HudViewport.Reset();
        HudPlayer.Reset();
        HudAlpha.Snap(0.f);
        OutsideInspect.Snap(1.f);
        bOwnsPrompt = false;
    }

    void Tick(AFrontRoomsCampaignController& Player)
    {
        if (!ActivePawn.IsValid()) return;
        auto* Phone = ActivePhone.Get();
        auto* Visuals = ActiveVisuals.Get();
        auto* World = Player.GetWorld();
        const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        const auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
        const auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
        if (!Phone || !Visuals || !Runtime || !Pawn || Pawn != ActivePawn.Get() || Mode->IsCampaignPaused() ||
            Runtime->IsRelayCaught())
        {
            Cancel();
            DetachHud();
            return;
        }
        if (PoseRevision != Phone->GetPhonePoseRevision()) InvalidateStrokes(*Phone, *Visuals);
        const bool bDrawHud = TouchHudRequested() && Player.IsLocalController();
        const auto Prompt = bDrawHud ? Pawn->QueryTouchHudUse() : FFrontRoomsTouchUsePresentation{};
        if (!Phone->IsLiveForPhone() && !Pawn->CanRecallPhoneFromTouchCloseUp() && !Prompt.bInspect)
        {
            Cancel();
            DetachHud();
            return;
        }
        if (!bDrawHud || (!Phone->IsLiveForPhone() && !Prompt.bInspect))
        {
            DetachHud();
            return;
        }
        const auto Geometry = ViewGeometry(*Visuals, Player);
        if (AcceptFrameSize(Geometry.Frame))
            ShowHud(Player, *Pawn, GameplayLayout(Geometry, Phone->IsRaised()), LastMotion, Prompt);
    }

    void Cancel()
    {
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
    TWeakObjectPtr<UFrontRoomsPhoneVisualsComponent> ActiveVisuals;
    TWeakObjectPtr<AFrontRoomsProceduralPreviewCharacter> ActivePawn;
    TMap<FTouchId, FPhoneFinger> Fingers;
    touch::Stick Stick;
    touch::StickFrame LastMotion;
    touch::UseHold Use;
    Point FrameSize;
    TOptional<FTouchId> MoveFinger, UseFinger;
    bool bRunReleased = false;
    TOptional<FTouchId> Driver, Hold, Look, Screen, Pinch;
    float PinchSpread = 0.f;
    uint32 PoseRevision = 0;
    float LookLiftAt = -1000.f, LookLiftSpeed = 0.f;
    TSharedPtr<SFrontRoomsTouchHud> TouchHud;
    TWeakObjectPtr<UGameViewportClient> HudViewport;
    TWeakObjectPtr<ULocalPlayer> HudPlayer;
    hud::Tween HudAlpha{0.f}, OutsideInspect{1.f};
    FVector2D LeftPad = FVector2D::ZeroVector, RightPad = FVector2D::ZeroVector;
    bool bExternal = false, bOwnsPrompt = false;
    bool bWasWinded = false;

    void ShowHud(AFrontRoomsCampaignController& Player, const AFrontRoomsProceduralPreviewCharacter& Pawn,
        const touch::Layout& Layout, const touch::StickFrame& Motion, const FFrontRoomsTouchUsePresentation& Prompt)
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
            TouchHud = SNew(SFrontRoomsTouchHud);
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
        const auto* CameraMotion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        FFrontRoomsTouchHudFrame Frame;
        Frame.HudAlpha = HudAlpha.At(Now);
        Frame.OutsideInspect = OutsideInspect.At(Now);
        Frame.UseVerb = Prompt.Verb;
        Frame.bInspect = Prompt.bInspect;
        auto& Controls = Frame.Controls;
        Controls.origin = Motion.origin;
        Controls.thumb = Motion.thumb;
        Controls.now = Now;
        Controls.delta = static_cast<float>(FApp::GetDeltaTime());
        Controls.runReach = Motion.runReach;
        Controls.holdProgress = Prompt.Progress;
        Controls.touched = MoveFinger.IsSet() && !Prompt.bInspect;
        Controls.running = Motion.running;
        Controls.winded = Pawn.IsPlayerWinded();
        Controls.slow = Motion.gait == frontrooms::migration::PlayerGait::Slow;
        Controls.reduced = CameraMotion && CameraMotion->GetFloat() <= 0.f;
        Controls.runWithStick = TouchRunWithStick.GetValueOnGameThread() != 0;
        Controls.useVisible = Prompt.IsVisible();
        Controls.useHeld = Use.IsHeld();
        Controls.useHold = Prompt.bHold;
        Controls.useRefused = Prompt.bRefused;
        if (!Controls.runWithStick)
        {
            for (const auto& Pair : Fingers)
                Controls.runPressed |= Pair.Value.Role == EPhoneTouchRole::Run && !Pair.Value.bButtonCancelled;
        }

        TouchHud->Present(Layout, Frame);
        bOwnsPrompt = TouchHud->IsShowingActionPrompt();
    }

    bool AcceptFrameSize(Point Frame)
    {
        if (FrameSize.x > 0.f && (FrameSize.x != Frame.x || FrameSize.y != Frame.y)) Cancel();
        FrameSize = Frame;
        return Frame.x > 0.f && Frame.y > 0.f;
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

    static frontrooms::migration::phoneTouch::Rect BringBackBand(const touch::Layout& Layout)
    {
        return Band({Layout.Frame(), Layout.BottomInset(), Layout.TopBandBottom(), Layout.PauseCentre().y,
            touch::Layout::PauseHitSize, 0.f, 0.f, {}});
    }

    static void LookBy(APlayerController& Player, Point Delta)
    {
        if (Player.IsLookInputIgnored() || (Player.GetWorld() && Player.GetWorld()->IsPaused())) return;
        if (auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn()))
        {
            const auto Degrees = touch::LookDegrees(Delta, 100.f, false);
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
        const FFrontRoomsPhoneTouchGeometry& G, const touch::Layout& Layout, bool bCloseUp,
        const FFrontRoomsTouchUsePresentation& Prompt)
    {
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
        if (Prompt.bInspect && touch::InCircle(Layout.InspectBackCentre(), Layout.UseHitRadius(), At))
        {
            F.Role = EPhoneTouchRole::InspectBack;
            F.bPhoneBack = Prompt.bPhoneBack;
        }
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
        else if (!bCloseUp && TouchRunWithStick.GetValueOnGameThread() == 0 &&
            touch::InCircle(Layout.RunCentre(), Layout.RunHitRadius(), At))
        {
            F.Role = EPhoneTouchRole::Run;
        }
        else if (!Phone.IsRaised() && BringBackBand(Layout).Contains(At))
        {
            F.Band = bCloseUp ? BandKind::CloseUp : Phone.IsDocked() ? BandKind::Dock : BandKind::Play;
            bool bPending = false;
            for (const auto& Pair : Fingers) bPending |= Pair.Value.Role == EPhoneTouchRole::BandPending;
            if (Driver || bPending) F.Role = EPhoneTouchRole::Inert;
            else if (ClassifyBand({}, 0.f, Now - LookLiftAt, LookLiftSpeed, Look.IsSet()) == Verdict::Look)
                TakeLook(Player, Id, F, At, Now, Layout);
            else F.Role = EPhoneTouchRole::BandPending;
        }
        else if (!bCloseUp && !MoveFinger && Layout.InMoveZone(At))
        {
            F.Role = EPhoneTouchRole::Move;
            MoveFinger = Id;
            Stick.Begin(Layout, At, TouchFloatingStick.GetValueOnGameThread() != 0, false);
        }
        else if (!bCloseUp && Layout.InLookZone(At))
            TakeLook(Player, Id, F, At, Now, Layout);
        else return false;

        // Start the least-squares trace at the actual touch-down.
        if (F.Role != EPhoneTouchRole::Look) F.TraceX.Add(Now, At.x);
        Fingers.Add(Id, MoveTemp(F));
        if (UseFinger == Id)
        {
            FrontRoomsMobileHaptics::Play(Pawn.GetWorld(), FrontRoomsMobileHaptics::FMoment::Use);
            Pawn.SendUseTouch(true);
        }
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
            if (Resolved == Verdict::Push || Resolved == Verdict::BringBack)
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
        if (F.MovesPhone()) Phone.CommitPhoneTouch(!F.bAside, F.SpeedAt(Now), Travel);
        else Pawn.SendPhoneTouchButton(true);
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
        if ((F.Role == EPhoneTouchRole::Look || F.Role == EPhoneTouchRole::BandPending) &&
            !F.bStartedOnDepartingBody && !Phone.IsRaised() &&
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
    if (IsLocalController() && TouchHudRequested())
    {
        if (!PhoneTouchInput) PhoneTouchInput = MakeShared<FFrontRoomsPhoneTouchInput>();
        PhoneTouchInput->ObservePhysicalInput(Params);
    }
    return Super::InputKey(Params);
}

void AFrontRoomsCampaignController::SubmitGameplayTouchFrame(AFrontRoomsProceduralPreviewCharacter& ControlledCharacter)
{
    if (!PhoneTouchInput && TouchHudRequested()) PhoneTouchInput = MakeShared<FFrontRoomsPhoneTouchInput>();
    if (PhoneTouchInput) PhoneTouchInput->SubmitGameplay(*this, ControlledCharacter);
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
    if (PhoneTouchInput) PhoneTouchInput->Cancel();
    Super::FlushPressedKeys();
}

bool AFrontRoomsProceduralPreviewCharacter::CanRecallPhoneFromTouchCloseUp() const
{
    return static_cast<bool>(LostRead);
}

void AFrontRoomsProceduralPreviewCharacter::SendPhoneTouchButton(bool bPressed)
{
    if (bPressed) PressPhoneInput();
    else ReleasePhoneInput();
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
    if (Gate->IsCloseUpOpen() || LostRead || IsReadingCharger() || (Tv && Tv->IsWatching()) || bPhoneReader)
        return {NSLOCTEXT("FrontRoomsTouchHud", "Back", "BACK"), 0.f, false, false, true, bPhoneReader};
    if (!Phone->IsLiveForPhone() || Phone->IsRaised() || Gate->IsShowingKeyTurn() || Exit->IsUnlockInProgress())
        return {};

    const FVector Eye = FrontRoomsCamera->GetComponentLocation();
    const FVector Facing = FrontRoomsCamera->GetForwardVector();
    FHitResult Hit;
    const auto* Door = AimDoor(Eye, Facing, Hit);
    const auto* HitComponent = Hit.GetComponent();
    const auto Locked = [](bool bHasKey)
    {
        return FFrontRoomsTouchUsePresentation{bHasKey ? NSLOCTEXT("FrontRoomsTouchHud", "Unlock", "UNLOCK") :
            NSLOCTEXT("FrontRoomsTouchHud", "Locked", "LOCKED"), 0.f, false, !bHasKey};
    };
    const FText Take = NSLOCTEXT("FrontRoomsTouchHud", "Take", "TAKE");
    const FText Read = NSLOCTEXT("FrontRoomsTouchHud", "Read", "READ");

    if (!Exit->DescribeAim(Eye, Hit).IsEmpty())
        return Door ? Locked(Exit->HasStairKey()) : FFrontRoomsTouchUsePresentation{Take};
    if (Gate->IsActive() && HitComponent && Hit.Distance <= 240.f)
    {
        if (Door && Gate->IsDoorLocked(Door->GetEdgeKey())) return Locked(Gate->HasKey());
        if (Station && HitComponent == Station->PlacardTarget.Get() && Gate->GetPlanTexture()) return {Read};
        if (Station && HitComponent == Station->KeyTarget.Get() && !Gate->IsKeyTaken())
            return Gate->IsPlanRequiredForKey() ? FFrontRoomsTouchUsePresentation{} : FFrontRoomsTouchUsePresentation{Take};
    }
    if (const auto* Window = Cast<AFrontRoomsStreamedWindow>(Hit.GetActor()); Window &&
        Hit.Distance <= AFrontRoomsStreamedWindow::Reach && Window->AimTarget(HitComponent) != EFrontRoomsWindowTarget::None)
        return {bTapWindows ? NSLOCTEXT("FrontRoomsTouchHud", "Tap", "TAP") :
            NSLOCTEXT("FrontRoomsTouchHud", "Break", "BREAK"), VisibleWindowProgress, true};

    const double UseReach = Hit.bBlockingHit ? Hit.Distance : AFrontRoomsStreamedDoor::Reach;
    if (Runtime->FindTitleEntranceLeaf(Eye, Facing, UseReach)) return Locked(false);
    if (Runtime->AimLostSheet(Eye, Facing) || (!AimingWindow.IsValid() && !Runtime->RelayInterruptsWatch() &&
        Runtime->AimOfficeTerminal(*Player, Eye, Facing)))
        return {Read};
    return {};
}

bool AFrontRoomsProceduralPreviewCharacter::CanPressUseWithTouch() const
{
    const auto* Runtime = RuntimeForPlayer();
    const auto* Reception = Runtime ? Runtime->GetReception() : nullptr;
    return Runtime && !Runtime->IsRelayCaught() && !ActiveVault && !Runtime->GetPhone()->IsRaised() &&
        Reception && Reception->IsOverlayVisible() && !Reception->GetPrompt().IsEmpty();
}

void AFrontRoomsProceduralPreviewCharacter::SendUseTouch(bool bPressed)
{
    if (bPressed) UsePreviewDoor();
    else ReleasePreviewUse();
}

void AFrontRoomsProceduralPreviewCharacter::AddTouchLook(FVector2D Degrees)
{
    APlayerController* Player = Cast<APlayerController>(GetController());
    if (!Player || Player->IsLookInputIgnored() || !GetWorld() || GetWorld()->IsPaused() || Degrees.IsNearlyZero()) return;
    const float Scale = PreviewLookScale() / LookPreference;
    auto Facing = Player->GetControlRotation();
    Facing.Yaw += Degrees.X * Scale;
    Facing.Pitch = FMath::ClampAngle(Facing.Pitch + Degrees.Y * Scale, -89.f, 89.f);
    Player->SetControlRotation(Facing);
}
