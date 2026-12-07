#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;

    class FPlaySP5 final : public IAutomationLatentCommand
    {
    public:
        explicit FPlaySP5(FAutomationTestBase& InTest)
            : Test(InTest), Timeout(FPlatformTime::Seconds() + 70.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Player ? Cast<AFrontRoomsStructuresSP5Walker>(Player->GetPawn()) : nullptr;
            if (FPlatformTime::Seconds() > Timeout)
            {
                Test.AddError(FString::Printf(TEXT("SP5 live test timed out at phase %d, feet %s."), Step,
                    Pawn ? *Pawn->GetFeet().ToString() : TEXT("no walker")));
                return true;
            }
            if (!World || !Viewport->Viewport || GFrameCounter <= NextFrame) return false;
            if (Step == 12)
            {
                FString Package = World->GetPackage()->GetName();
                if (Package != FrontRoomsStructuresGallery::HubPath)
                {
                    if (!Package.EndsWith(TEXT("/UEDPIE_0_Structures_Hub"))) return false;
                }
                auto* Session = World->GetGameInstance()->GetSubsystem<UFrontRoomsStructuresSP5Session>();
                Test.TestTrue(TEXT("The actual zero travel returned to Hub, released the SP5 scene and saved the open leaf/stop with restored power"),
                    !OldScene.IsValid() && Session && Session->SavedState.DoorOpen() &&
                    !Session->SavedState.Tripped() && Session->SavedStop == 1);
                return true;
            }
            if (!Mode || !Pawn || !Mode->GetScene().IsBuilt()) return false;

            const auto Send = [&](const FKey& Key, EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event, FPlatformTime::Cycles64()));
            };
            const auto Press = [&](const FKey& Key)
            {
                Send(Key, IE_Pressed);
                Send(Key, IE_Released);
                NextFrame = GFrameCounter + 2;
            };
            const auto& Scene = Mode->GetScene();
            const auto& State = Scene.GetState();
            const auto Feet = ToLocal(Pawn->GetFeet());
            const auto Grounded = [&] { return Pawn->GetCharacterMovement()->IsMovingOnGround(); };
            const auto Ray = [&](Source::Vec3 Origin, Source::Vec3 Direction, float Length)
            {
                FHitResult Hit;
                return World->LineTraceSingleByChannel(Hit, ToWorld(Origin), ToWorld(Origin + Direction * Length),
                    ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP5Test), false, Pawn));
            };

            switch (Step)
            {
            case 0:
            {
                if (!Grounded()) return false;
                Test.TestTrue(TEXT("Arrival uses the authored grounded stop and normal 1.75 metre capsule"), FMath::Abs(Feet.z - 1.5f) < .02f &&
                    FMath::IsNearlyEqual(Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), PlayerHeight * .5f));
                Test.TestEqual(TEXT("Source furniture, services, frame, moving leaf and crossbar mount"), Scene.MountedKits(), 213);
                Test.TestEqual(TEXT("99 architectural bodies, 15 kit sidecar boxes, four witness primitives and the placard board mount"), Scene.StaticCollisionCount(), 119);
                TArray<UInstancedStaticMeshComponent*> Batches;
                Scene.GetSceneActor()->GetComponents(Batches);
                int32 StaticKits = 0;
                for (const auto* Batch : Batches)
                {
                    StaticKits += Batch->GetInstanceCount();
                    Test.TestTrue(TEXT("Each batch has its actual FBX and no render-body collision"), Batch->GetStaticMesh() &&
                        Batch->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                        Batch->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/FrontRooms/UnityImported/Props/")));
                }
                Test.TestEqual(TEXT("All static kit transforms entered the renderer"), StaticKits, 211);
                Test.TestTrue(TEXT("The actual terminal slot is open at one metre and blocked at standing eye height"),
                    !Ray({4.5f, Source::Bay + 1.f, 38.7f}, Source::Ahead, .5f) &&
                    Ray({4.5f, Source::Bay + Source::StandingEye, 38.7f}, Source::Ahead, .5f));
                FHitResult Slot;
                const float Half = Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                const bool bBlocked = World->SweepSingleByChannel(Slot, ToWorld({4.5f, Source::Bay, 38.45f}) + FVector::UpVector * (Half + 3.),
                    ToWorld({4.5f, Source::Bay, 39.45f}) + FVector::UpVector * (Half + 3.), FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeCapsule(30.f, Half), FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP5Slot), false, Pawn));
                Test.TestTrue(TEXT("The ordinary walker capsule cannot exit through the 1.2 m terminal slot"), bBlocked && Slot.bBlockingHit);
                for (float Partition : {9.f, 18.f})
                    Test.TestFalse(TEXT("The real centre ray can pass the retained fire-compartment opening"),
                        Ray({0.f, Source::FloorAt(Partition - .05f) + Source::StandingEye, Partition - 1.1f}, Source::Ahead, 1.2f));
                Test.TestFalse(TEXT("Dock-lamp state is off on the entry side"), State.DockStripWanted());
                Press(EKeys::E);
                break;
            }
            case 1:
            {
                Test.TestFalse(TEXT("E on the spawn deck cannot use the distant goal collider"), State.DoorOpen());
                const Source::Vec3 Floor{0.f, Source::FloorAt(25.f), 25.f};
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocationAndRotation(ToWorld(Floor) + FVector::UpVector * (PlayerHeight * .5f + 4.),
                    FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator::ZeroRotator);
                Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
                break;
            }
            case 2:
                if (!Grounded()) return false;
                Test.TestTrue(TEXT("The nearby actual camera hit resolves the original crossbar prompt"), Pawn->DescribeGoal() == Source::GoalPrompt::OpenFromBar);
                Send(EKeys::E, IE_Pressed);
                NextFrame = GFrameCounter + 4;
                break;
            case 3:
            {
                const auto* Collision = Scene.GetGoalCollision();
                Test.TestTrue(TEXT("A real E press turns the leaf and its physical collider by 95 degrees, and wakes the dock state"),
                    Collision && State.DoorOpen() && State.DockStripPowered() &&
                    FMath::IsNearlyEqual(Collision->GetComponentRotation().Yaw, -95., .01));
                Test.TestTrue(TEXT("The open slab clears the sight line while its moveable body still blocks in its new pose"),
                    Pawn->DescribeGoal() == Source::GoalPrompt::None && Collision && Collision->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
                Send(EKeys::E, IE_Repeat);
                NextFrame = GFrameCounter + 4;
                break;
            }
            case 4:
                Test.TestTrue(TEXT("Holding its key does not activate a second goal action"), State.DoorOpen());
                Send(EKeys::E, IE_Released);
                Send(EKeys::W, IE_Pressed);
                break;
            case 5:
                if (Feet.z < 28.f || !Grounded()) return false;
                Send(EKeys::W, IE_Released);
                Test.TestTrue(TEXT("The first-person walker can cross the unlocked opening onto the retained dock floor"),
                    FMath::Abs(Feet.y - Source::Dock) < .10f && State.DockStripPowered());
                Press(EKeys::T);
                break;
            case 6:
                Test.TestTrue(TEXT("T trips supply and masks the current dock request"), State.Tripped() && State.DockStripWanted() && !State.DockStripPowered());
                Press(EKeys::L);
                break;
            case 7:
                Test.TestTrue(TEXT("L restores the same native power state"), !State.Tripped() && State.DockStripPowered());
                Press(EKeys::RightBracket);
                break;
            case 8:
                if (!Grounded()) return false;
                Test.TestTrue(TEXT("Next-stop input goes to the original grounded shaft pose"),
                    Pawn->GetStop() == 1 && FMath::Abs(Feet.z - Source::Stops()[1].floor.z) < .02f);
                Press(EKeys::C);
                break;
            case 9:
                Test.TestTrue(TEXT("The Relay sizing input keeps the original eye height, with a 2.05 m body"),
                    Pawn->IsRelayBody() && FMath::IsNearlyEqual(Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), RelayHeight * .5f) &&
                    FMath::IsNearlyEqual(Pawn->FrontRoomsCamera->GetComponentLocation().Z - Pawn->GetFeet().Z, Source::StandingEye * 100., .01));
                Press(EKeys::C);
                break;
            case 10:
                Test.TestFalse(TEXT("C restores the standing walker"), Pawn->IsRelayBody());
                Press(EKeys::R);
                break;
            case 11:
                if (!Grounded()) return false;
                Test.TestTrue(TEXT("R re-enters the current deterministic shaft stop"), Pawn->GetStop() == 1 &&
                    FMath::Abs(Feet.z - Source::Stops()[1].floor.z) < .02f);
                if (!World->URL.HasOption(TEXT("StructuresGallery"))) return true;
                OldScene = const_cast<AActor*>(Scene.GetSceneActor());
                Press(EKeys::Zero);
                break;
            }
            ++Step;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        TWeakObjectPtr<AActor> OldScene;
        int32 Step = 0;
        uint64 NextFrame = 0;
        const double Timeout;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5DryPlay, "FrontRooms.Structures.SP5.Dry.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5DryPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPlaySP5(*this));
    return true;
}

#endif