#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsWalkableStairScene.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace FrontRoomsCampaignFloorTestAccess
{
    enum class EProgress : uint8 { Waiting, Arrived, Failed };

    struct FGroundedPose
    {
        FVector Centre;
        FVector Eye;
    };

    inline TOptional<FGroundedPose> GroundAt(const AFrontRoomsProceduralPreviewCharacter& Pawn,FVector FloorPoint)
    {
        const auto* Capsule=Pawn.GetCapsuleComponent();
        const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
        if (!Capsule || !Camera) return {};
        const auto& World=*Pawn.GetWorld();
        const auto Query=FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsB1Fixture),false,&Pawn);
        FHitResult Floor;
        if (!World.LineTraceSingleByChannel(Floor,FloorPoint+FVector::UpVector*65.,
            FloorPoint-FVector::UpVector*45.,ECC_Pawn,Query) || Floor.ImpactNormal.Z<.9 ||
            FMath::Abs(Floor.ImpactPoint.Z-FloorPoint.Z)>12.) return {};
        const double Half=Capsule->GetScaledCapsuleHalfHeight();
        const double Radius=Capsule->GetScaledCapsuleRadius();
        const FVector Centre(FloorPoint.X,FloorPoint.Y,Floor.ImpactPoint.Z+Half+2.2);
        if (World.OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Radius,Half),Query)) return {};
        return FGroundedPose{Centre,Centre+FVector::UpVector*Camera->GetRelativeLocation().Z};
    }

    inline bool Place(AFrontRoomsProceduralPreviewCharacter& Pawn,APlayerController& Player,
        const FGroundedPose& Pose,FVector LookAt)
    {
        const FRotator View=(LookAt-Pose.Eye).Rotation();
        auto* Movement=Pawn.GetCharacterMovement();
        Pawn.ConsumeMovementInputVector();
        Movement->StopMovementImmediately();
        if (!Pawn.SetActorLocationAndRotation(Pose.Centre,FRotator(0.,View.Yaw,0.),false,nullptr,
            ETeleportType::TeleportPhysics)) return false;
        Player.SetControlRotation(View);
        return true;
    }

    // Use the original keys and door contact. The test repositions the real pawn on supported geometry
    // so the gameplay tick is still the sole owner of sealing the exit, generating and entering B1.
    class FFirstLowerFloor
    {
    public:
        template <class TReport>
        EProgress Update(TReport& Test,AFrontRoomsProceduralWorld& Map,
            AFrontRoomsProceduralPreviewCharacter& Pawn,APlayerController& Player,const UGameViewportClient& Client)
        {
            const auto Key=[&](EInputEvent Event)
            {
                Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),
                    EKeys::E,Event,FPlatformTime::Cycles64()));
            };
            if (bUseDown)
            {
                Key(IE_Released);
                bUseDown=false;
            }
            const auto Use=[&]
            {
                Key(IE_Pressed);
                bUseDown=true;
            };
            const auto Fail=[&](const TCHAR* Why)
            {
                Test.AddError(FString::Printf(TEXT("B1 fixture phase %d, floor %d, seed %d: %s"),GetPhase(),
                    Map.GetOpeningFloor(),Map.GetOpeningFloorSeed(),Why));
                return EProgress::Failed;
            };
            if (Map.GetOpeningFloor()==2)
            {
                if (Phase!=EPhase::AwaitB1)
                    return Fail(TEXT("The floor changed before this fixture entered the real exit."));
                const auto* Station=Map.GetOpeningStation();
                if (!Station || Station->AuthoredPropsBuilt==0 || Player.IsMoveInputIgnored()) return EProgress::Waiting;
                Test.AddInfo(FString::Printf(TEXT("Actual EXIT %s changed LEVEL 0 to B1 at seed %d; %d station props."),
                    bStair?TEXT("stairs"):TEXT("C22"),Map.GetOpeningFloorSeed(),Station->AuthoredPropsBuilt));
                return EProgress::Arrived;
            }
            if ((Map.Seed!=20656951 && Map.Seed!=20656953) || Map.GetOpeningFloor()!=1)
                return Fail(TEXT("The fixture requires one of the two pinned campaign openings."));
            const auto Query=FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsB1Use),false,&Pawn);
            auto* Exit=Map.GetExitInteraction();
            const auto Edge=Map.GetExitDoorEdge();
            if (!Exit || !Exit->IsActive() || !Exit->IsExitDoor(Edge)) return EProgress::Waiting;

            switch (Phase)
            {
            case EPhase::FindKey:
                if (!Map.IsStreamSettled()) return EProgress::Waiting;  // rooms from behind the title get their collision during the next frames
                if (Exit->IsUnlocked())
                {
                    Phase=EPhase::FindExit;
                    return EProgress::Waiting;
                }
                if (const auto* Station=Map.GetOpeningStation();Station && Exit->HasFloorKeyRule())
                {
                    const auto* Fixtures=Map.GetExitEnvironment();
                    const auto* Target=Fixtures?Fixtures->StairKeyTarget.Get():nullptr;
                    if (!Target) return Fail(TEXT("The L0 EXIT key has no interaction target."));
                    const auto At=Target->Bounds.Origin;
                    const FVector Facing=Station->FloorKeyPose.GetRotation().GetForwardVector();
                    const FVector Side=FVector::CrossProduct(FVector::UpVector,Facing).GetSafeNormal();
                    for (const FVector Dir:{Facing,-Facing,Side,-Side})
                        for (const double Distance:{75.,95.,125.,165.,185.})
                        {
                            FVector Feet=At+Dir*Distance;
                            Feet.Z=Map.GetActorLocation().Z;
                            if (AimHit(Pawn,Player,Feet,At,Query,nullptr,Target))
                            {
                                Test.AddInfo(FString::Printf(TEXT("Aiming E at the actual L0 EXIT key %s from %s."),
                                    *GetNameSafe(Target),*Feet.ToCompactString()));
                                Phase=EPhase::TakeKey;
                                return EProgress::Waiting;
                            }
                        }
                }
                return Fail(TEXT("No supported source view reaches the real L0 stair key."));
            case EPhase::TakeKey:
                Use();
                Phase=EPhase::KeyInHand;
                return EProgress::Waiting;
            case EPhase::KeyInHand:
                if (Exit->HasStairKey() && !Exit->IsStairKeyPresenting()) Phase=EPhase::FindExit;
                return EProgress::Waiting;
            case EPhase::FindExit:
            {
                constexpr double Tile=frontrooms::migration::MapConstants::CellSizeMeters*100.;
                const auto MapPose=Map.GetActorTransform();
                Into=MapPose.TransformVectorNoScale(Edge.bNorth?FVector::ForwardVector:FVector::RightVector);
                Threshold=MapPose.TransformPosition(FVector((Edge.Cell.Y+(Edge.bNorth?1.:.5))*Tile,
                    (Edge.Cell.X+(Edge.bNorth?.5:1.))*Tile,0.));
                if (!Map.RefreshAtWorldLocation(Threshold-Into*105.))
                    return Fail(TEXT("Unable to stream the actual outbound approach."));
                auto* Door=Map.FindLoadedDoor(Edge);
                if (!Door) return Fail(TEXT("The actual EXIT leaf is not streamed."));
                bStair=Map.GetWalkableStair()!=nullptr;
                if (Exit->IsUnlocked())
                {
                    Phase=EPhase::ReleaseExit;
                    return EProgress::Waiting;
                }
                const FVector Lock=Door->GetActorTransform().TransformPosition(FVector(55.,0.,110.));
                const FVector Anchor(Lock.X,Lock.Y,Threshold.Z);
                const FVector Across=FVector::CrossProduct(FVector::UpVector,Into);
                for (const double Distance:{105.,145.,185.})
                    for (const double Shift:{0.,-36.,36.})
                        if (AimHit(Pawn,Player,Anchor-Into*Distance+Across*Shift,Lock,Query,Door,nullptr))
                        {
                            Phase=EPhase::UseExit;
                            return EProgress::Waiting;
                        }
                return Fail(TEXT("No supported source view reaches the production EXIT leaf."));
            }
            case EPhase::UseExit:
                Use();
                Phase=EPhase::ReleaseExit;
                return EProgress::Waiting;
            case EPhase::ReleaseExit:
                if (!Exit->IsUnlocked() || Exit->IsUnlockInProgress()) return EProgress::Waiting;
                if (auto* Door=Map.FindLoadedDoor(Edge))
                {
                    const auto Hinge=Door->GetActorTransform();
                    bool bReleased=Door->IsPassable();
                    for (const double Side:{1.,-1.})
                    {
                        if (bReleased) break;
                        bReleased=Door->TryBodyOpen(Hinge.TransformPosition(FVector(50.,Side*40.,0.)),
                            Hinge.TransformVectorNoScale(FVector(0.,-Side*25.,0.)),.10f,false,1.f);
                    }
                    if (bReleased) Phase=EPhase::EnterExit;
                }
                return EProgress::Waiting;
            case EPhase::EnterExit:
            {
                const auto* Door=Map.FindLoadedDoor(Edge);
                if (!Door || !Door->IsPassable()) return EProgress::Waiting;
                const auto* Stair=Map.GetWalkableStair();
                const FVector Feet=Stair?Stair->ToWorld({.70f,0.f,1.42f}):Threshold+Into*142.;
                const auto Pose=GroundAt(Pawn,Feet);
                if (!Pose || !Place(Pawn,Player,*Pose,Pose->Eye+Into*120.))
                    return Fail(TEXT("The real exit volume has no supported seal-depth pose."));
                Phase=EPhase::AwaitB1;
                return EProgress::Waiting;
            }
            case EPhase::AwaitB1:
                return EProgress::Waiting;
            }
            return Fail(TEXT("Unknown traversal phase."));
        }

        int32 GetPhase() const { return int32(Phase); }

    private:
        enum class EPhase : uint8 { FindKey, TakeKey, KeyInHand, FindExit, UseExit, ReleaseExit, EnterExit, AwaitB1 };

        static bool AimHit(AFrontRoomsProceduralPreviewCharacter& Pawn,APlayerController& Player,FVector Feet,
            FVector Target,const FCollisionQueryParams& Query,const AActor* Actor,const UPrimitiveComponent* Component)
        {
            const auto Pose=GroundAt(Pawn,Feet);
            if (!Pose) return false;
            FHitResult Hit;
            const FVector End=Pose->Eye+(Target-Pose->Eye).GetSafeNormal()*AFrontRoomsStreamedDoor::Reach;
            return Pawn.GetWorld()->LineTraceSingleByChannel(Hit,Pose->Eye,End,ECC_Visibility,Query) &&
                (!Actor || Hit.GetActor()==Actor) && (!Component || Hit.GetComponent()==Component) &&
                Place(Pawn,Player,*Pose,Target);
        }

        EPhase Phase=EPhase::FindKey;
        FVector Threshold=FVector::ZeroVector,Into=FVector::ForwardVector;
        bool bUseDown=false,bStair=false;
    };
}

#endif
