#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    struct FAimCase
    {
        float Motion;
        bool bCancelByMouse;
    };
    constexpr FAimCase Cases[] = {{1.f, false}, {.5f, false}, {0.f, false}, {1.f, true}};

    class FKeyAimClient final : public IAutomationLatentCommand
    {
    public:
        explicit FKeyAimClient(FAutomationTestBase& InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.)
        {
            Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
            if (Motion) SavedMotion = Motion->GetFloat();
        }

        ~FKeyAimClient() override
        {
            if (Motion) Motion->SetWithCurrentPriority(SavedMotion);
        }

        bool Update() override
        {
            if (!Motion)
            {
                Test.AddError(TEXT("The project's real Camera motion setting must exist."));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            UWorld* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? Cast<AFrontRoomsCampaignController>(World->GetFirstPlayerController()) : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Reception key aim timed out in case %d, stage %d."), Index, int32(Stage)));
                return true;
            }
            if (!Mode || !Player || !Viewport->Viewport) return false;
            auto* Map = Mode->GetRuntimeWorld();
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Map || !Pawn)
            {
                Mode->StartFromTitle(*Player);
                return false;
            }

            auto* Gate = Map->GetReception();
            const double Now = World->GetTimeSeconds();
            switch (Stage)
            {
            case EStage::Prepare:
                if (!Map->IsStreamSettled()) return false;  // rooms from behind the title get their collision during the next frames
                if (!Test.TestEqual(TEXT("Use the pinned campaign map seed"), Map->Seed, 20656951)) return true;
                Motion->SetWithCurrentPriority(Cases[Index].Motion);
                if (!Test.TestTrue(TEXT("Find a walkable pose whose view hits the actual key trigger slightly off its root"),
                    Prepare(*Map, *Pawn, *Player))) return true;
                Stage = EStage::Pose;
                StageAt = Now;
                return false;
            case EStage::Pose:
                if (Now - StageAt < .035) return false;
                if (!Test.TestTrue(TEXT("The normal campaign E ray still reaches the authored key"),
                    ReadAim(*Map, *Pawn, *Player))) return true;
                SendKey(*Viewport, *Player, EKeys::E, IE_Pressed);
                Stage = EStage::Press;
                StageAt = Now;
                return false;
            case EStage::Press:
                SendKey(*Viewport, *Player, EKeys::E, IE_Released);
                if (!Gate->IsDoorKeyPresenting() && Now - StageAt < .12) return false;
                if (!Test.TestTrue(TEXT("Normal E presents the real authored key without locking input"),
                    Gate->IsDoorKeyPresenting() && !Player->IsLookInputIgnored() && !Player->IsMoveInputIgnored())) return true;
                if (Cases[Index].bCancelByMouse)
                {
                    BeforeMouse = Player->GetControlRotation();
                    // A yaw-only mouse input must cancel pitch assist despite leaving ordinary pitch untouched.
                    const auto Device = FInputDeviceId::CreateFromInternalId(0);
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, Device, EKeys::MouseX, 3.f,
                        1.f / 60.f, 1, FPlatformTime::Cycles64()));
                }
                AimSeconds = 0.;
                Stage = EStage::Observe;
                return false;
            case EStage::Observe:
                // The assist takes a fifth of a second. Of one frame it counts a tenth at most, however long that frame was.
                AimSeconds += FMath::Min(World->GetDeltaSeconds(), .1f);
                if (AimSeconds < .28) return false;
                const auto View = Player->GetControlRotation();
                if (Cases[Index].bCancelByMouse)
                {
                    Test.TestTrue(TEXT("Actual mouse yaw still reaches the normal Unreal input pipeline"),
                        FMath::Abs(FRotator::NormalizeAxis(View.Yaw - BeforeMouse.Yaw)) > .20);
                    Test.TestTrue(TEXT("Actual active mouse yaw ends the remaining key pitch assist"),
                        FMath::Abs(FRotator::NormalizeAxis(View.Pitch - BeforeMouse.Pitch)) < .12);
                }
                else
                {
                    Test.TestTrue(FString::Printf(TEXT("Motion %.1f completes its measured pitch %.3f°, actual %.3f°"),
                        Cases[Index].Motion, ExpectedPitch, FRotator::NormalizeAxis(View.Pitch)),
                        FMath::IsNearlyEqual(FRotator::NormalizeAxis(View.Pitch), ExpectedPitch, .12));
                    Test.TestTrue(TEXT("Key assistance adds no yaw"),
                        FMath::Abs(FRotator::NormalizeAxis(View.Yaw - Planned.Yaw)) < .10);
                }
                Gate->FinishDoorKeyPickup();
                ++Index;
                if (Index == UE_ARRAY_COUNT(Cases)) return true;
                Stage = EStage::Prepare;
                return false;
            }
            return true;
        }

    private:
        enum class EStage : uint8 { Prepare, Pose, Press, Observe };

        static void SendKey(UGameViewportClient& Viewport, AFrontRoomsCampaignController& Player,
            FKey Key, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, FInputDeviceId::CreateFromInternalId(0),
                Key, Event, FPlatformTime::Cycles64()));
        }

        bool Prepare(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            AFrontRoomsCampaignController& Player)
        {
            auto* Station = Map.GetOpeningStation();
            auto* Gate = Map.GetReception();
            if (!Station || !Station->KeyTarget.IsValid() || !Station->KeyPresentation.IsValid() ||
                !Gate->StartReception(Map.GetReceptionEdge(0), Map.GetReceptionEdge(1), false)) return false;
            auto* Key = Station->KeyTarget.Get();
            Gate->SetTargets(Station->PlacardPose, Station->PlacardTarget.Get(), Key, Station->KeyPresentation.Get());
            const auto* Capsule = Pawn.GetCapsuleComponent();
            const auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
            const double Half = Capsule->GetScaledCapsuleHalfHeight();
            const auto Collision = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Half);
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsKeyAimLive), false, &Pawn);
            auto& World = *Map.GetWorld();
            const auto Centre = Key->Bounds.Origin;
            const auto Root = Station->KeyPresentation->GetComponentLocation();
            double BestBias = .90;
            bool bFound = false;
            for (const FVector Side : {-Map.GetActorForwardVector(), Map.GetActorForwardVector(),
                    -Map.GetActorRightVector(), Map.GetActorRightVector()})
            {
                const auto XY = Centre + Side * 80.;
                FHitResult Floor;
                if (!World.LineTraceSingleByChannel(Floor, FVector(XY.X, XY.Y, 60.), FVector(XY.X, XY.Y, -30.),
                    ECC_Pawn, Query)) continue;
                const FVector At(XY.X, XY.Y, Floor.ImpactPoint.Z + Half + 2.15);
                if (World.OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn, Collision, Query)) continue;
                const FVector Eye = At + FVector::UpVector * Camera->GetRelativeLocation().Z;
                for (const double Weight : {-.85, -.45, 0., .45, .85})
                {
                    const FVector Aim = Centre + FVector::UpVector * (Weight * Key->Bounds.BoxExtent.Z);
                    const FVector Direction = (Aim - Eye).GetSafeNormal();
                    FHitResult Hit;
                    if (!World.LineTraceSingleByChannel(Hit, Eye, Eye + AFrontRoomsStreamedDoor::Reach * Direction,
                        ECC_Visibility, Query) || Hit.GetComponent() != Key) continue;
                    const double Bias = FMath::Abs((Root - Eye).Rotation().Pitch - Direction.Rotation().Pitch);
                    if (Bias <= BestBias || Bias >= 20.) continue;
                    BestBias = Bias;
                    bFound = true;
                    Planned = Direction.Rotation();
                    Point = At;
                }
            }
            if (!bFound) return false;
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            Pawn.SetActorLocationAndRotation(Point, FRotator(0., Planned.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
            Player.SetControlRotation(Planned);
            return true;
        }

        bool ReadAim(const AFrontRoomsProceduralWorld& Map, const AFrontRoomsProceduralPreviewCharacter& Pawn,
            AFrontRoomsCampaignController& Player)
        {
            const auto* Station = Map.GetOpeningStation();
            const auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
            const auto Eye = Camera->GetComponentLocation();
            const auto Direction = Player.GetControlRotation().Vector();
            FHitResult Hit;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsKeyAimLive), false, &Pawn);
            if (!Map.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + AFrontRoomsStreamedDoor::Reach * Direction,
                ECC_Visibility, Query) || Hit.GetComponent() != Station->KeyTarget.Get()) return false;
            const auto Key = Station->KeyPresentation->GetComponentLocation();
            const double Delta = (Key - Eye).Rotation().Pitch - Planned.Pitch;
            ExpectedPitch = Planned.Pitch + FMath::Clamp(Delta, -6., 6.) * Cases[Index].Motion;
            return FMath::Abs(Delta) > .75;
        }

        FAutomationTestBase& Test;
        const double Deadline;
        IConsoleVariable* Motion = nullptr;
        float SavedMotion = 1.f;
        EStage Stage = EStage::Prepare;
        int32 Index = 0;
        double StageAt = 0., AimSeconds = 0.;
        double ExpectedPitch = 0.;
        FRotator Planned = FRotator::ZeroRotator;
        FRotator BeforeMouse = FRotator::ZeroRotator;
        FVector Point = FVector::ZeroVector;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsKeyAimPlayTest, "FrontRooms.Reception.Play.KeyAimAssist",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsKeyAimPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FKeyAimClient(*this));
    return true;
}

#endif
