#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsDoorPeek.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsViewportAudit.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    struct FStand
    {
        FVector Centre;
        FVector Eye;
    };

    class FDoorPeekPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FDoorPeekPlay(FAutomationTestBase& InTest):Test(InTest) {}
        ~FDoorPeekPlay() override
        {
            if (bFixtureLock)
                if (auto* Leaf=Door.Get()) Leaf->SetOpeningLock(bOriginalLock);
        }

        bool Update() override
        {
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The original F1 door peek timed out at phase %d, face %d, door=%s."),
                    int32(Phase),Side,*GetNameSafe(Door.Get())));
                return true;
            }
            if (!Mode || !Player || !Viewport || !Viewport->Viewport) return false;
            auto* Pawn=Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>();
            auto* Map=Mode->GetRuntimeWorld();
            if (!Map || !Pawn || Player->GetViewTarget()!=Pawn || Mode->IsAtTitle())
            {
                if (Mode->IsAtTitle() && FPlatformTime::Seconds()>=NextStart)
                {
                    Tap(*Player,*Viewport,EKeys::SpaceBar);
                    NextStart=FPlatformTime::Seconds()+.8;
                }
                return false;
            }
            const auto* Camera=Pawn->FindComponentByClass<UCameraComponent>();
            if (!Camera) return true;
            if (Phase==EPhase::Find)
            {
                if (!Map->IsStreamSettled()) return false;  // rooms from behind the title get their collision during the next frames
                if (!Pawn->GetCharacterMovement()->IsMovingOnGround() || Player->IsMoveInputIgnored()) return false;
                if (!FindRoomDoor(*Map,*Pawn))
                {
                    Test.AddError(TEXT("No authored closed F1 door on the live streamed map had a reachable pose on both sides."));
                    return true;
                }
                Phase=EPhase::Place;
            }
            auto* Leaf=Door.Get();
            if (!Test.TestNotNull(TEXT("Both peek directions keep the original streamed leaf"),Leaf)) return true;

            if (Phase==EPhase::Place)
            {
                if (Side==1 && !bOriginalLock)
                {
                    // Use this same in-world door's real lock state for the reverse-side priority check.
                    Leaf->SetOpeningLock(true);
                    bFixtureLock=true;
                }
                const FVector Facing=(Pane-Stands[Side].Eye).GetSafeNormal();
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocationAndRotation(Stands[Side].Centre,FRotator(0.,Facing.Rotation().Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(Facing.Rotation());
                Phase=EPhase::Aim;
                AimStable=OpenStable=0;
                return false;
            }
            const FVector Eye=Camera->GetComponentLocation();
            const FVector Direction=Camera->GetForwardVector();
            if (Phase==EPhase::Aim)
            {
                if (!Pawn->GetCharacterMovement()->IsMovingOnGround() ||
                    Map->FindDoorPeek(Eye,Direction,100.,nullptr)!=Leaf) { AimStable=0; return false; }
                if (++AimStable<3) return false;
                Test.AddInfo(FString::Printf(TEXT("Actual F1 peek face %d at %s through leaf %s."),Side,
                    *Eye.ToCompactString(),*GetNameSafe(Leaf)));
                BodyAtUse=Pawn->GetActorLocation();
                UseTime=World->GetTimeSeconds();
                Tap(*Player,*Viewport,EKeys::E);
                Phase=EPhase::Open;
                return false;
            }
            FVector ViewEye;
            FRotator ViewTurn;
            Player->GetPlayerViewPoint(ViewEye,ViewTurn);
            const FVector SideNormal=Frame.Normal()*(Side==0 ? -1. : 1.);
            if (Phase==EPhase::Open)
            {
                if (Pawn->GetDoorPeekWeight()<.99f || ++OpenStable<3) return false;
                if (!Test.TestTrue(TEXT("The actual PlayerCameraManager selects the original 2 cm near plane at the glass"),
                    Player->PlayerCameraManager && FMath::IsNearlyEqual(
                        Player->PlayerCameraManager->GetCameraCacheView().GetFinalPerspectiveNearClipPlane(),2.f,.001f))) return true;
                auto Peek=Pawn->GetDoorPeekEye();
                if (!Test.TestTrue(TEXT("The actual active camera and player-side Relay witness are at the authored 10 cm"),
                    Peek && Peek->Equals(ViewEye,1.5) && FMath::IsNearlyEqual(FVector::DotProduct(ViewEye-Pane,SideNormal),10.,.5) &&
                    FVector::DotProduct(ViewTurn.Vector(),-SideNormal)>.998 &&
                    FMath::IsNearlyEqual(ViewEye.Z,162.,3.) && FVector::DistSquared(Eye,ViewEye)>FMath::Square(15.))) return true;
                if (!Test.TestTrue(TEXT("Look close-up runs in real map time and preserves the actual body and lock"),
                    !World->IsPaused() && World->GetTimeSeconds()>UseTime && Pawn->GetActorLocation().Equals(BodyAtUse,1.5) &&
                    Leaf->IsOpeningLocked()==(bOriginalLock || bFixtureLock) && !Leaf->IsLogicallyOpen() && Leaf->GetDoorOpenAngle()<=2.)) return true;
                if (!HasActualPaneRay(*World,*Pawn,*Leaf,ViewEye,ViewTurn.Vector())) return true;
                auto& FrameShot=Side==0 ? NearShot : FarShot;
                if (!FrameShot.Ready(Test,*Viewport,Side==0?TEXT("campaign-door-peek-side-p"):TEXT("campaign-door-peek-side-s"),0,5))
                    return false;
                TurnAtOpen=ViewTurn;
                Phase=EPhase::Look;
                Looked=0;
                return false;
            }
            if (Phase==EPhase::Look)
            {
                if (++Looked==1) MoveMouse(*Player,*Viewport);
                if (Looked<40) return false;
                PeekTurn=(ViewTurn-TurnAtOpen).GetNormalized();
                Mode->ToggleCampaignPause(*Player);
                if (!Test.TestTrue(TEXT("The sheet lies over the open peek"),Mode->IsCampaignPaused() && Pawn->GetDoorPeekEye().IsSet())) return true;
                Looked=0;
                Phase=EPhase::Sheet;
                return false;
            }
            if (Phase==EPhase::Sheet)
            {
                if (++Looked<20) return false;
                if (Looked==20)
                {
                    Tap(*Player,*Viewport,EKeys::Escape);
                    return false;
                }
                if (Looked<30) return false;
                Test.TestTrue(TEXT("Escape closes the sheet first and leaves the peek"),!Mode->IsCampaignPaused() && Pawn->GetDoorPeekEye().IsSet());
                Tap(*Player,*Viewport,Side==0 ? EKeys::E : EKeys::Escape);
                Phase=EPhase::Return;
                return false;
            }
            if (Phase==EPhase::Compare)
            {
                if (++Looked<5) return false;
                const FRotator Turned=(Player->GetControlRotation()-TurnAtOpen).GetNormalized();
                Test.TestTrue(FString::Printf(TEXT("The mouse turns a peek as it turns the view: %.2f up and %.2f right against %.2f and %.2f"),
                    PeekTurn.Pitch,PeekTurn.Yaw,Turned.Pitch,Turned.Yaw),Turned.Pitch>1. && Turned.Yaw>1. &&
                    FMath::IsNearlyEqual(PeekTurn.Pitch,Turned.Pitch,.2) && FMath::IsNearlyEqual(PeekTurn.Yaw,Turned.Yaw,.2));
                return true;
            }
            if (Pawn->GetDoorPeekEye() || World->GetTimeSeconds()<UseTime+1.) return false;
            if (!Test.TestTrue(TEXT("Actual cancel returns to the base camera without opening the opposite leaf"),
                ViewEye.Equals(Eye,2.) && FVector::DotProduct(ViewTurn.Vector(),Direction)>.998 &&
                Leaf->IsOpeningLocked()==(bOriginalLock || bFixtureLock) && !Leaf->IsLogicallyOpen() && !World->IsPaused())) return true;
            if (++Side==2)
            {
                TurnAtOpen=Player->GetControlRotation();
                MoveMouse(*Player,*Viewport);
                Phase=EPhase::Compare;
                Looked=0;
                return false;
            }
            Phase=EPhase::Place;
            return false;
        }

    private:
        enum class EPhase { Find,Place,Aim,Open,Look,Sheet,Return,Compare };

        /** A small step of the mouse, up and to the right. */
        static void MoveMouse(APlayerController& Player,UGameViewportClient& Viewport)
        {
            for (const FKey& Axis:{EKeys::MouseX,EKeys::MouseY})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Axis,12.f,1.f/60.f,1,FPlatformTime::Cycles64()));
        }

        static void Tap(APlayerController& Player,UGameViewportClient& Viewport,const FKey& Key)
        {
            for (auto Event:{IE_Pressed,IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
        }

        static TOptional<FStand> Ground(AFrontRoomsProceduralPreviewCharacter& Pawn,FVector Feet)
        {
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsF1PeekStand),false,&Pawn);
            FHitResult Floor;
            auto* World=Pawn.GetWorld();
            if (!World->LineTraceSingleByChannel(Floor,Feet+FVector::UpVector*50.,
                Feet-FVector::UpVector*80.,ECC_Visibility,Query) || Floor.ImpactNormal.Z<.6) return {};
            const auto* Capsule=Pawn.GetCapsuleComponent();
            const FVector Base=Floor.ImpactPoint+FVector::UpVector*2.2;
            const FVector Centre=Base+FVector::UpVector*Capsule->GetScaledCapsuleHalfHeight();
            if (World->OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),Query)) return {};
            return FStand{Centre,Base+FVector::UpVector*162.};
        }

        bool FindRoomDoor(AFrontRoomsProceduralWorld& Map,AFrontRoomsProceduralPreviewCharacter& Pawn)
        {
            for (TActorIterator<AFrontRoomsStreamedDoor> Doors(Map.GetWorld());Doors;++Doors)
            {
                FrontRoomsDoorPeek::FFrame Candidate;
                if (!Doors->GetOrdinaryPeekLeaf(Candidate.Leaf) || !Map.CanPeekDoor(**Doors)) continue;
                const FVector Face=Candidate.Centre();
                if (FMath::Abs(Pawn.GetActorLocation().Z-Candidate.Leaf.GetLocation().Z)>140.) continue;
                TOptional<FStand> Valid[2];
                for (int32 Index=0;Index<2;++Index)
                {
                    const FVector Normal=Candidate.Normal()*(Index==0 ? -1. : 1.);
                    for (double Offset:{75.,85.,95.})
                    {
                        const FVector Feet=FVector(Face.X,Face.Y,Candidate.Leaf.GetLocation().Z)+Offset*Normal;
                        auto Stand=Ground(Pawn,Feet);
                        if (!Stand) continue;
                        const FVector Forward=(Face-Stand->Eye).GetSafeNormal();
                        FHitResult Solid;
                        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsF1PeekTarget),false,&Pawn);
                        Map.GetWorld()->LineTraceSingleByChannel(Solid,Stand->Eye,Stand->Eye+Forward*240.,ECC_Visibility,Query);
                        if (Solid.GetActor()!=*Doors) continue;
                        if (Map.FindDoorPeek(Stand->Eye,Forward,Solid.Distance+2.,nullptr)!=*Doors) continue;
                        Valid[Index]=MoveTemp(Stand);
                        break;
                    }
                }
                if (!Valid[0] || !Valid[1]) continue;
                Door=*Doors;
                Frame=Candidate;
                Pane=Face;
                bOriginalLock=Doors->IsOpeningLocked();
                for (int32 Index=0;Index<2;++Index) Stands[Index]=Valid[Index].GetValue();
                return true;
            }
            return false;
        }

        bool HasActualPaneRay(UWorld& World,const APawn& Pawn,const AFrontRoomsStreamedDoor& Leaf,
            FVector Start,FVector Forward)
        {
            const FVector End=Start+Forward*45.;
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsF1PeekRay),false,&Pawn);
            const bool bPane=World.LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Query) &&
                Hit.GetActor()==&Leaf && Leaf.PassesPlayerVisionLite(Hit.GetComponent(),Hit.ImpactPoint);
            if (!Test.TestTrue(TEXT("The camera looks through a real glass aperture while the same leaf blocks a raw sight ray"),
                bPane)) return false;
            Query.AddIgnoredActor(&Leaf);
            return Test.TestFalse(TEXT("An actual point behind the glass is clear once the player-side ray passes the lite"),
                World.LineTraceTestByChannel(Hit.ImpactPoint+Forward*6.,End,ECC_Visibility,Query));
        }

        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+80.;
        EPhase Phase=EPhase::Find;
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        FrontRoomsDoorPeek::FFrame Frame;
        FrontRoomsViewportAudit::FFrame NearShot,FarShot;
        FStand Stands[2];
        FVector Pane,BodyAtUse;
        double NextStart=0.,UseTime=0.;
        FRotator TurnAtOpen,PeekTurn;
        int32 Side=0,AimStable=0,OpenStable=0,Looked=0;
        bool bOriginalLock=false,bFixtureLock=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsF1DoorPeekPlay,"FrontRooms.Doors.Peek.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsF1DoorPeekPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDoorPeekPlay(*this));
    return true;
}

#endif
