#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
// The title puts the first floor up 384 m to the east, out of its sight, and moves it behind the player's door at the start. What is kept
// as a place in the world has to move with it. So a floor taken over from the title is held against the same one, put up where it is played.

#include "FrontRoomsProceduralWorld.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsWalkableStairScene.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "../../../UnrealCore/FrontRoomsFirstRoom.hpp"
#include "../../../UnrealCore/FrontRoomsMapData.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"
#include "../../../UnrealCore/FrontRoomsTitleStream.hpp"
#include "../../../UnrealCore/FrontRoomsTitleWarmup.hpp"

namespace
{
    namespace Desk = frontrooms::migration::first_room;
    using frontrooms::migration::MapConstants;
    using frontrooms::migration::TitleStream;
    using frontrooms::migration::TitleWarmup;

    /** What a floor keeps of its first room: places, in centimetres of the map's own, and what the phone was given of the plan. */
    struct FKept
    {
        uint64 Plan = 0;
        TMap<FString, FVector> Places;
        TOptional<FIntPoint> Reader;
        TArray<FIntPoint> Route;
        int32 WaitingLamps = 0;     // Lamps that stay dark until the entrance opens.
    };

    /** Floor 1 behind the title's door, with a player in its reception and the entrance shut behind them. */
    struct FStartedFloor
    {
        static constexpr float Step = .1f;
        UWorld* World = nullptr;
        AFrontRoomsProceduralWorld* Map = nullptr;
        AFrontRoomsProceduralPreviewCharacter* Player = nullptr;
        APlayerController* Controller = nullptr;
        int32 WaitingLamps = 0;

        ~FStartedFloor()
        {
            if (!World) return;
            World->EndPlay(EEndPlayReason::Quit);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
            CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);   // whole maps would stay in memory until the last test is through
        }

        /** Put up where it is played, or prepared behind the title and taken over from there, as a normal start has it. */
        bool Open(FAutomationTestBase& Test, const FFrontRoomsGameRules& Rules, bool bFromTitle)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("World for the first floor"), World)) return false;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            World->InitializeActorsForPlay(FURL());
            World->GetWorldSettings()->NotifyBeginPlay();

            // As AFrontRoomsTitleCamera::BuildWarmupSlot has it.
            constexpr int32 OpeningChunks = 25;
            constexpr float RoomCm = TitleStream::Length * 100.f;
            constexpr float DoorNorth = TitleWarmup::SlotDoorMetres * 100.f, RearNorth = DoorNorth - TitleStream::RoomCount * RoomCm;
            const FVector StandIn(DoorNorth - 300., 25650., 162.);
            const FVector Parking = bFromTitle ? FVector(0., TitleWarmup::SlotEastMetres * 100., 0.) : FVector::ZeroVector;
            const FTransform Origin(Parking);
            Map = World->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(), Origin);
            if (!Test.TestNotNull(TEXT("The campaign's map"), Map)) return false;
            Map->Seed = Rules.bHallScene ? 20656955 : 20656951;     // the first of these floors has the hall behind the glass
            Map->ChunkRadius = 2;
            Map->bUseAuthoredModules = Map->bUseReceptionOpening = Map->bUseExitSequence = true;
            Map->Rules = Rules;
            Map->bFollowPlayer = false;
            if (bFromTitle) Map->Tags.AddUnique(TEXT("FrontRooms.TitleWarmLamps"));
            Map->ConfigureTitleHandoff(StandIn, DoorNorth, RearNorth, Parking);
            Map->FinishSpawning(Origin);
            if (bFromTitle)
            {
                Map->SetActorTickEnabled(false);
                for (int32 Frame = 0; Frame < 20000 && Map->GetLoadedChunkCount() < OpeningChunks; ++Frame)
                    if (!Map->AdvanceTitlePrebuild()) break;
                // The player leaves the title two rooms later than it had reckoned with, so the floor goes north as well.
                constexpr float Late = 2.f * RoomCm;
                if (!Test.TestTrue(TEXT("The prepared floor is taken over"), Map->GetLoadedChunkCount() == OpeningChunks &&
                    Map->ActivateTitlePrebuild(StandIn + FVector(Late, 0., 0.), DoorNorth + Late, RearNorth + Late))) return false;
                // The game goes on with ContinueAt, which rests until the next frame. All of a test is one frame.
                if (!Test.TestTrue(TEXT("It goes on where the player is"),
                    Map->RefreshAtWorldLocation(Map->GetPreviewSpawnWorldLocation()))) return false;
            }
            if (!Test.TestEqual(TEXT("Loaded chunks"), Map->GetLoadedChunkCount(), OpeningChunks)) return false;
            Map->bFollowPlayer = true;
            const FVector Entrance = Map->GetActorTransform().InverseTransformPosition(Map->GetEntranceWorldLocation()) / (MapConstants::CellSizeMeters * 100.);
            for (int32 North = -8; North <= 8; ++North)
                for (int32 East = -8; East <= 8; ++East)
                {
                    const auto Lamp = Map->GetLampNow({FMath::FloorToInt32(Entrance.Y) + East, FMath::FloorToInt32(Entrance.X) + North});
                    WaitingLamps += Lamp.kind != frontrooms::migration::ModuleLamp::Off && Lamp.level <= 0.f;
                }

            const FVector Door = Map->GetEntranceWorldLocation(), North = Map->GetActorForwardVector();
            for (const double At : {-130., -90.}) Map->UpdateOpeningEntrance(Door + North * At, Step);
            for (const double At : {-45., 410.})
                for (int32 Count = 0; Count < 12; ++Count) Map->UpdateOpeningEntrance(Door + North * At, Step);
            if (!Test.TestTrue(TEXT("The entrance is shut behind the player"), Map->IsEntranceSealed())) return false;

            FActorSpawnParameters Always;
            Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Door + North * 500. + FVector(0., 0., 88.), FRotator::ZeroRotator, Always);
            Controller = World->SpawnActor<APlayerController>();
            if (!Test.TestTrue(TEXT("First person player"), Player && Controller)) return false;
            World->AddController(Controller);
            Controller->Possess(Player);
            Map->TickActor(Step, LEVELTICK_All, Map->PrimaryActorTick);
            return Test.TestTrue(TEXT("The Relay is on this floor"), Map->GetRelay()->ReadDirector().armed);
        }

        /** Does what a player does in the room, and notes every place that the game has worked out for it. */
        bool Read(FAutomationTestBase& Test, FKept& Kept) const
        {
            const auto Keep = [&](const TCHAR* Name, const FVector& At, bool bInRoom)
            {
                constexpr double CellCm = MapConstants::CellSizeMeters * 100.;
                const FVector Place = Map->GetActorTransform().InverseTransformPosition(At);
                Kept.Places.Add(Name, Place);
                if (bInRoom) Test.TestTrue(FString::Printf(TEXT("%s: in the reception"), Name),
                    Map->IsFirstRoomCell(FIntPoint(FMath::FloorToInt32(Place.Y / CellCm), FMath::FloorToInt32(Place.X / CellCm))));
            };
            const auto HitOn = [](const TWeakObjectPtr<UPrimitiveComponent>& Target)
            {
                FHitResult Hit;
                Hit.Component = Target;
                Hit.bBlockingHit = true;
                Hit.ImpactPoint = Hit.Location = Target->Bounds.Origin;
                return Hit;
            };
            const auto& Station = *Map->GetOpeningStation();
            auto* Terminal = Map->GetDeskTerminal();
            auto* Gate = Map->GetReception();
            auto* Exit = Map->GetExitInteraction();
            Kept.Plan = Map->GetOpeningPlanHash();
            Keep(TEXT("The plan on the wall"), Station.PlacardPose.GetLocation(), true);
            Keep(TEXT("What the plan is fixed to"), Station.PlacardAnchor.GetLocation(), true);
            Keep(TEXT("The stair key's hook"), Station.FloorKeyPose.GetLocation(), true);

            // What hangs on the map goes with it by itself.
            Keep(TEXT("The entrance"), Map->GetEntranceWorldLocation(), false);
            if (const auto* Door = Map->FindLoadedDoor(Map->GetReceptionEdge(0))) Keep(TEXT("The lobby door"), Door->GetActorLocation(), false);
            if (const auto* Door = Map->FindLoadedDoor(Map->GetExitDoorEdge())) Keep(TEXT("The EXIT"), Door->GetActorLocation(), false);
            if (const auto* Stair = Map->GetOutgoingStair()) Keep(TEXT("The stairs"), Stair->ToWorld({0.f, 0.f, 0.f}), false);
            if (const auto* Handset = Station.DeskPhone.Get()) Keep(TEXT("The phone on the desk"), Handset->GetComponentLocation(), true);
            if (Terminal) Keep(TEXT("The terminal's screen"), Terminal->GetScreenPose().GetLocation(), true);
            if (const auto* Hall = Map->GetHall(); Hall && Hall->Body.IsValid())
                Keep(TEXT("The Relay behind the glass"), Hall->Body->GetActorLocation(), false);

            // The television's light is cut off above its screen by a mask, which knows the lamp's place.
            const auto* Tv = Station.Television.Get();
            if (!Test.TestNotNull(TEXT("The television"), Tv)) return false;
            TInlineComponentArray<USpotLightComponent*> Lamps(Map);
            const auto* Lamp = Lamps.FindByPredicate([Tv](const USpotLightComponent* Light)
                { return Light->GetComponentLocation().Equals(Tv->ScreenWorldPosition(), .01); });
            const auto* Mask = Lamp ? Cast<UMaterialInstanceDynamic>((*Lamp)->LightFunctionMaterial) : nullptr;
            FLinearColor From = FLinearColor::Transparent;
            if (!Test.TestTrue(TEXT("The television lights the room through its mask"),
                Mask && Mask->GetVectorParameterValue(FMaterialParameterInfo(TEXT("StationTvLampAt")), From))) return false;
            Keep(TEXT("Where the television's light comes from"), FVector(From.R, From.G, From.B), true);

            if (Terminal)
            {
                // With the phone in the hand its first page signs in, and that puts the plan on the phone.
                if (!Test.TestTrue(TEXT("The phone is taken"), Map->TakeDeskPhone())) return false;
                Terminal->OnMemoOpened.Broadcast(Desk::PassMemo);
                Test.TestTrue(TEXT("Signed in"), Map->GetDesk()->SignedIn());
            }
            else
            {
                // In the older room reading the plan for five seconds does it, and draws a line under the words that lead on.
                const FHitResult Hit = HitOn(Station.PlacardTarget);
                const FVector Front = Station.PlacardPose.GetRotation().GetForwardVector(), Eye = Hit.ImpactPoint + Front * 140.;
                if (!Test.TestTrue(TEXT("The plan opens"), Gate->HandleUse(Controller, Eye, -Front, Hit) && Gate->IsCloseUpOpen())) return false;
                for (const float Seconds : {5.1f, .3f}) Gate->TickPlayer(Controller, Eye, -Front, Hit, 0.f, Seconds);
                Gate->HandleEscape();
                TInlineComponentArray<USceneComponent*> Parts(Map);
                const auto* Line = Parts.FindByPredicate([](const USceneComponent* Part)
                    { return Part->ComponentHasTag(TEXT("FrontRooms.Reception.KeyLine")); });
                if (!Test.TestTrue(TEXT("The plan was read and its line is drawn"), Gate->HasRead() && Line)) return false;
                Keep(TEXT("The line on the plan"), (*Line)->GetComponentLocation(), true);
            }
            const auto* Record = Map->GetPhone()->GetRecords().Floor(1);
            if (!Test.TestTrue(TEXT("The plan is on the phone"), Record && Record->bHasPlan)) return false;
            Kept.Reader = Record->YouAreHere;
            Kept.Route = Record->Route;
            Test.TestTrue(TEXT("It says YOU ARE HERE, in the reception"), Kept.Reader.IsSet() && Map->IsFirstRoomCell(*Kept.Reader));

            TOptional<FVector> Told;
            const FDelegateHandle Listener = Exit->OnStairKeyTaken.AddLambda([&Told](FVector At) { Told = At; });
            const FHitResult Key = HitOn(Map->GetExitEnvironment()->StairKeyTarget);
            const bool bTaken = Exit->HandleUse(Controller, Key.ImpactPoint + FVector(0., 0., 20.), Key) && Exit->IsStairKeyTaken();
            Exit->OnStairKeyTaken.Remove(Listener);
            if (!Test.TestTrue(TEXT("The stair key is taken"), bTaken && Told.IsSet())) return false;
            Keep(TEXT("Where the stair key was taken"), *Told, true);
            const auto& Director = Map->GetRelay()->ReadDirector();
            const TOptional<FVector> First = Map->GetRelay()->WorldPoint(Director.queuedPoint);
            if (!Test.TestTrue(TEXT("The Relay hears of it"), Director.hasQueuedDevice && First.IsSet())) return false;
            Keep(TEXT("Where the Relay will look first"), *First, true);
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleSlotPlacesTest, "FrontRooms.Title.SlotPlaces",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleSlotPlacesTest::RunTest(const FString&)
{
    auto Rules = FFrontRoomsGameRules::Current();
    Rules.bKeepRecords = false;
    Rules.bRaiseSignsIn = false;    // Nobody has to hold the phone up here: the terminal's first page signs in.
    for (const bool bOlder : {false, true})
    {
        const TCHAR* Room = bOlder ? TEXT("The older room") : TEXT("The room");
        if (bOlder) Rules.bOneDoor = Rules.bDeskTerminal = Rules.bHallScene = false;
        FKept Own, Taken;
        for (const bool bFromTitle : {false, true})
        {
            FStartedFloor Floor;
            auto& Kept = bFromTitle ? Taken : Own;
            if (!Floor.Open(*this, Rules, bFromTitle) || !Floor.Read(*this, Kept)) return false;
            Kept.WaitingLamps = Floor.WaitingLamps;
        }
        AddInfo(FString::Printf(TEXT("%s: %d places compared"), Room, Own.Places.Num()));
        TestTrue(FString::Printf(TEXT("%s: the same floor either way"), Room), Own.Plan != 0 && Taken.Plan == Own.Plan);
        TestTrue(FString::Printf(TEXT("%s: as many lamps wait for the entrance to open (%d, and %d after a start from the title)"), Room,
            Own.WaitingLamps, Taken.WaitingLamps), Own.WaitingLamps > 0 && Taken.WaitingLamps == Own.WaitingLamps);
        for (const auto& Place : Own.Places)
        {
            const FVector* At = Taken.Places.Find(Place.Key);
            TestTrue(FString::Printf(TEXT("%s: %s belongs at %s and is at %s after a start from the title"), Room, *Place.Key,
                *Place.Value.ToString(), At ? *At->ToString() : TEXT("no place")), At && At->Equals(Place.Value, .1));
        }
        TestTrue(FString::Printf(TEXT("%s: the phone's plan has the same YOU ARE HERE, and the way out begins there"), Room),
            Own.Reader.IsSet() && Taken.Reader == Own.Reader && Own.Route.Num() == 3 && Taken.Route == Own.Route);
    }

    // The older room again. Where its plan cannot be opened a look of two seconds counts, and that asks where the plan hangs.
    FStartedFloor Floor;
    if (!Floor.Open(*this, Rules, true)) return false;
    const auto& Station = *Floor.Map->GetOpeningStation();
    const FVector Front = Station.PlacardPose.GetRotation().GetForwardVector(), Eye = Station.PlacardPose.GetLocation() + Front * 140.;
    Station.PlacardTarget->DestroyComponent();
    Floor.Map->GetReception()->TickPlayer(Floor.Controller, Eye, -Front, FHitResult(), 2.1f, 2.1f);
    TestTrue(TEXT("The older room: looking at the plan counts as reading it after a start from the title"), Floor.Map->GetReception()->HasRead());
    return !HasAnyErrors();
}
#endif
