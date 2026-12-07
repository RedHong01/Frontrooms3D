#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunStudy.h"
#include "FrontRoomsViewportAudit.h"
#include "FrontRoomsRecedingRun.h"

#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FRunStudyPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FRunStudyPlay(FAutomationTestBase& InTest)
            : Test(InTest), Timeout(FPlatformTime::Seconds() + 40.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsRunStudyMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Player ? Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()) : nullptr;
            const auto* Mechanism = Mode ? Mode->GetMechanism() : nullptr;
            const auto* Motion = Mechanism ? Mechanism->GetMotion() : nullptr;
            if (FPlatformTime::Seconds() > Timeout)
            {
                Test.AddError(FString::Printf(TEXT("The Run! game-mode probe timed out at step %d."), Step));
                return true;
            }
            if (!Pawn || !Motion || !Viewport->Viewport) return false;
            const auto Position = Pawn->GetActorLocation();
            const int32 ExpectedPieces = FParse::Param(FCommandLine::Get(), TEXT("RunExpectPhoneStrips")) ? 28 : 69;
            const auto Key = [&](FKey Value, EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,
                    FInputDeviceId::CreateFromInternalId(0), Value, Event, FPlatformTime::Cycles64()));
            };
            switch (Step)
            {
            case 0:
            {
                const auto Units = Mode->GetEmergencyLights().GetUnits();
                if (!Test.TestEqual(TEXT("Seven original twin-head units and the carried goal unit"), Units.Num(), 8)) return true;
                int32 HeadCount = 0;
                int32 PilotCount = 0;
                int32 CookieCount = 0;
                for (const auto& Unit : Units)
                {
                    PilotCount += Unit.Pilot.IsValid() ? 1 : 0;
                    for (const auto& Head : Unit.Heads)
                    {
                        if (const auto* Light = Head.Light.Get())
                        {
                            HeadCount += Head.Lens.IsValid() && !Light->GetVisibleFlag() ? 1 : 0;
                            CookieCount += Light->LightFunctionMaterial ? 1 : 0;
                        }
                    }
                }
                if (!Test.TestTrue(TEXT("Sixteen imported lens heads start dark, with two pilot cabinets and fourteen sealed-beam projections"),
                    HeadCount == 16 && PilotCount == 2 && CookieCount == 14
                    && Units[1].Root->GetRelativeLocation().Equals(FVector(908., -50., 235.45), .01)
                    && !Units[4].Root->GetVisibleFlag() && Units[0].Root->GetVisibleFlag())) return true;
                bool bCorridorGlow = false;
                bool bHallDriver = false;
                for (const UActorComponent* Component : Mechanism->GetInstanceComponents())
                {
                    const auto* Draw = Cast<UStaticMeshComponent>(Component);
                    if (!Draw || Draw->GetAttachParent() != Mechanism->GetGoalMount()) continue;
                    const auto* Finish = Draw->GetMaterial(0);
                    if (!Finish || !Finish->GetMaterial()) continue;
                    const FString Name = Finish->GetMaterial()->GetName();
                    bCorridorGlow |= Name == TEXT("M_RunStudy_C42Lite") && Draw->GetRelativeLocation().Y > 0.;
                    bHallDriver |= Name == TEXT("M_RunStudy_C42Driver") && Draw->GetRelativeLocation().Y < 0.;
                }
                if (!Test.TestTrue(TEXT("The live RN-F carries its source corridor-side C42 lite and hall-side driver"),
                    bCorridorGlow && bHallDriver)) return true;
                if (!Test.TestTrue(TEXT("The standalone map starts the native walker in the original vestibule"),
                    Position.X < -100. && FMath::Abs(Position.Y) < 20.)) return true;
                if (!Audit.Ready(Test, *Viewport, TEXT("sp7-run-vestibule"), 0)) return false;
                Key(EKeys::W, IE_Pressed);
                ++Step;
                return false;
            }
            case 1:
                if (Position.X < 905.) return false;
                Key(EKeys::W, IE_Released);
                if (!Test.TestTrue(TEXT("Walking from the vestibule trips the real authored head at FD1"),
                    Motion->Current().phase != frontrooms::migration::run_recede::Phase::Armed)) return true;
                ++Step;
                return false;
            case 2:
            {
                bSawOriginalRestack |= Mechanism->IsRestackVisible();
                if (Motion->Current().phase != frontrooms::migration::run_recede::Phase::Seated) return false;
                if (!Test.TestTrue(TEXT("The original masonry pieces replace the wall skin during the T2 steps"),
                    bSawOriginalRestack && !Mechanism->IsRestackVisible() && Mechanism->RestackPieceCount() == ExpectedPieces)) return true;
                const auto Units = Mode->GetEmergencyLights().GetUnits();
                const auto* GoalA = Units.Last().Heads[0].Light.Get();
                const auto* GoalB = Units.Last().Heads[1].Light.Get();
                const auto* Fixed = Units[0].Heads[0].Light.Get();
                if (!Test.TestTrue(TEXT("Both warm goal spots ride 1.2 m before the seated head with the original distinct cones"),
                    Units.Last().Root->GetComponentLocation().Equals(FVector(4080., 0., 235.45), .01)
                    && GoalA && GoalB && Fixed && GoalA->GetVisibleFlag() && GoalB->GetVisibleFlag() && Fixed->GetVisibleFlag()
                    && GoalA->CastShadows && GoalB->CastShadows
                    && FMath::IsNearlyEqual(GoalA->Intensity, 2.f * GoalB->Intensity, .02f)
                    && FMath::IsNearlyEqual(GoalA->OuterConeAngle, 35.f) && FMath::IsNearlyEqual(GoalB->OuterConeAngle, 45.f)
                    && Units[6].Root->GetVisibleFlag())) return true;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(FVector(4040., 0., 90.), false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                ++Step;
                return false;
            }
            case 3:
                if (!Test.TestTrue(TEXT("The original goal leaf is solid before its push-bar use"),
                    World->LineTraceTestByChannel(FVector(4150., 0., 154.), FVector(4250., 0., 154.), ECC_Pawn))) return true;
                if (!Audit.Ready(Test, *Viewport, TEXT("sp7-run-seated-exit"), 0)) return false;
                Key(EKeys::E, IE_Pressed);
                Key(EKeys::E, IE_Released);
                ++Step;
                return false;
            default:
                Test.TestTrue(TEXT("The seated goal leaf opens with real E input into the release hall"),
                    !World->LineTraceTestByChannel(FVector(4150., 0., 154.), FVector(4250., 0., 154.), ECC_Pawn));
                return true;
            }
        }

    private:
        FAutomationTestBase& Test;
        double Timeout;
        int32 Step = 0;
        bool bSawOriginalRestack = false;
        FrontRoomsViewportAudit::FFrame Audit;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyPlayTest, "FrontRooms.Run.StudyPlay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRunStudyPlay(*this));
    return true;
}

#endif
