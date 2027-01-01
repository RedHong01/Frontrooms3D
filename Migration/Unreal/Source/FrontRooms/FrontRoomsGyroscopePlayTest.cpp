#include "FrontRoomsTouchDisplay.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"

namespace
{
    using FrontRoomsTouchDisplay::EGyroLookMode;

    class FFrontRoomsGyroscopeRun final : public IAutomationLatentCommand
    {
    public:
        FFrontRoomsGyroscopeRun(FAutomationTestBase& InTest, IConsoleVariable& InPreview)
            : Test(InTest), Preview(InPreview), PreviousPreview(Preview.GetInt())
        {
            Preview.Set(1, ECVF_SetByCode);
            FrontRoomsTouchDisplay::SetGyroscopeForTest(FVector2D(0.18, -0.36), EGyroLookMode::Off);
        }

        ~FFrontRoomsGyroscopeRun()
        {
            FrontRoomsTouchDisplay::SetGyroscopeForTest({}, EGyroLookMode::Off);
            Preview.Set(PreviousPreview, ECVF_SetByCode);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Handheld gyro preview timed out at step %d."), Step));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? Cast<AFrontRoomsCampaignController>(World->GetFirstPlayerController()) : nullptr;
            if (!Player || !Mode || !Viewport->Viewport) return false;
            auto* Runtime = Mode->GetRuntimeWorld();
            const auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Pawn = Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>();
            if (!Phone || !PhoneInHand.Ready(*Runtime) || !Phone->IsLiveForPhone() || !Pawn || Player->GetViewTarget() != Pawn)
            {
                const double Now = FPlatformTime::Seconds();
                if (Mode->IsAtTitle() && Now >= NextStart)
                {
                    for (const auto Event : {IE_Pressed, IE_Released})
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE,
                            EKeys::SpaceBar, Event, FPlatformTime::Cycles64()));
                    NextStart = Now + .75;
                }
                return false;
            }
            if (!Player->GetTouchHudForTest() && !Mode->IsCampaignPaused()) return false;

            struct FCase
            {
                const TCHAR* Label;
                EGyroLookMode Mode;
                bool bMoveTouch = false;
                bool bMoves = false;
                bool bInvert = false;
                bool bPause = false;
            };
            static const FCase Cases[] = {
                {TEXT("Off ignores gyro while moving"), EGyroLookMode::Off, true},
                {TEXT("While touching waits without a claimed contact"), EGyroLookMode::WhileTouching},
                {TEXT("The actual move contact enables While touching"), EGyroLookMode::WhileTouching, true, true},
                {TEXT("Always enables gyro without a touch"), EGyroLookMode::Always, false, true},
                {TEXT("Invert Look flips only gyro pitch"), EGyroLookMode::Always, false, true, true},
                {TEXT("Campaign pause blocks gyro"), EGyroLookMode::Always, false, false, false, true}
            };
            const auto& Case = Cases[Step];
            const auto Touch = [&](ETouchType::Type Type)
            {
                const FIntPoint Size = Viewport->Viewport->GetSizeXY();
                const FTouchId Finger(FInputDeviceId::CreateFromInternalId(0), ETouchIndex::Touch1);
                return Viewport->InputTouch(Viewport->Viewport, Finger, Type,
                    FVector2D(Size.X * .21, Size.Y * .63), Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            if (StartedAt < 0.)
            {
                FrontRoomsTouchDisplay::SaveGyroLookPreference(Case.Mode);
                Pawn->ApplyControlPreferences(Case.bInvert ? 0.5f : 2.f, Case.bInvert, false);
                if (Case.bMoveTouch && !Test.TestTrue(TEXT("The viewport accepted the movement-zone touch"), Touch(ETouchType::Began)))
                    return true;
                if (Case.bPause) Mode->ToggleCampaignPause(*Player);
                StartRotation = Player->GetControlRotation();
                StartedAt = World->GetRealTimeSeconds();
                return false;
            }
            if (World->GetRealTimeSeconds() - StartedAt < .15) return false;

            const FRotator Delta = (Player->GetControlRotation() - StartRotation).GetNormalized();
            const double Pitch = Case.bInvert ? -Delta.Pitch : Delta.Pitch;
            const bool bExpected = Case.bMoves
                ? Delta.Yaw > .15 && Pitch > .07 && FMath::IsNearlyEqual(Pitch, Delta.Yaw * .5, .025)
                : FMath::Abs(Delta.Yaw) < .05 && FMath::Abs(Delta.Pitch) < .05;
            if (Case.bMoveTouch) Touch(ETouchType::Ended);
            if (Case.bPause && Mode->IsCampaignPaused()) Mode->ToggleCampaignPause(*Player);
            Test.TestTrue(Case.Label, bExpected);
            StartedAt = -1.;
            return ++Step == UE_ARRAY_COUNT(Cases);
        }

    private:
        FAutomationTestBase& Test;
        IConsoleVariable& Preview;
        const int32 PreviousPreview;
        const double Deadline = FPlatformTime::Seconds() + 75.;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        double NextStart = 0., StartedAt = -1.;
        int32 Step = 0;
        FRotator StartRotation = FRotator::ZeroRotator;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGyroscopePlayTest, "FrontRooms.Handheld.Play.Gyroscope",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGyroscopePlayTest::RunTest(const FString&)
{
    auto* Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
    if (!TestNotNull(TEXT("Handheld HUD preview"), Preview)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFrontRoomsGyroscopeRun>(*this, *Preview));
    return true;
}
#endif
