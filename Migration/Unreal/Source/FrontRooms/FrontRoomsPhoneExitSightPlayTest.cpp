#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"

#include "Algo/Count.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FPhoneExitSightRun final : public IAutomationLatentCommand
    {
    public:
        explicit FPhoneExitSightRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 120.)
        {
        }

        ~FPhoneExitSightRun() override
        {
            if (Blocker.IsValid()) Blocker->Destroy();
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The campaign EXIT discovery did not complete step %d."), Step));
                return true;
            }
            UWorld* World = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Mode || !Player) return false;
            if (Mode->IsAtTitle())
            {
                Mode->StartFromTitle(*Player);
                return false;
            }

            AFrontRoomsProceduralWorld* Map = nullptr;
            for (TActorIterator<AFrontRoomsProceduralWorld> It(World); It; ++It)
                if (It->bFollowPlayer) { Map = *It; break; }
            auto* Body = Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>();
            const auto* Phone = Map ? Map->GetPhone() : nullptr;
            if (!Body || !Phone || !PhoneInHand.Ready(*Map) || !Phone->IsActive() || !Map->GetExitDoorEdge().bNorth) return false;

            const int32 Floor = Map->GetOpeningFloor();
            const auto Edge = Map->GetExitDoorEdge();
            const auto Count = [&]()
            {
                const auto* Record = Phone->GetRecords().Floor(Floor);
                return Record ? static_cast<int32>(Algo::CountIf(Record->Marks, [](const FFrontRoomsPhoneMapMark& Mark)
                    { return Mark.Kind == EFrontRoomsPhoneMapMark::Exit; })) : 0;
            };

            constexpr double Tile = frontrooms::migration::MapConstants::CellSizeMeters * 100.;
            const FVector At = Map->GetActorTransform().TransformPosition(
                FVector((Edge.Cell.Y + 1.) * Tile, (Edge.Cell.X + .5) * Tile, 120.));
            const FVector South = Map->GetActorTransform().TransformVectorNoScale(FVector::BackwardVector);
            const FVector BodyAt = At + South * 115. + FVector::UpVector *
                (Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 120.);
            const auto Pose = [&](bool bToward)
            {
                const FRotator Facing = (bToward ? -South : South).Rotation();
                Body->GetCharacterMovement()->StopMovementImmediately();
                Body->SetActorLocationAndRotation(BodyAt, Facing, false, nullptr, ETeleportType::TeleportPhysics);
                Player->SetControlRotation(Facing);
            };

            if (Step == 0)
            {
                if (!Test.TestEqual(TEXT("The active floor has no EXIT discovery on entry"), Count(), 0)) return true;
                Pose(false);
                Map->RefreshAtWorldLocation(BodyAt);
                Advance(*World);
                return false;
            }
            if (World->GetTimeSeconds() < CheckAt) return false;

            if (Step == 1)
            {
                if (!Test.TestEqual(TEXT("A nearby EXIT behind the camera is not charted"), Count(), 0)) return true;
                auto* Door = Map->FindLoadedDoor(Edge);
                if (!Test.TestTrue(TEXT("The real generated leaf is closed"), Door && !Door->IsPassable())) return true;
                AActor* Occluder = World->SpawnActor<AActor>();
                auto* Box = NewObject<UBoxComponent>(Occluder);
                Occluder->AddInstanceComponent(Box);
                Occluder->SetRootComponent(Box);
                Box->InitBoxExtent({8., 90., 100.});
                Box->SetCollisionProfileName(TEXT("BlockAll"));
                Box->RegisterComponent();
                Occluder->SetActorLocation(At + South * 70.);
                Blocker = Occluder;
                Pose(true);
                Advance(*World);
                return false;
            }
            if (Step == 2)
            {
                if (!Test.TestEqual(TEXT("A solid object across the aimed ray prevents discovery"), Count(), 0)) return true;
                Blocker->Destroy();
                Blocker.Reset();
                Advance(*World);
                return false;
            }
            const auto* Record = Phone->GetRecords().Floor(Floor);
            const auto* Door = Map->FindLoadedDoor(Edge);
            Test.TestTrue(TEXT("Looking at the real closed EXIT writes one mark at the landing's front cell"),
                Door && !Door->IsPassable() && Count() == 1 && Record &&
                Record->Marks.Contains(FFrontRoomsPhoneMapMark{EFrontRoomsPhoneMapMark::Exit, Edge.Cell}));
            Test.AddInfo(FString::Printf(TEXT("Campaign floor %d seed %d, EXIT front cell %s, native marks %d."),
                Floor, Map->GetOpeningFloorSeed(), *Edge.Cell.ToString(), Count()));
            return true;
        }

    private:
        void Advance(const UWorld& World)
        {
            ++Step;
            CheckAt = World.GetTimeSeconds() + .45;
        }

        FAutomationTestBase& Test;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        TWeakObjectPtr<AActor> Blocker;
        const double Deadline;
        double CheckAt = 0.;
        int32 Step = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneExitSightTest, "FrontRooms.Phone.Play.ExitSight",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPhoneExitSightTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPhoneExitSightRun(*this));
    return true;
}

#endif
