#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStreamedWindow.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FGlassShotPlay : public IAutomationLatentCommand
    {
    public:
        explicit FGlassShotPlay(FAutomationTestBase& InTest):Test(InTest) {}
        ~FGlassShotPlay() override
        {
            if (bHold) Key(EKeys::E,IE_Released);
            if (bWalk) Key(EKeys::W,IE_Released);
            if (Motion) Motion->Set(SavedMotion,ECVF_SetByConsole);
        }

        bool Update() override
        {
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Live regular-window glass shot timed out at stage %d, hold %.3f on %s."),
                    int32(Stage),Window.IsValid()?Window->PaneHoldSeconds():0.f,*GetNameSafe(Window.Get())));
                return true;
            }
            if (!Mode || !Player || !Viewport->Viewport) return false;
            Controller=Player;
            auto* Map=Mode->GetRuntimeWorld();
            auto* Pawn=Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>();
            if (!Map || !Pawn || Player->GetViewTarget()!=Pawn || Mode->IsAtTitle())
            {
                if (Mode->IsAtTitle() && FPlatformTime::Seconds()>=NextStart)
                {
                    Key(EKeys::SpaceBar,IE_Pressed);
                    Key(EKeys::SpaceBar,IE_Released);
                    NextStart=FPlatformTime::Seconds()+.8;
                }
                return false;
            }
            const auto* Camera=Pawn->FindComponentByClass<UCameraComponent>();
            if (!Camera || !Player->PlayerCameraManager) return false;
            if (Stage==EStage::Find)
            {
                if (!Map->IsStreamSettled()) return false;  // rooms from behind the title get their collision during the next frames
                if (!Pawn->GetCharacterMovement()->IsMovingOnGround() || Player->IsMoveInputIgnored()) return false;
                Motion=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
                if (!Test.TestNotNull(TEXT("Real camera motion setting"),Motion) ||
                    !Test.TestTrue(TEXT("Found an intact real campaign pane with a clear authored step-in"),Locate(*Map,*Pawn)))
                    return true;
                SavedMotion=Motion->GetFloat();
                Motion->Set(1.f,ECVF_SetByConsole);
                Place(*Pawn,*Player);
                Stage=EStage::AimOn;
                return false;
            }
            auto* Pane=Window.Get();
            if (!Test.TestNotNull(TEXT("The original pane stays streamed during the test"),Pane)) return true;
            const FMinimalViewInfo& ActualView=Player->PlayerCameraManager->GetCameraCacheView();
            switch (Stage)
            {
            case EStage::AimOn:
            case EStage::AimOff:
                if (!Pawn->GetCharacterMovement()->IsMovingOnGround() || !RayFindsPane(*Pawn,*Pane,
                    Camera->GetComponentLocation(),Camera->GetForwardVector()))
                {
                    AimStable=0;
                    return false;
                }
                if (++AimStable<3) return false;
                Key(EKeys::E,IE_Pressed);
                bHold=true;
                Stage=Stage==EStage::AimOn ? EStage::HoldOn : EStage::HoldOff;
                return false;
            case EStage::HoldOn:
                if (Pane->PaneHoldSeconds()<.38f) return false;
                {
                    const FVector Body=Pawn->GetActorLocation();
                    const double At=FVector::DotProduct(Body-Plane,Side);
                    const double Travel=FVector::Dist2D(Body,OriginalStand);
                    Test.AddInfo(FString::Printf(TEXT("Motion ON: body moved %.2f cm to %.2f cm from the pane, FOV %.3f, base %.3f."),
                        Travel,At,ActualView.FOV,Camera->FieldOfView));
                    if (!Test.TestTrue(TEXT("Real E holds the same first crack and sweeps to the original 55 cm stand"),
                        !Pane->IsOpen() && FMath::IsNearlyEqual(At,55.,3.) && Travel>=35. && Travel<=67. &&
                        Pawn->GetWindowGlassWeight()>.75f && ActualView.FOV<Camera->FieldOfView-1.)) return true;
                }
                Key(EKeys::E,IE_Released);
                bHold=false;
                ReleasedAt=World->GetTimeSeconds();
                Stage=EStage::ReleaseOn;
                return false;
            case EStage::ReleaseOn:
                if (World->GetTimeSeconds()-ReleasedAt<.30) return false;
                if (!Test.TestTrue(TEXT("Real E release returns to the original view and retains the first crack"),
                    Pawn->GetWindowGlassWeight()<.002f && !Pane->IsOpen() && Pane->PaneHoldSeconds()>=.35f &&
                    FMath::IsNearlyEqual(ActualView.FOV,Camera->FieldOfView,.15f))) return true;
                Banked=Pane->PaneHoldSeconds();
                Motion->Set(0.f,ECVF_SetByConsole);
                Place(*Pawn,*Player);
                Stage=EStage::AimOff;
                return false;
            case EStage::HoldOff:
            {
                if (!bSentWalk && Pane->PaneHoldSeconds()>Banked+.04f)
                {
                    Key(EKeys::W,IE_Pressed);
                    bWalk=bSentWalk=true;
                }
                if (Pane->PaneHoldSeconds()>=Banked+.22f && bWalk)
                {
                    if (!CheckOff(*Pawn,*Camera,ActualView)) return true;
                    Key(EKeys::W,IE_Released);
                    bWalk=false;
                }
                if (!Pane->IsOpen()) return false;
                if (!CheckOff(*Pawn,*Camera,ActualView)) return true;
                using frontrooms::migration::WindowUnits;
                const float Hold = Pane->PaneHoldSeconds();
                const float Weight = Pawn->GetWindowGlassWeight();
                Test.AddInfo(FString::Printf(TEXT("Shatter at %.8f seconds, camera weight %.6f, W sent %d, paused %d."),
                    Hold, Weight, bSentWalk, World->IsPaused()));
                Test.TestTrue(TEXT("The uninterrupted second E resumes the bank and shatters the original pane with Camera Motion off"),
                    bSentWalk && Weight==0.f && Hold/WindowUnits::Hold+WindowUnits::Slack>=1.f && !World->IsPaused());
                Test.TestFalse(TEXT("The original pane collider is removed after shattering"),
                    RayFindsPane(*Pawn,*Pane,Camera->GetComponentLocation(),Camera->GetForwardVector()));
                return true;
            }
            case EStage::Find:
                return false;
            }
            return true;
        }

    private:
        enum class EStage { Find,AimOn,HoldOn,ReleaseOn,AimOff,HoldOff };

        void Key(const FKey& Name,EInputEvent Event)
        {
            auto* View=GEngine ? GEngine->GameViewport.Get() : nullptr;
            if (auto* Player=Controller.Get();Player && View && View->Viewport)
                Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Name,Event,FPlatformTime::Cycles64()));
        }

        void Place(AFrontRoomsProceduralPreviewCharacter& Pawn,APlayerController& Player)
        {
            const FRotator Facing=(Target-OriginalEye).Rotation();
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            Pawn.SetActorLocationAndRotation(OriginalStand,FRotator(0.,Facing.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
            Player.SetControlRotation(Facing);
            AimStable=0;
        }

        bool CheckOff(const AFrontRoomsProceduralPreviewCharacter& Pawn,const UCameraComponent& Camera,
            const FMinimalViewInfo& ActualView)
        {
            return Test.TestTrue(TEXT("Motion OFF suppresses camera and body moves while a real W is held against the interaction lock"),
                FMath::IsNearlyEqual(FVector::Dist2D(Pawn.GetActorLocation(),OriginalStand),0.,2.) &&
                ActualView.Location.Equals(Camera.GetComponentLocation(),1.5) &&
                FMath::IsNearlyEqual(ActualView.FOV,Camera.FieldOfView,.15f));
        }

        static bool RayFindsPane(const APawn& Pawn,const AFrontRoomsStreamedWindow& Window,FVector Eye,FVector Forward)
        {
            FHitResult Hit;
            return Pawn.GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Forward*AFrontRoomsStreamedWindow::Reach,
                ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(ActualGlassShotPane),false,&Pawn)) &&
                Hit.GetActor()==&Window && Window.AimTarget(Hit.GetComponent())==EFrontRoomsWindowTarget::Pane;
        }

        bool Locate(AFrontRoomsProceduralWorld& Map,AFrontRoomsProceduralPreviewCharacter& Pawn)
        {
            auto* World=Pawn.GetWorld();
            const auto* Capsule=Pawn.GetCapsuleComponent();
            const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ActualGlassShotStand),false,&Pawn);
            for (TActorIterator<AFrontRoomsStreamedWindow> It(World);It;++It)
            {
                if (!It->HasAuthoredFrame() || It->IsOpen() || It->PaneHoldSeconds()>0.f ||
                    Map.FindLoadedWindow(It->GetEdgeKey())!=*It) continue;
                const FVector Aim=It->OpeningCenterWorld();
                for (const double Sign:{-1.,1.})
                {
                    const FVector Direction=It->GetActorForwardVector().GetSafeNormal2D()*Sign;
                    const FVector Ground=It->GetActorLocation()+Direction*105.;
                    FHitResult Surface;
                    if (!World->LineTraceSingleByChannel(Surface,Ground+FVector::UpVector*40.,
                        Ground-FVector::UpVector*70.,ECC_Visibility,Query) || Surface.ImpactNormal.Z<.6) continue;
                    const FVector Feet=Surface.ImpactPoint+FVector::UpVector*2.5;
                    const FVector Centre=Feet+FVector::UpVector*Capsule->GetScaledCapsuleHalfHeight();
                    const FVector Eye=Feet+FVector::UpVector*162.;
                    if (!RayFindsPane(Pawn,**It,Eye,(Aim-Eye).GetSafeNormal()) ||
                        World->OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,Shape,Query) ||
                        World->SweepTestByChannel(Centre,Centre-Direction*50.,FQuat::Identity,ECC_Pawn,Shape,Query)) continue;
                    Window=*It;
                    Plane=Aim;
                    Side=Direction;
                    Target=Aim;
                    OriginalStand=Centre;
                    OriginalEye=Eye;
                    return true;
                }
            }
            return false;
        }

        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+90.;
        EStage Stage=EStage::Find;
        TWeakObjectPtr<APlayerController> Controller;
        TWeakObjectPtr<AFrontRoomsStreamedWindow> Window;
        FVector Plane,Side,Target,OriginalStand,OriginalEye;
        IConsoleVariable* Motion=nullptr;
        float SavedMotion=1.f,Banked=0.f;
        double NextStart=0.,ReleasedAt=0.;
        int32 AimStable=0;
        bool bHold=false,bWalk=false,bSentWalk=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGlassShotPlay,"FrontRooms.Windows.GlassShot.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsGlassShotPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FGlassShotPlay(*this));
    return true;
}

#endif
