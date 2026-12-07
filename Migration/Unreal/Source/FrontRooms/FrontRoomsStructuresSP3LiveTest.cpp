#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3Mode.h"
#include "FrontRoomsViewportAudit.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

namespace
{
    class FSP3LiveRoute final : public IAutomationLatentCommand
    {
    public:
        explicit FSP3LiveRoute(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 60.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker = Player ? Cast<AFrontRoomsSP3Walker>(Player->GetPawn()) : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The original main SP3 player route timed out at visit %d, relay phase %d."),
                    Visit, BodyPhase));
                return true;
            }
            if (!Mode || !Walker || !Viewport->Viewport || GFrameCounter < CheckAt) return false;
            const auto& Plate = Mode->GetDistrict();
            if (!Test.TestTrue(TEXT("The live player world loaded the original SP3 mesh and lamp assembly"),
                Plate.RenderedTroffers > 140 && Plate.SpiralWalkTriangles == 120 && Plate.Lighting.IsValid())) return true;

            const auto Send = [&](FKey Key)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, Key, IE_Pressed, FPlatformTime::Cycles64()));
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, Key, IE_Released, FPlatformTime::Cycles64()));
                CheckAt = GFrameCounter + 4;
            };
            const FVector Position = Walker->GetActorLocation();
            if (Visit < 15)
            {
                if (Mode->GetStop() != Visit) return false;
                constexpr double ExpectedZ[] = {0., 0., 0., -240., 0., 0., 0., 0., 270., 0., 0., 0., 0., 0., 0.};
                const double Feet = Position.Z - Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
                const double Eye = Walker->FrontRoomsCamera->GetComponentLocation().Z;
                double SupportZ=ExpectedZ[Visit];
                if (Visit==9)
                {
                    // The original Training photograph is placed in a table box
                    // before either engine runs character depenetration. The
                    // settled playable camera must use the surviving support.
                    const auto& Parked=Mode->GetAuthoredPlacement();
                    if (!bReadTrainingPlacement)
                    {
                        if (!Test.TestTrue(TEXT("Training parked camera matches the instantaneous authored Unity placement"),
                            Parked.Index==9 && Parked.SourceFeet.Equals(FVector(760.,5600.,2.),.01) &&
                            Parked.PlacedFeet.Equals(Parked.SourceFeet,.01) &&
                            Parked.PlacedEye.Equals(Parked.SourceFeet+FVector(0.,0.,162.),.02) &&
                            Parked.bInitialOverlap)) return true;
                        Test.AddInfo(FString::Printf(TEXT("Training parked view: source feet %s actual feet %s actual eye %s overlaps authored table"),
                            *Parked.SourceFeet.ToString(),*Parked.PlacedFeet.ToString(),*Parked.PlacedEye.ToString()));
                        bReadTrainingPlacement=true;
                        TrainingSettleBy=GFrameCounter+180;
                    }
                    const auto* Movement=Walker->GetCharacterMovement();
                    const auto* Body=Walker->GetCapsuleComponent();
                    const bool bStillOverlapping=World->OverlapBlockingTestByProfile(Position,FQuat::Identity,Body->GetCollisionProfileName(),
                        FCollisionShape::MakeCapsule(Body->GetUnscaledCapsuleRadius(),Body->GetUnscaledCapsuleHalfHeight()),
                        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP3TrainingSettle),false,Walker));
                    if (!Movement->IsMovingOnGround() || !Movement->CurrentFloor.IsWalkableFloor() || bStillOverlapping)
                    {
                        if (GFrameCounter<TrainingSettleBy) return false;
                        Test.AddError(FString::Printf(TEXT("Training walker did not resolve the original table overlap: capsule %s, feet %.3f, eye %.3f, floor hit %.3f, grounded %d, still overlapping %d"),
                            *Position.ToString(),Feet,Eye,Movement->CurrentFloor.HitResult.ImpactPoint.Z,
                            Movement->IsMovingOnGround(),bStillOverlapping));
                        return true;
                    }
                    SupportZ=Movement->CurrentFloor.HitResult.ImpactPoint.Z;
                    Test.AddInfo(FString::Printf(TEXT("Training walking view after settling: capsule %s, feet %.3f, actual support %.3f, eye %.3f"),
                        *Position.ToString(),Feet,SupportZ,Eye));
                    const bool bOriginalFloor=FMath::IsNearlyEqual(SupportZ,0.,.1);
                    const bool bTrainingBodyTop=FMath::IsNearlyEqual(SupportZ,73.7,.1) || FMath::IsNearlyEqual(SupportZ,82.,.1);
                    if (!Test.TestTrue(TEXT("Training settled on the original floor or its overlapping authored furnishing"),
                        (bOriginalFloor || bTrainingBodyTop) && FVector2D(Position.X-760.,Position.Y-5600.).Size()<90.))
                        return true;
                }
                if (!Test.TestTrue(FString::Printf(TEXT("SP3 source observation %d has solid support and 162 cm eye: pawn %s, feet %.3f, support %.3f, eye %.3f"),
                    Visit,*Position.ToString(),Feet,SupportZ,Eye),
                    FMath::Abs(Feet-SupportZ)<7. && FMath::IsNearlyEqual(Eye-Feet,162.,.02))) return true;
                if (Visit == 0 && !Audit.Ready(Test, *Viewport, TEXT("sp3-arrival"), 0)) return false;
                if (Visit == 4 && !Audit.Ready(Test, *Viewport, TEXT("sp3-v4-tall"), 0)) return false;
                if (Visit == 8 && !Audit.Ready(Test, *Viewport, TEXT("sp3-split-gallery"), 0)) return false;
                if (Visit == 9 && !Audit.Ready(Test, *Viewport, TEXT("sp3-training"), 0)) return false;
                if (Visit == 10 && !Audit.Ready(Test, *Viewport, TEXT("sp3-parallel-bowl"), 0)) return false;
                if (Visit == 11 && !Audit.Ready(Test, *Viewport, TEXT("sp3-islands"), 0)) return false;
                if (Visit == 12 && !Audit.Ready(Test, *Viewport, TEXT("sp3-sunken-lounge"), 0)) return false;
                if (Visit == 13 && !Audit.Ready(Test, *Viewport, TEXT("sp3-file-mezzanine"), 0)) return false;
                if (Visit == 14 && !Audit.Ready(Test, *Viewport, TEXT("sp3-flat-lid"), 0)) return false;
                Send(EKeys::RightBracket);
                ++Visit;
                return false;
            }
            if (Mode->GetStop() != 0) return false;
            if (BodyPhase == 0)
            {
                EyeBefore = Walker->FrontRoomsCamera->GetComponentLocation().Z;
                Send(EKeys::C);
                ++BodyPhase;
            }
            else if (BodyPhase == 1)
            {
                if (!Test.TestTrue(TEXT("The real C input selects a 205 cm Relay capsule and retains the same optical height"),
                    Mode->UsesRelayBody() && Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() == 102.5f &&
                    FMath::IsNearlyEqual(EyeBefore, Walker->FrontRoomsCamera->GetComponentLocation().Z, 2.))) return true;
                Send(EKeys::C);
                ++BodyPhase;
            }
            else
            {
                Test.TestTrue(TEXT("Real C input restores the original 175 cm player capsule"),
                    !Mode->UsesRelayBody() && Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() == 87.5f);
                return true;
            }
            return false;
        }

    private:
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        double Deadline;
        double EyeBefore = 0.;
        uint64 CheckAt = 0;
        uint64 TrainingSettleBy = 0;
        bool bReadTrainingPlacement = false;
        int32 Visit = 0;
        int32 BodyPhase = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3LiveRouteTest, "FrontRooms.Structures.SP3.Play.MainField",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3LiveRouteTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP3LiveRoute(*this));
    return true;
}

#endif
