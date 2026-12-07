#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsViewportAudit.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SphereComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Study=frontrooms::migration::run_study;
    using Variant=Study::LengthVariant;

    class FSP7RelayEntrance final : public IAutomationLatentCommand
    {
    public:
        explicit FSP7RelayEntrance(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsRunStudyWalker>():nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                if (Player && Client->Viewport && bMoving) Move(*Player,*Client,false);
                Test.AddError(FString::Printf(TEXT("SP7 static Relay route timed out in phase %d, waypoint %d, pawn %s."),
                    int32(Phase),Waypoint,Walker?*Walker->GetActorLocation().ToCompactString():TEXT("unavailable")));
                return true;
            }
            if (!Rig || !Walker || !Client->Viewport || !Player->IsLocalController() || Player->GetViewTarget()!=Walker)
                return false;
            const auto& Capsule=*Walker->GetCapsuleComponent();
            const bool bGrounded=Walker->GetCharacterMovement()->IsMovingOnGround();
            const FVector Feet=Walker->GetActorLocation()-FVector::UpVector*Capsule.GetScaledCapsuleHalfHeight();

            switch (Phase)
            {
                case EPhase::Lengths:
                {
                    if (!bGrounded) return false;
                    const auto Actual=Mode->ReadStudyPreferences().variant;
                    if (Actual!=Expected || (bLengthRequested && LastRig.Get()==Rig)) return false;
                    if (!Test.TestTrue(TEXT("The six native length choices share the real corridor entry point"),
                        FMath::Abs(Feet.X+200.)<4. && FMath::Abs(Feet.Y)<4. && FMath::Abs(Feet.Z)<4.)) return true;
                    if (!CheckRig(*Rig,*World,*Walker)) return true;
                    SeenMask|=1u<<uint32(Actual);
                    if (SeenMask==0x3fu && Actual==Variant::Plain42)
                    {
                        Tap(*Player,*Client,EKeys::C);
                        Phase=EPhase::RelayBody;
                        return false;
                    }
                    LastRig=Rig;
                    Expected=Study::NextLength(Actual);
                    bLengthRequested=true;
                    Tap(*Player,*Client,EKeys::V);
                    return false;
                }
                case EPhase::RelayBody:
                    if (!bGrounded || Capsule.GetScaledCapsuleHalfHeight()<100.f) return false;
                    if (!Test.TestTrue(TEXT("The live C body is 205 cm tall, 30 cm in radius and keeps the 162 cm eye"),
                        FMath::IsNearlyEqual(Capsule.GetScaledCapsuleHalfHeight(),102.5f) &&
                        FMath::IsNearlyEqual(Capsule.GetScaledCapsuleRadius(),30.f) &&
                        FMath::IsNearlyEqual(Walker->FrontRoomsCamera->GetComponentLocation().Z-Feet.Z,162.,.1) &&
                        CheckAisle(*World,*Walker,Capsule.GetScaledCapsuleHalfHeight()))) return true;
                    Tap(*Player,*Client,EKeys::C);
                    Phase=EPhase::StandingBody;
                    return false;
                case EPhase::StandingBody:
                    if (!bGrounded || Capsule.GetScaledCapsuleHalfHeight()>90.f) return false;
                    if (!Test.TestTrue(TEXT("The standing pawn has the same original dry right passage"),
                        FMath::IsNearlyEqual(Capsule.GetScaledCapsuleHalfHeight(),87.5f) &&
                        CheckAisle(*World,*Walker,Capsule.GetScaledCapsuleHalfHeight()))) return true;
                    Tap(*Player,*Client,EKeys::O);
                    Phase=EPhase::DoorChoice;
                    return false;
                case EPhase::DoorChoice:
                    if (!Mode->GetFrameChoices().doorEntrance) return false;
                    Phase=EPhase::WalkToDoor;
                    return false;
                case EPhase::WalkToDoor:
                    if (!WalkTo(*Walker,*Player,*Client,{-109.,0.})) return false;
                    Move(*Player,*Client,false);
                    if (!bGrounded || Walker->GetVelocity().Size2D()>4.) return false;
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Tap(*Player,*Client,EKeys::E);
                    Phase=EPhase::DoorOpen;
                    return false;
                case EPhase::DoorOpen:
                {
                    const TInlineComponentArray<UBoxComponent*> Boxes(Rig);
                    const auto* Door=Boxes.FindByPredicate([](const UBoxComponent* Part)
                    {
                        return Part->GetName().StartsWith(TEXT("SP7EntranceLeafCollision"));
                    });
                    if (!Door || !FMath::IsNearlyEqual((*Door)->GetAttachParent()->GetRelativeRotation().Yaw,-95.,.1))
                        return false;
                    Phase=EPhase::WalkPast;
                    return false;
                }
                case EPhase::WalkPast:
                    while (Waypoint<UE_ARRAY_COUNT(Path))
                    {
                        if (!WalkTo(*Walker,*Player,*Client,Path[Waypoint])) return false;
                        ++Waypoint;
                    }
                    Move(*Player,*Client,false);
                    Phase=EPhase::Complete;
                    return false;
                case EPhase::Complete:
                    if (!bGrounded || Walker->GetVelocity().Size2D()>4.) return false;
                    if (!Test.TestTrue(TEXT("Normal keys open the Run door and take the standing pawn around the Relay through FD1"),
                        Feet.X>919. && FMath::Abs(Feet.Y-38.)<24. && FMath::Abs(Feet.Z)<5. &&
                        FMath::IsNearlyEqual(Capsule.GetScaledCapsuleHalfHeight(),87.5f))) return true;
                    Player->SetControlRotation(FRotator(0.,161.,0.));
                    return Audit.Ready(Test,*Client,TEXT("sp7-original-static-relay-from-fd1"),0,4);
            }
            return true;
        }

    private:
        enum class EPhase { Lengths,RelayBody,StandingBody,DoorChoice,WalkToDoor,DoorOpen,WalkPast,Complete };

        static void Key(APlayerController& Player,UGameViewportClient& Client,const FKey& Value,EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),Value,Event,
                FPlatformTime::Cycles64()));
        }

        static void Tap(APlayerController& Player,UGameViewportClient& Client,const FKey& Value)
        {
            Key(Player,Client,Value,IE_Pressed);
            Key(Player,Client,Value,IE_Released);
        }

        void Move(APlayerController& Player,UGameViewportClient& Client,bool bEnable)
        {
            if (bMoving==bEnable) return;
            for (const FKey& Value:{EKeys::LeftShift,EKeys::Up})
                Key(Player,Client,Value,bEnable?IE_Pressed:IE_Released);
            bMoving=bEnable;
        }

        bool WalkTo(AFrontRoomsRunStudyWalker& Walker,APlayerController& Player,UGameViewportClient& Client,FVector2D Target)
        {
            const FVector Difference=FVector(Target.X,Target.Y,Walker.GetActorLocation().Z)-Walker.GetActorLocation();
            if (Difference.Size2D()<13.) return true;
            Player.SetControlRotation(Difference.Rotation());
            Move(Player,Client,true);
            return false;
        }

        static bool CheckAisle(UWorld& World,const APawn& Walker,float HalfHeight)
        {
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP7StaticRelayBody),false,&Walker);
            const auto Shape=FCollisionShape::MakeCapsule(30.f,HalfHeight);
            const double Z=HalfHeight+2.0;
            const auto Blocked=[&](FVector A,FVector B)
            {
                return World.SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Query);
            };
            return Blocked({470.,-111.,Z},{730.,-111.,Z}) &&
                Blocked({470.,-60.,Z},{730.,-60.,Z}) &&
                !Blocked({470.,58.,Z},{760.,58.,Z}) &&
                !Blocked({842.,38.,Z},{957.,38.,Z});
        }

        bool CheckRig(const AFrontRoomsRecedingRun& Rig,UWorld& World,const AFrontRoomsRunStudyWalker& Walker)
        {
            const TInlineComponentArray<UCapsuleComponent*> Bodies(&Rig);
            const TInlineComponentArray<USphereComponent*> Heads(&Rig);
            const TInlineComponentArray<UDynamicMeshComponent*> Draws(&Rig);
            if (!Test.TestTrue(TEXT("Each Run length owns one source capsule and one independent head"),
                Bodies.Num()==1 && Heads.Num()==1)) return false;
            const auto* Body=Bodies[0];
            const auto* Head=Heads[0];
            const auto* Mesh=Draws.FindByPredicate([](const UDynamicMeshComponent* Part)
            {
                return Part->GetMaterial(0) && Part->GetMaterial(0)->GetFName()==TEXT("M_SP3RelayWitness");
            });
            const bool Pose=Mesh && (*Mesh)->GetMesh() && (*Mesh)->GetMesh()->TriangleCount()==1600 &&
                (*Mesh)->GetRelativeTransform().TransformPosition(FVector(1050.,1629.998779296875,900.)).Equals(FVector(600.,-60.,0.),.03) &&
                (*Mesh)->GetRelativeTransform().TransformVectorNoScale(FVector(-1.1920929e-7,-1.00000012,0.)).Equals(FVector::ForwardVector,.00001) &&
                (*Mesh)->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Body->GetComponentLocation().Equals(FVector(600.,-60.,87.5),.03) &&
                Head->GetComponentLocation().Equals(FVector(600.,-60.,190.),.03) &&
                FMath::IsNearlyEqual(Body->GetUnscaledCapsuleRadius(),30.f) &&
                FMath::IsNearlyEqual(Body->GetUnscaledCapsuleHalfHeight(),87.5f) &&
                FMath::IsNearlyEqual(Head->GetUnscaledSphereRadius(),15.f);
            if (!Test.TestTrue(TEXT("The stock Relay uses the exact source pose, two shapes, and source surface"),Pose)) return false;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP7StaticRelayElements),false,&Walker);
            FHitResult BodyHit,HeadHit;
            return Test.TestTrue(TEXT("The source body and head physically block independent rays at 30 and 15 cm"),
                World.LineTraceSingleByChannel(BodyHit,{550.,-60.,86.},{650.,-60.,86.},ECC_Pawn,Query) &&
                World.LineTraceSingleByChannel(HeadHit,{550.,-60.,190.},{650.,-60.,190.},ECC_Pawn,Query) &&
                BodyHit.GetComponent()==Body && HeadHit.GetComponent()==Head &&
                FMath::IsNearlyEqual(BodyHit.ImpactPoint.X,570.,.2) && FMath::IsNearlyEqual(HeadHit.ImpactPoint.X,585.,.2));
        }

        inline static const FVector2D Path[]={{100.,0.},{418.,58.},{806.,58.},{945.,38.}};
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline=FPlatformTime::Seconds()+115.;
        EPhase Phase=EPhase::Lengths;
        Variant Expected=Variant::Plain42;
        TWeakObjectPtr<const AFrontRoomsRecedingRun> LastRig;
        uint32 SeenMask=0;
        int32 Waypoint=0;
        bool bLengthRequested=false,bMoving=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP7StaticRelayPlay,"FrontRooms.Run.Entrance.StaticRelay.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP7StaticRelayPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP7RelayEntrance(*this));
    return true;
}

#endif
