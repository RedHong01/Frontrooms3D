#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsReception.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    struct FVisit
    {
        bool bExit;
        double Side;
        int32 UniqueMarks;
    };
    constexpr FVisit Route[] = {{false, -1., 1}, {false, -1., 1}, {false, 1., 2}, {true, -1., 3}};

    class FLockedMarkRun final : public IAutomationLatentCommand
    {
    public:
        explicit FLockedMarkRun(FAutomationTestBase& InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.) {}
        ~FLockedMarkRun() override { StopWatchingDoor(); }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Locked phone marker timed out at visit %d, stage %d."), VisitIndex, int32(Stage)));
                return true;
            }
            if (!Mode || !Player || !Viewport->Viewport) return false;
            if (Mode->IsAtTitle())
            {
                Mode->StartFromTitle(*Player);
                return false;
            }
            auto* Map = Mode->GetRuntimeWorld();
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Map || !Pawn || !PhoneInHand.Ready(*Map) || !Map->GetPhone()->IsActive()) return false;
            if (!Test.TestEqual(TEXT("Use the pinned full campaign seed"), Map->Seed, 20656951)) return true;

            const auto& Visit = Route[VisitIndex];
            const double Now = World->GetTimeSeconds();
            if (Stage == EStage::Aim)
            {
                if (Now < ReadyAt) return false;
                if (!AimAtLock(*Map, *Pawn, *Player, Visit)) return true;
                Stage = EStage::Press;
                ReadyAt = Now + .05;
                return false;
            }
            if (Stage == EStage::Press)
            {
                if (Now < ReadyAt) return false;
                if (!Test.TestTrue(TEXT("The actual map door is still locked and the normal E ray hits its leaf"),
                    HitsDoor(*Pawn, *Player))) return true;
                auto* Door = DoorWatch.Get();
                Listener = Door->OnDoorCue.AddLambda([this](const AFrontRoomsStreamedDoor&, const FFrontRoomsDoorCue& Cue)
                {
                    if (Cue.Kind == EFrontRoomsDoorCue::Locked && Cue.bPlayerAction) ++LockedCues;
                });
                Send(*Viewport, *Player, IE_Pressed);
                Stage = EStage::Check;
                ReadyAt = Now + .15;
                return false;
            }

            Send(*Viewport, *Player, IE_Released);
            if (LockedCues == 0 && Now < ReadyAt) return false;
            StopWatchingDoor();
            if (!Test.TestEqual(TEXT("The real E path emitted one accepted locked-door rattle"), LockedCues, 1)) return true;
            const auto* Floor = Map->GetPhone()->GetRecords().Floor(Map->GetOpeningFloor());
            if (!Floor)
            {
                Test.AddError(TEXT("The phone has no record for the current live floor."));
                return true;
            }
            int32 Count = 0;
            for (const auto& Mark : Floor->Marks)
                if (Mark.Kind == EFrontRoomsPhoneMapMark::LockedDoor) ++Count;
            Test.TestEqual(TEXT("No duplicate mark after a fresh rattle on the same cell and floor"), Count, Visit.UniqueMarks);
            Test.TestTrue(FString::Printf(TEXT("The phone records the tried lock from the player's side %s"), *ExpectedCell.ToString()),
                Floor->Marks.Contains(FFrontRoomsPhoneMapMark{EFrontRoomsPhoneMapMark::LockedDoor, ExpectedCell}));
            Test.TestTrue(TEXT("Collecting the mark does not grant either key or unlock the door"),
                !Map->GetReception()->HasKey() && !Map->GetExitInteraction()->HasStairKey());
            ++VisitIndex;
            if (VisitIndex == UE_ARRAY_COUNT(Route)) return true;
            LockedCues = 0;
            Stage = EStage::Aim;
            ReadyAt = Now + .60;
            return false;
        }

    private:
        enum class EStage : uint8 { Aim, Press, Check };

        static void Send(UGameViewportClient& Viewport, APlayerController& Player, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, FInputDeviceId::CreateFromInternalId(0),
                EKeys::E, Event, FPlatformTime::Cycles64()));
        }

        void StopWatchingDoor()
        {
            if (auto* Door = DoorWatch.Get(); Door && Listener.IsValid()) Door->OnDoorCue.Remove(Listener);
            Listener.Reset();
        }

        bool AimAtLock(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, const FVisit& Visit)
        {
            const auto Edge = Visit.bExit ? Map.GetExitDoorEdge() : Map.GetReceptionEdge(0);
            const FIntPoint Across = Edge.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0);
            ExpectedCell = Visit.Side < 0. ? Edge.Cell : Edge.Cell + Across;
            constexpr double Tile = frontrooms::migration::MapConstants::CellSizeMeters * 100.;
            const FVector Local((Edge.Cell.Y + .5 + Across.Y * .5) * Tile,
                (Edge.Cell.X + .5 + Across.X * .5) * Tile, 0.);
            const FVector Centre = Map.GetActorTransform().TransformPosition(Local);
            const FVector Normal = Map.GetActorTransform().TransformVectorNoScale(FVector(Across.Y, Across.X, 0.));
            const FVector Stand = Centre + Normal * (Visit.Side * 112.);
            Map.RefreshAtWorldLocation(Stand);
            auto* Door = Map.FindLoadedDoor(Edge);
            if (!Test.TestTrue(TEXT("Load the actual E1 or EXIT door on the pinned floor"),
                Door && Door->IsOpeningLocked())) return false;
            DoorWatch = Door;

            const FCollisionQueryParams Query(SCENE_QUERY_STAT(PhoneLockedMarkerClient), false, &Pawn);
            FHitResult Floor;
            if (!Test.TestTrue(TEXT("The marked door face has real supporting floor"),
                Map.GetWorld()->LineTraceSingleByChannel(Floor, Stand + FVector::UpVector * 65.,
                    Stand - FVector::UpVector * 35., ECC_Pawn, Query))) return false;
            const FVector Body = Floor.ImpactPoint + FVector::UpVector * (Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.15);
            const FVector Eye = Body + FVector::UpVector * Pawn.FindComponentByClass<UCameraComponent>()->GetRelativeLocation().Z;
            const FVector At = Door->GetActorTransform().TransformPosition(FVector(50., 0., 115.));
            const FRotator View = (At - Eye).Rotation();
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            Pawn.SetActorLocationAndRotation(Body, FRotator(0., View.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
            Player.SetControlRotation(View);
            return true;
        }

        bool HitsDoor(const AFrontRoomsProceduralPreviewCharacter& Pawn, const APlayerController& Player) const
        {
            if (!DoorWatch.IsValid() || !DoorWatch->IsOpeningLocked()) return false;
            const auto Eye = Pawn.FindComponentByClass<UCameraComponent>()->GetComponentLocation();
            const auto Ray = Player.GetControlRotation().Vector() * AFrontRoomsStreamedDoor::Reach;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(PhoneLockedMarkerClient), false, &Pawn);
            FHitResult Hit;
            return Pawn.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Ray, ECC_Visibility, Query) &&
                Hit.GetActor() == DoorWatch.Get();
        }

        FAutomationTestBase& Test;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        const double Deadline;
        double ReadyAt = 0.;
        EStage Stage = EStage::Aim;
        int32 VisitIndex = 0;
        int32 LockedCues = 0;
        FIntPoint ExpectedCell = FIntPoint::ZeroValue;
        TWeakObjectPtr<AFrontRoomsStreamedDoor> DoorWatch;
        FDelegateHandle Listener;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneLockedDoorPlayTest, "FrontRooms.Phone.Play.LockedDoorMarks",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneLockedDoorPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLockedMarkRun(*this));
    return true;
}

#endif
