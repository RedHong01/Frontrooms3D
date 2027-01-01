#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "FrontRoomsViewportAudit.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "InputKeyEventArgs.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
    using frontrooms::migration::PlayerGait;
    using namespace frontrooms::migration::touchGameplay;
    namespace X2 = frontrooms::migration::stick_hints;

    class FFrontRoomsTouchGameplayRun final : public IAutomationLatentCommand
    {
    public:
        explicit FFrontRoomsTouchGameplayRun(FAutomationTestBase& InTest, IConsoleVariable* InPreview)
            : Test(InTest), Preview(InPreview), Deadline(FPlatformTime::Seconds() + (Preview ? 75. : 45.))
        {
            if (Preview)
            {
                OriginalPreview = Preview->GetInt();
                Preview->Set(1, ECVF_SetByCode);
            }
        }

        ~FFrontRoomsTouchGameplayRun()
        {
            if (Preview) Preview->Set(OriginalPreview, ECVF_SetByCode);
        }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gameplay touch timed out at step %d."), Step));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;
            const auto Key = [&](FKey Input, EInputEvent Type)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, Input, Type, FPlatformTime::Cycles64()));
            };
            if (bReleaseTitle)
            {
                Key(EKeys::SpaceBar, IE_Released);
                bReleaseTitle = false;
            }

            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Phone || !Pawn || (Step == 0 && (!PhoneInHand.Ready(*Runtime) || !Phone->IsLiveForPhone())))
            {
                if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextStart)
                {
                    Key(EKeys::SpaceBar, IE_Pressed);
                    bReleaseTitle = true;
                    NextStart = FPlatformTime::Seconds() + .75;
                }
                return false;
            }

            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            if (Width < 500 || Height < 400 || (Step == 0 && ++HandoffFrames <= 3)) return false;
            const auto Display = FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
            const Point Frame{float(Display.Points.X), float(Display.Points.Y)};
            const auto& Inset = Display.Insets;
            const float Scale = LayoutScale(100.f, Display.IsLarge());
            const Layout TouchLayout({Frame, {Inset.Left, Inset.Bottom, Frame.x - Inset.Right, Frame.y - Inset.Top}},
                Scale, PLATFORM_ANDROID ? 24.f : 0.f);
            const bool bCentreProof = Preview && FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestX2Centred"));
            const Point Stick = bCentreProof ? Point{Frame.x * .25f, Frame.y * .49f} :
                Point{Inset.Left + 150.f, Inset.Bottom + 150.f};
            const Point Slow{Stick.x, Stick.y + 25.f * Scale};
            const Point Walk{Stick.x, Stick.y + 67.f * Scale};
            const Point Run{Stick.x, Stick.y + 95.f * Scale};
            const Point Latched{Stick.x, Stick.y + 70.f * Scale};
            const Point Look{Frame.x * .72f, Frame.y * .55f};
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            const FTouchId MoveFinger(Device, ETouchIndex::Touch1);
            const FTouchId LookFinger(Device, ETouchIndex::Touch2);
            const auto Send = [&](FTouchId Id, ETouchType::Type Type, Point P)
            {
                return Viewport->InputTouch(Viewport->Viewport, Id, Type, Display.ToPixels({P.x, P.y}),
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            auto* Reception = Runtime->GetReception();
            const auto* Campaign = Cast<AFrontRoomsCampaignController>(Player);
            const auto* Hud = Campaign ? Campaign->GetTouchHudForTest() : nullptr;
            const auto SlotShows = [Hud](X2::Word Word)
            {
                return Hud && Hud->StickHintForTest().word == Word && Hud->StickHintForTest().alpha >= .8f &&
                    !Hud->StickHintForTest().leaving;
            };
            switch (Step)
            {
            case 0:
                if (Preview && (!Test.TestTrue(TEXT("X2 proof uses a fresh profile and floating STICK mode"),
                    !Learned(TEXT("Slow")) && !Learned(TEXT("Run")) && Runtime->GetOpeningFloor() == 1 &&
                    Runtime->GetRelay() && !Runtime->GetRelay()->IsReleased() &&
                    FrontRoomsTouchDisplay::ControlPreferences().ScalePercent == 100 &&
                    FrontRoomsTouchDisplay::ControlPreferences().bFloatingStick &&
                    FrontRoomsTouchDisplay::ControlPreferences().bRunWithStick))) return true;
                if (!Test.TestTrue(TEXT("The left real viewport finger claims the floating stick"),
                    Send(MoveFinger, ETouchType::Began, Stick))) return true;
                Send(MoveFinger, ETouchType::Moved, Slow);
                HoldStart = World->GetTimeSeconds();
                break;
            case 1:
            {
                const auto Intent = Pawn->GetPlayerMoveIntent();
                const auto Gait = Pawn->GetPlayerGait();
                if (!Test.TestTrue(FString::Printf(TEXT("The point-space forward touch produces the original slow gait")
                    TEXT(" (display %.0fx%.0f pt at %.2f pixels/point, delta %.2f pt, gait %d, actual intent %.3f, %.3f)"),
                    Frame.x, Frame.y, Display.PixelsPerPoint, Slow.y - Stick.y, int32(Gait), Intent.X, Intent.Y),
                    Gait == PlayerGait::Slow && Intent.Equals(FVector2D(.45, 0.), .001))) return true;
                if (Preview)
                {
                    const double Held = World->GetTimeSeconds() - HoldStart;
                    if (Held >= 1.8 && !SlotShows(X2::Word::Slow))
                    {
                        if (!Hud)
                            Test.AddError(TEXT("The held X2 slow gesture has no attached HUD"));
                        else
                        {
                            const auto& Input = Hud->StickHintInputForTest();
                            const auto& Output = Hud->StickHintForTest();
                            Test.AddError(FString::Printf(TEXT("X2 held %.2fs, slot %d alpha %.3f, placements %d/%d, touched %d slow %d window %.4f reach %.3f, phone raised %d"),
                                Held, int32(Output.word), Output.alpha,
                                int32(Hud->StickHintPlacesForTest()[X2::Index(X2::Word::Slow)]),
                                int32(Hud->StickHintPlacesForTest()[X2::Index(X2::Word::Preview)]),
                                Input.touched, Input.slow, Input.delta, Input.runReach, Input.phoneRaised));
                        }
                        return true;
                    }
                    if (Held < 1.8) return false;
                    if (!Test.TestFalse(TEXT("The real early opening SLOW displays without retiring its lesson"), Learned(TEXT("Slow"))))
                        return true;
                    if (!Capture.Ready(Test, *Viewport, TEXT("x2-slow-held"), Runtime->Seed)) return false;
                }
                Send(MoveFinger, ETouchType::Moved, Walk);
                StartFacing = Player->GetControlRotation();
                if (!Test.TestTrue(TEXT("A second real viewport finger claims independent look"),
                    Send(LookFinger, ETouchType::Began, Look))) return true;
                Send(LookFinger, ETouchType::Moved, {Look.x + 20.f, Look.y + 10.f});
                break;
            }
            case 2:
                if (!Test.TestTrue(TEXT("The held stick walks and the other finger turns 4 degrees right, 2 degrees up"),
                    Pawn->GetPlayerGait() == PlayerGait::Walk &&
                    FMath::IsNearlyEqual(FMath::FindDeltaAngleDegrees(StartFacing.Yaw, Player->GetControlRotation().Yaw), 4., .1) &&
                    FMath::IsNearlyEqual(FMath::FindDeltaAngleDegrees(StartFacing.Pitch, Player->GetControlRotation().Pitch), 2., .1)))
                    return true;
                if (Preview)
                {
                    if (!SlotShows(X2::Word::Preview)) return false;
                    if (!Test.TestFalse(TEXT("The real RUN preview is still unlearned before the crossing"), Learned(TEXT("Run"))))
                        return true;
                    if (!Capture.Ready(Test, *Viewport, TEXT("x2-run-preview"), Runtime->Seed)) return false;
                }
                Send(LookFinger, ETouchType::Ended, {Look.x + 20.f, Look.y + 10.f});
                Send(MoveFinger, ETouchType::Moved, Run);
                break;
            case 3:
                if (!Test.TestTrue(TEXT("A fresh crossing past 84 points starts the real authored run and spends stamina"),
                    Pawn->GetPlayerGait() == PlayerGait::Run && Pawn->GetPlayerStamina01() < 1.0f)) return true;
                if (Preview)
                {
                    if (!SlotShows(X2::Word::Run)) return false;
                    if (!Test.TestTrue(TEXT("Crossing the real run line retires the preview and shows live RUN"), Learned(TEXT("Run"))))
                        return true;
                    if (!Capture.Ready(Test, *Viewport, TEXT("x2-run-crossed"), Runtime->Seed)) return false;
                }
                Send(MoveFinger, ETouchType::Moved, Latched);
                break;
            case 4:
                if (!Test.TestTrue(TEXT("The run remains latched above the 60 point ring"),
                    Pawn->GetPlayerGait() == PlayerGait::Run)) return true;
                Player->FlushPressedKeys();
                Send(MoveFinger, ETouchType::Ended, Latched);
                break;
            case 5:
            {
                if (!bNewHold)
                {
                    if (!Test.TestTrue(TEXT("Focus loss releases motion and sprint even before the stale finger-up"),
                        Pawn->GetPlayerGait() == PlayerGait::Still && Pawn->GetPlayerMoveIntent().IsNearlyZero()))
                        return true;
                    if (Preview)
                    {
                        if (!Test.TestTrue(TEXT("A fresh touch can approach the learned run line"),
                            Send(MoveFinger, ETouchType::Began, Stick) && Send(MoveFinger, ETouchType::Moved, Walk)))
                            return true;
                        bNewHold = true;
                        HoldStart = World->GetTimeSeconds();
                        return false;
                    }
                }
                else
                {
                    if (World->GetTimeSeconds() - HoldStart < .35f) return false;
                    if (!Test.TestTrue(TEXT("A fresh approach to the run line no longer shows its learned preview"),
                        Hud && Pawn->GetPlayerGait() == PlayerGait::Walk && Hud->StickHintForTest().word == X2::Word::None))
                        return true;
                    Send(MoveFinger, ETouchType::Ended, Walk);
                }
                const auto* Station = Runtime->GetOpeningStation();
                const auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
                if (!Test.TestTrue(TEXT("The live reception has its real inspect surface and active camera"),
                    Station && Station->PlacardTarget.IsValid() && Camera && Reception)) return true;
                const FVector Target = Station->PlacardTarget->Bounds.Origin;
                const FVector Eye = Target + Station->PlacardPose.GetRotation().GetForwardVector() * 140.;
                const FVector CameraOffset = Camera->GetComponentLocation() - Pawn->GetActorLocation();
                Pawn->SetActorLocation(Eye - CameraOffset, false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation((Target - Eye).Rotation());
                break;
            }
            case 6:
            {
                if (!Pawn->CanPressUseWithTouch()) return false;
                const auto Use = TouchLayout.UseCentre();
                if (!Test.TestTrue(TEXT("Touch USE takes the same real inspect target as the current world hint"),
                    Send(MoveFinger, ETouchType::Began, Use))) return true;
                Send(MoveFinger, ETouchType::Ended, Use);
                break;
            }
            default:
                if (!Test.TestTrue(TEXT("The native reception opens its evacuation-plan close-up from touch USE"),
                    Reception && Reception->IsCloseUpOpen())) return true;
                Test.AddInfo(FString::Printf(TEXT("The %.0fx%.0f-point viewport at %.2f pixels/point supplied simultaneous walk")
                    TEXT(" and look, latched run/stamina, focus cancellation, and live reception USE."),
                    Frame.x, Frame.y, Display.PixelsPerPoint));
                return true;
            }
            ++Step;
            return false;
        }

    private:
        static bool Learned(const TCHAR* Which)
        {
            bool Known = false;
            if (GConfig) GConfig->GetBool(TEXT("FrontRooms.Touch.Taught"), Which, Known, GGameUserSettingsIni);
            return Known;
        }

        FAutomationTestBase& Test;
        IConsoleVariable* Preview = nullptr;
        int32 OriginalPreview = 0;
        bool bNewHold = false;
        double HoldStart = 0.;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        FrontRoomsViewportAudit::FFrame Capture;
        double Deadline = 0., NextStart = 0.;
        int32 Step = 0, HandoffFrames = 0;
        bool bReleaseTitle = false;
        FRotator StartFacing = FRotator::ZeroRotator;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTouchGameplayPlayTest, "FrontRooms.Touch.Play.Gameplay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTouchGameplayPlayTest::RunTest(const FString&)
{
    IConsoleVariable* Preview = nullptr;
    if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestX2StickHints")))
    {
        const FConfigBranch* Branch = GConfig ? GConfig->FindBranch(FName(*GGameUserSettingsIni), GGameUserSettingsIni) : nullptr;
        const FString SettingsPath = Branch ? FPaths::ConvertRelativePathToFull(Branch->IniPath) : FString();
        const FString File = FPaths::GetCleanFilename(SettingsPath);
        Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
        if (!Preview || !Branch || !FPaths::IsUnderDirectory(SettingsPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir())) ||
            !File.StartsWith(TEXT("FrontRoomsX2-")) || !File.EndsWith(TEXT(".ini")))
        {
            AddError(TEXT("X2 proof needs a fresh -GameUserSettingsINI=<scratch>/FrontRoomsX2-<id>.ini and handset HUD support"));
            return false;
        }
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsTouchGameplayRun>(*this, Preview));
    return true;
}

#endif
