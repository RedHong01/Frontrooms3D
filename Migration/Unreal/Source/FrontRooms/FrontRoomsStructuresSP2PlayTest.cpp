#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP2Mode.h"
#include "FrontRoomsViewportAudit.h"
#include "../../../UnrealCore/FrontRoomsStructuresWellStops.hpp"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Source=frontrooms::migration::structures_well::view;
    using FSourcePoint=frontrooms::migration::structures_well::Point;
    FVector Cm(FSourcePoint P) { return FVector(P.north,P.east,P.up)*100.; }

    class FSP2Play final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline;
        uint64 WaitUntil=0;
        int32 NextStop=0;
        int32 Phase=0;
        FVector MovedFrom=FVector::ZeroVector;
        FVector BodyFeet=FVector::ZeroVector;
        FVector BodyEye=FVector::ZeroVector;

        void Observe(const AFrontRoomsStructuresSP2Mode& Mode,AFrontRoomsSP2Walker& Walker,int32 Stop)
        {
            const auto& Item=Source::Stops[Stop];
            const auto Point=Source::Place(Item);
            const FVector Expected=Cm(Point.feet);
            const FRotator Rotation(-Point.sourcePitch,Point.sourceYaw,0.);
            const auto& Pose=Mode.GetAuthoredPose();
            auto* Move=Walker.GetCharacterMovement();
            const FVector Feet=Walker.GetActorLocation()-FVector(0.,0.,Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
            FMinimalViewInfo View;
            Walker.CalcCamera(0.f,View);
            const FString Label(UTF8_TO_TCHAR(Item.label));
            Test.TestTrue(FString::Printf(TEXT("SP2 stop %02d: %s has the original pose and view"),Stop,*Label),
                Pose.Index==Stop && Mode.GetStopName()==Label && Pose.Feet.Equals(Expected,.08) &&
                Pose.Eye.Equals(Expected+FVector(0.,0.,Source::Eye*100.f),.08) &&
                Pose.View.Equals(Rotation,.02) && View.Rotation.Equals(Rotation,.04) &&
                FMath::IsNearlyEqual(View.PerspectiveNearClipPlane,Source::Near*100.f,.001f));
            Test.TestTrue(FString::Printf(TEXT("SP2 stop %02d has walkable support: feet %s at %s (movement %d, floor %.2f)"),
                Stop,*Feet.ToString(),*Expected.ToString(),int32(Move->MovementMode),Move->CurrentFloor.HitResult.ImpactPoint.Z),
                Move->IsMovingOnGround() && Move->CurrentFloor.bWalkableFloor &&
                FVector::Dist2D(Feet,Expected)<35. && FMath::Abs(Feet.Z-Expected.Z)<7. &&
                View.Location.Equals(Feet+FVector(0.,0.,Source::Eye*100.f),.08));
        }

    public:
        explicit FSP2Play(FAutomationTestBase& InTest):Test(InTest),Deadline(FPlatformTime::Seconds()+90.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsSP2Walker>(Player->GetPawn()):nullptr;
            if(FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP2 live input timed out at stop %d, phase %d, actual %d."),
                    NextStop,Phase,Mode?Mode->GetStop():-1));
                return true;
            }
            if(!Walker || !Mode || !Viewport->Viewport || GFrameCounter<WaitUntil)return false;
            const auto Send=[&](const FKey& Key,EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
            };
            const auto Tap=[&](const FKey& Key)
            {
                Send(Key,IE_Pressed);
                Send(Key,IE_Released);
                WaitUntil=GFrameCounter+20;
            };
            const auto Feet=[&](){return Walker->GetActorLocation()-FVector(0.,0.,Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());};
            const int32 NumberOfStops=static_cast<int32>(Source::Stops.size());
            if(NextStop<NumberOfStops)
            {
                if(Mode->GetStop()!=NextStop)return false;
                const TCHAR* Frame=NextStop==0?TEXT("sp2-level0-arrival"):NextStop==2?TEXT("sp2-office-overlook"):
                    NextStop==4?TEXT("sp2-run-service-floor"):NextStop==5?TEXT("sp2-f0-gallery"):
                    NextStop==8?TEXT("sp2-f0-pool-deck-dry"):NextStop==9?TEXT("sp2-folded-stair-core"):nullptr;
                if(Frame && !Audit.Ready(Test,*Viewport,Frame,0,10))return false;
                if(NextStop==0)
                {
                    if(!Walker->GetCharacterMovement()->IsMovingOnGround())return false;
                    Test.TestEqual(TEXT("The native map selects the authored Well package"),
                        World->GetOutermost()->GetName(),FString(FrontRoomsStructuresSP2::DryMapPath));
                    Test.TestEqual(TEXT("The eight B3 slopes, two basin exits and two Office approaches are present"),
                        Mode->GetCollision().Flights,12);
                    Test.TestEqual(TEXT("Both original B4-L entrances have a Relay restriction"),
                        Mode->GetCollision().SpiralRelayBlockers.Num(),2);
                    Test.TestEqual(TEXT("22 authored Office L03 fixtures are bound"),Mode->GetUpperFixtures().OfficeTroffers,22);
                    Test.TestEqual(TEXT("53 authored Level 0 L03 fixtures are bound"),Mode->GetUpperFixtures().Level0Troffers,53);
                    Test.TestEqual(TEXT("The F2 lamp under the F3 glass floor is present"),Mode->GetUpperFixtures().GlassUplights,1);
                    Test.TestEqual(TEXT("47 original dry lower fixtures are bound"),Mode->GetLowerFixtures().GetFixtures().Num(),47);
                    Test.TestEqual(TEXT("15 original spiral and laylight spots are bound"),Mode->GetSpiralFixtures().Fixtures().Num(),15);
                    const auto& Furnished=Mode->GetOfficeDressing();
                    Test.TestTrue(FString::Printf(TEXT("Both original Office rooms use their source kits: east %d, south %d"),
                        Furnished.East,Furnished.South),Furnished.East>0 && Furnished.South>0);
                    const FVector Bridge=Cm({-762.1f,13.805f,-754.5f});
                    FHitResult Hit;
                    Test.TestFalse(TEXT("The original east office keep-clear leaves the bridge lane traversable"),
                        World->SweepSingleByChannel(Hit,Bridge,Bridge+FVector(0.,1280.,0.),FQuat::Identity,ECC_Pawn,
                            FCollisionShape::MakeCapsule(29.f,87.5f),
                            FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP2KeepClear),false,Walker)));
                }
                Observe(*Mode,*Walker,NextStop);
                ++NextStop;
                Tap(EKeys::RightBracket);
                return false;
            }
            switch(Phase)
            {
                case 0:
                    if(Mode->GetStop()!=0)return false;
                    Tap(EKeys::LeftBracket);
                    break;
                case 1:
                    if(Mode->GetStop()!=NumberOfStops-1)return false;
                    Observe(*Mode,*Walker,NumberOfStops-1);
                    Tap(EKeys::RightBracket);
                    break;
                case 2:
                    if(Mode->GetStop()!=0)return false;
                    MovedFrom=Feet();
                    Send(EKeys::W,IE_Pressed);
                    break;
                case 3:
                    if(FVector::Dist2D(Feet(),MovedFrom)<16.)return false;
                    Send(EKeys::W,IE_Released);
                    Tap(EKeys::R);
                    break;
                case 4:
                    Observe(*Mode,*Walker,0);
                    BodyFeet=Feet();
                    BodyEye=Walker->FrontRoomsCamera->GetComponentLocation();
                    Tap(EKeys::C);
                    break;
                case 5:
                    Test.TestTrue(TEXT("The C key selects the authored 205 cm body"),Walker->IsRelayBody());
                    Test.TestTrue(TEXT("Changing capsule keeps feet and eye fixed"),Feet().Equals(BodyFeet,2.) &&
                        Walker->FrontRoomsCamera->GetComponentLocation().Equals(BodyEye,2.));
                    for(const auto& Blocker:Mode->GetCollision().SpiralRelayBlockers)
                        Test.TestTrue(TEXT("Relay body enables the scoped B4-L exclusion"),
                            Blocker.IsValid() && Blocker->GetCollisionEnabled()!=ECollisionEnabled::NoCollision);
                    Tap(EKeys::C);
                    break;
                case 6:
                    Test.TestTrue(TEXT("The next C restores the player body"),!Walker->IsRelayBody());
                    for(const auto& Blocker:Mode->GetCollision().SpiralRelayBlockers)
                        Test.TestTrue(TEXT("Player body disables the scoped B4-L exclusion"),
                            Blocker.IsValid() && Blocker->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
                    Tap(EKeys::RightBracket);
                    break;
                case 7:
                    if(Mode->GetStop()!=1)return false;
                    Walker->SetActorLocation(Walker->GetActorLocation()-FVector(0.,0.,6000.),false,nullptr,ETeleportType::TeleportPhysics);
                    WaitUntil=GFrameCounter+20;
                    break;
                default:
                    if(Mode->GetStop()!=0)return false;
                    Observe(*Mode,*Walker,0);
                    return true;
            }
            ++Phase;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2PlayTest,"FrontRooms.Structures.SP2.DryWell.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP2PlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP2Play(*this));
    return true;
}

#endif
