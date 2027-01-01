#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayBody.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsRuleGoldens.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "../../../UnrealCore/FrontRoomsFirstRoom.hpp"
#include "../../../UnrealCore/FrontRoomsRelayPace.hpp"
#include "../../../UnrealCore/FrontRoomsRunRecords.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"

namespace
{
    namespace Desk = frontrooms::migration::first_room;

    /** Floor 1 of the campaign's seed in a world of its own, its entrance shut behind a player who stands at the guard's desk. */
    struct FFirstRoom
    {
        static constexpr float Step = .1f;
        UWorld* World = nullptr;
        AFrontRoomsProceduralWorld* Map = nullptr;
        AFrontRoomsProceduralPreviewCharacter* Player = nullptr;
        APlayerController* Controller = nullptr;
        UFrontRoomsPlayerPhoneComponent* Phone = nullptr;

        ~FFirstRoom()
        {
            if (!World) return;
            World->EndPlay(EEndPlayReason::Quit);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        bool Open(FAutomationTestBase& Test, const FFrontRoomsGameRules& Rules, int32 Seed = 20656951)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            if (!Test.TestNotNull(TEXT("World for the first room"), World)) return false;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            World->InitializeActorsForPlay(FURL());
            World->GetWorldSettings()->NotifyBeginPlay();
            Map = World->SpawnActorDeferred<AFrontRoomsProceduralWorld>(AFrontRoomsProceduralWorld::StaticClass(), FTransform::Identity);
            if (!Test.TestNotNull(TEXT("Streamed campaign"), Map)) return false;
            Map->Seed = Seed;
            Map->ChunkRadius = 1;
            Map->bUseAuthoredModules = Map->bUseReceptionOpening = Map->bUseExitSequence = true;
            Map->Rules = Rules;
            Map->FinishSpawning(FTransform::Identity);
            const FVector Door = Map->GetEntranceWorldLocation(), North = Map->GetActorForwardVector();
            for (const double At : {-130., -90.}) Map->UpdateOpeningEntrance(Door + North * At, Step);
            for (const double At : {-45., 410.})
                for (int32 Count = 0; Count < 12; ++Count) Map->UpdateOpeningEntrance(Door + North * At, Step);
            if (!Test.TestTrue(TEXT("The entrance is sealed behind the player"), Map->IsEntranceSealed())) return false;

            FActorSpawnParameters Always;
            Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Player = World->SpawnActor<AFrontRoomsProceduralPreviewCharacter>(Door + North * 500. + FVector(0., 0., 88.), FRotator::ZeroRotator, Always);
            Controller = World->SpawnActor<APlayerController>();
            if (!Test.TestTrue(TEXT("First person player"), Player && Controller)) return false;
            World->AddController(Controller);
            Controller->Possess(Player);
            Phone = Map->GetPhone();
            return Test.TestTrue(TEXT("The phone of the run"), Phone != nullptr);
        }

        /** To a place of the room, as its markers give them, looking at another one; the eye of a standing player. */
        void Stand(Desk::Place At, FVector Look) const
        {
            const FVector Floor = PlaceInWorld({At.x, 0.f, At.z});
            const double Eye = Player->FindComponentByClass<UCameraComponent>()->GetComponentLocation().Z - Player->GetActorLocation().Z;
            Player->SetActorLocation(Floor + FVector(0., 0., 162. - Eye), false, nullptr, ETeleportType::TeleportPhysics);
            Controller->SetControlRotation((Look - EyeAt()).Rotation());
            Player->FindComponentByClass<UCameraComponent>()->SetWorldRotation(Controller->GetControlRotation());
        }
        FVector EyeAt() const { return Player->FindComponentByClass<UCameraComponent>()->GetComponentLocation(); }
        FVector PlaceInWorld(Desk::Place At) const
        {
            // The monitor stands at a known place of the room, so the room's corner follows from it.
            const auto* Monitor = Map->GetOpeningStation()->DeskMonitor.Get();
            const FVector Off(At.z - Desk::TerminalAt.z, At.x - Desk::TerminalAt.x, At.y - Desk::TerminalAt.y);
            return Map->GetActorTransform().TransformPosition(
                Map->GetActorTransform().InverseTransformPosition(Monitor->GetComponentLocation()) + Off * 100.);
        }

        /** How bright the lamp over a place burns, as a share of what it gives by itself. */
        float LampOver(FVector At) const
        {
            using namespace frontrooms::migration;
            const FVector Cell = Map->GetActorTransform().InverseTransformPosition(At) / (MapConstants::CellSizeMeters * 100.);
            const auto Lamp = Map->GetLampNow({FMath::FloorToInt32(Cell.Y), FMath::FloorToInt32(Cell.X)});
            const float Own = lamps::SteadyLevel(Lamp.kind);
            return Own > 0.f ? Lamp.level / Own : 1.f;
        }

        void Tick(float Seconds, float By = Step) const
        {
            for (float Left = Seconds; Left > .001f; Left -= By)
            {
                Map->TickActor(By, LEVELTICK_All, Map->PrimaryActorTick);
                Phone->TickPhone(TOptional<FVector>(), By, By, true);
                Map->GetExitInteraction()->TickPlayer(Controller, By);
                Map->GetReception()->TickPlayer(Controller, EyeAt(), FVector::ForwardVector, FHitResult(), By, By);
            }
        }

        /** Opens the plan on the wall, holds it open for a while and closes it, as the player's tick does. */
        bool ReadWallPlan(float Seconds) const
        {
            const auto* Station = Map->GetOpeningStation();
            auto* Gate = Map->GetReception();
            FHitResult Hit;
            Hit.Component = Station->PlacardTarget;
            Hit.bBlockingHit = true;
            Hit.ImpactPoint = Hit.Location = Station->PlacardTarget->Bounds.Origin;
            const FVector Front = Station->PlacardPose.GetRotation().GetForwardVector(), Eye = Hit.ImpactPoint + Front * 140.;
            if (!Gate->HandleUse(Controller, Eye, -Front, Hit) || !Gate->IsCloseUpOpen()) return false;
            Gate->SetHasPhone(Phone->IsActive());
            Gate->TickPlayer(Controller, Eye, -Front, Hit, 0.f, Seconds);
            return Gate->HandleEscape() && !Gate->IsCloseUpOpen();
        }

        /** Takes the phone from the desk and holds it up to the terminal, as a player does; the phone is down again after it. */
        bool SignIn(const UFrontRoomsOfficeTerminalComponent& Terminal) const
        {
            Stand({10.44f, 0.f, 9.02f}, Terminal.GetScreenPose().GetLocation());
            Map->TakeDeskPhone();
            Tick(1.f);
            if (Phone->IsRaised()) Phone->HandlePhoneInput(true, true);
            Tick(.5f);
            Phone->HandlePhoneInput(true, true);
            Tick(1.f);
            const bool bSignedIn = Map->GetDesk()->SignedIn();
            Phone->HandlePhoneInput(true, true);
            return bSignedIn;
        }

        bool TakeStairKey() const
        {
            const auto* Target = Map->GetExitEnvironment()->StairKeyTarget.Get();
            if (!Target) return false;
            const FVector At = Target->Bounds.Origin;
            FHitResult Hit;
            Hit.Component = const_cast<UPrimitiveComponent*>(static_cast<const UPrimitiveComponent*>(Target));
            Hit.bBlockingHit = true;
            Hit.ImpactPoint = Hit.Location = At;
            return Map->GetExitInteraction()->HandleUse(Controller, At + FVector(0., 0., 20.), Hit) && Map->GetExitInteraction()->IsStairKeyTaken();
        }
    };

    /** How near the drawn body comes to the glass it runs at, and to the wall round that: its skin itself, in centimetres. */
    struct FNearness
    {
        double Pane = TNumericLimits<double>::Max(), Wall = TNumericLimits<double>::Max();
        FString PaneBy = TEXT("nothing"), WallBy = TEXT("nothing");

        bool Read(const AFrontRoomsProceduralWorld& Map, const frontrooms::migration::hall_scene::Scene& Scene, AFrontRoomsRelayActor& Relay)
        {
            namespace Hall = frontrooms::migration::hall_scene;
            auto* Body = Relay.FindComponentByClass<UFrontRoomsRelayBodyComponent>();
            const auto* Data = Body ? Body->GetSkeletalMeshRenderData() : nullptr;
            if (!Data || Data->LODRenderData.IsEmpty()) return false;
            const auto& Lod = Data->LODRenderData[0];
            Body->CacheRefToLocalMatrices(Matrices);
            USkinnedMeshComponent::ComputeSkinnedPositions(Body, Points, Matrices, Lod, Lod.SkinWeightVertexBuffer);
            const FTransform Pose = Body->GetComponentTransform().GetRelativeTransform(Map.GetActorTransform());
            const auto& Places = Scene.Where();
            constexpr double WallHalf = 8.;
            for (const auto& Section : Lod.RenderSections)
                for (uint32 Index = Section.BaseVertexIndex; Index < Section.BaseVertexIndex + Section.NumVertices; ++Index)
                {
                    const FVector At = Pose.TransformPosition(FVector(Points[Index]));
                    const double Away = (At.Y - 100. * Places.glassX) * Places.side;
                    const bool bBeforePane = FMath::Abs(At.X - 100. * Places.rowZ) < 50. * Hall::GlassWidth && FMath::Abs(At.Z - 100. * Hall::GlassMiddle) < 50. * Hall::GlassHeight;
                    double& Least = bBeforePane ? Pane : Wall;
                    const double Left = bBeforePane ? Away : Away - WallHalf;
                    if (Left >= Least) continue;
                    Least = Left;
                    (bBeforePane ? PaneBy : WallBy) = FString::Printf(TEXT("%s in stage %d"),
                        *Body->GetBoneName(Section.BoneMap[Lod.SkinWeightVertexBuffer.GetBoneIndex(Index, 0)]).ToString(), int32(Scene.Now()));
                }
            return Points.Num() > 1000;
        }

    private:
        TArray<FVector3f> Points;
        TArray<FMatrix44f> Matrices;
    };

    /** In front of the terminal on the guard's side, where its reader stands. */
    constexpr Desk::Place Reader{10.44f, 0.f, 9.02f};
    /** Before the counter, on the visitor's side. */
    constexpr Desk::Place Visitor{9.6f, 0.f, 6.2f};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomDeskTest, "FrontRooms.FirstRoom.Desk",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The room as the original has it: one door, the phone on the desk, the terminal that signs in and opens the door. No scene here.
bool FFrontRoomsFirstRoomDeskTest::RunTest(const FString&)
{
    for (const bool bRaise : {false, true})
    {
        auto Rules = FFrontRoomsGameRules::Current();
        Rules.bHallScene = false;
        Rules.bRaiseSignsIn = bRaise;
        FFirstRoom Room;
        if (!Room.Open(*this, Rules)) return false;
        const auto* Station = Room.Map->GetOpeningStation();
        auto* Gate = Room.Map->GetReception();
        auto* Terminal = Room.Map->GetDeskTerminal();
        const auto E1 = Room.Map->GetReceptionEdge(0);
        auto* Door = Room.Map->FindLoadedDoor(E1);
        if (!TestTrue(TEXT("The room stands with its terminal, its phone and its one door"), Station && Gate && Terminal && Door &&
            Station->DeskMonitor.IsValid() && Station->DeskPhone.IsValid())) return false;
        TestTrue(TEXT("Nothing of the older room is left: 18 props, no door key, no second door"),
            Station->AuthoredPropsBuilt == 18 && Station->PropsMissing == 0 && Station->PropsOmitted == 0 && !Station->KeyTarget.IsValid() &&
            Room.Map->GetReceptionEdge(1) == FFrontRoomsDoorEdgeKey{});
        TestTrue(TEXT("The door is locked"), Door->IsOpeningLocked() && Gate->IsDoorLocked(E1));
        TestTrue(TEXT("The player has no phone yet"), !Room.Phone->IsActive() && Room.Phone->IsLying() && Room.Map->GetDesk()->PhoneOnDesk());
        TestFalse(TEXT("So it cannot be raised"), Room.Phone->HandlePhoneInput(true, true));
        TestEqual(TEXT("The pages say to take it"), Terminal->GetProgram()->GetSource(), FString(TEXT("terminal_20")));
        TestTrue(TEXT("The plan on the wall can be read before"), Room.ReadWallPlan(6.f));
        TestTrue(TEXT("It draws no line under the words of a key that is no longer there"), Gate->GetReadCueDrawn() <= 0.f && !Gate->HasRead());

        // The phone is aimed at from the reader's place, and not through the counter from the visitor's.
        const FVector Handset = Station->DeskPhone->Bounds.Origin;
        const auto Skin = [&Station](const TCHAR* Slot) { return Station->DeskPhone->GetMaterial(Station->DeskPhone->GetMaterialIndex(Slot)); };
        TestTrue(TEXT("Its glass is as dark as the case until somebody takes it"),
            Skin(TEXT("Prop_PhoneLCD")) && Skin(TEXT("Prop_PhoneLCD")) == Skin(TEXT("Prop_PhonePlastic")));
        Room.Stand(Visitor, Handset);
        TestFalse(TEXT("The terminal and the counter hide the phone from the visitor's side"),
            Room.Map->AimDeskPhone(Room.EyeAt(), (Handset - Room.EyeAt()).GetSafeNormal(), Room.Player));
        Room.Stand(Reader, Handset);
        const FVector Eye = Room.EyeAt(), Down = (Handset - Eye).GetSafeNormal();
        TestTrue(TEXT("It is aimed at from the guard's side"), Room.Map->AimDeskPhone(Eye, Down, Room.Player));
        TestFalse(TEXT("And not when the look is beside it"),
            Room.Map->AimDeskPhone(Eye, (Handset + FVector(0., 30., 0.) - Eye).GetSafeNormal(), Room.Player));
        // Whoever comes running still holds the key that puts a raised phone away.
        Room.Phone->UpdateSprintInput(true, false, true);
        if (!TestTrue(TEXT("Use takes it"), Room.Map->TakeDeskPhone())) return false;
        TestFalse(TEXT("What was read without a phone is not filed on it"), Room.Phone->GetRecords().FindDocument(TEXT("plan:1:station")) != nullptr);
        TestTrue(TEXT("Once, and it is gone from the desk"), !Room.Map->TakeDeskPhone() && Room.Phone->IsActive() && !Room.Phone->IsLying() &&
            !Station->DeskPhone->IsVisible());
        Room.Tick(.3f);
        TestEqual(TEXT("Its pages follow when nothing else is asked first"), Terminal->GetProgram()->GetSource(),
            FString(bRaise ? TEXT("terminal_20") : TEXT("terminal_21")));

        // The take raises the phone by itself, here at the terminal: that is no sign-in.
        Room.Phone->UpdateSprintInput(true, false, true);
        TestTrue(TEXT("The phone comes up, whatever key was held before the take"), Room.Phone->IsRaised());
        Room.Phone->UpdateSprintInput(false, false, true);
        Room.Tick(1.5f);
        TestFalse(TEXT("The take's own raise signs nobody in"), Room.Map->GetDesk()->SignedIn());
        if (Room.Phone->IsRaised()) Room.Phone->HandlePhoneInput(true, true);
        Room.Tick(1.f);
        if (bRaise)
        {
            TestEqual(TEXT("The terminal asks for a sign-in"), FString(Room.Map->DescribeTerminalUse(*Terminal)), FString(TEXT("SIGN IN")));
            Room.Stand(Visitor, Station->DeskMonitor->Bounds.Origin);
            Room.Phone->HandlePhoneInput(true, true);
            Room.Tick(1.5f);
            TestTrue(TEXT("Held up on the visitor's side it signs nobody in"), Room.Phone->IsRaised() && !Room.Map->GetDesk()->SignedIn());
            Room.Phone->HandlePhoneInput(true, true);
            Room.Tick(1.f);
            Room.Stand(Reader, Terminal->GetScreenPose().GetLocation());
            Room.Phone->HandlePhoneInput(true, true);
            Room.Tick(.3f);
            TestFalse(TEXT("It takes half a second"), Room.Map->GetDesk()->SignedIn());
            Room.Tick(.5f);
            TestTrue(TEXT("Held up to the terminal it signs in"), Room.Map->GetDesk()->SignedIn() && Room.Map->GetDesk()->SignedInByRaise());
            Room.Phone->HandlePhoneInput(true, true);
            Room.Tick(.3f);
            TestEqual(TEXT("And the pages follow"), Terminal->GetProgram()->GetSource(), FString(TEXT("terminal_21")));
        }

        // Opening the second page asks for the door.
        Terminal->OnMemoOpened.Broadcast(Desk::UnlockMemo);
        TestTrue(TEXT("Without the stair key the door stays shut, and the visitor is signed in"),
            Room.Map->GetDesk()->SignedIn() && !Room.Map->GetDesk()->Open() && Door->IsOpeningLocked());
        TestTrue(TEXT("The way out of the lobby is on the phone"), Room.Phone->GetRecords().Floor(1) && Room.Phone->GetRecords().FindDocument(TEXT("plan:1:station")));
        if (!TestTrue(TEXT("The stair key is taken"), Room.TakeStairKey())) return false;
        Room.Tick(1.2f);
        Terminal->OnMemoOpened.Broadcast(Desk::UnlockMemo);
        TestTrue(TEXT("With the stair key the door opens"), Room.Map->GetDesk()->Open() && Gate->IsUnlocked() && !Door->IsOpeningLocked());
        Room.Tick(1.f);
        TestTrue(TEXT("The first visit is counted from there"), Gate->GetOnboardingSeconds() > .9f);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomSceneTest, "FrontRooms.FirstRoom.Scene",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The scene behind the glass from the key to its end: the body walks the hall, the door waits for it, the Relay itself stays away.
// Seen through the pane it runs at the player, once; out of its sight it only stands there.
bool FFrontRoomsFirstRoomSceneTest::RunTest(const FString&)
{
    for (const bool bInSight : {false, true})
    {
        FFirstRoom Room;
        if (!Room.Open(*this, FFrontRoomsGameRules::Current())) return false;
        auto* Terminal = Room.Map->GetDeskTerminal();
        if (!TestNotNull(TEXT("The terminal"), Terminal)) return false;
        TActorIterator<AFrontRoomsRelayActor> Body(Room.World);
        if (!TestTrue(TEXT("Its body waits out of sight"), Body && Body->IsHidden() && !Room.Map->GetStagedRelay())) return false;
        const TWeakObjectPtr<AFrontRoomsRelayActor> Relay = *Body;
        const auto* Hall = Room.Map->GetHall();
        if (!TestTrue(TEXT("The far desk stands with its chair, its phone and the phone's red light"), Hall && Hall->Furniture.Num() == 3 &&
            Hall->Phone.IsValid() && Hall->RingLight.IsValid() && Hall->Glow.IsValid())) return false;

        TestTrue(TEXT("Signed in"), Room.SignIn(*Terminal));
        Room.Tick(20.f);
        TestNull(TEXT("Nothing comes before the stair key is taken"), Room.Map->GetStagedRelay());
        if (!TestTrue(TEXT("The stair key is taken"), Room.TakeStairKey())) return false;
        Room.Tick(1.2f);
        if (!TestTrue(TEXT("It has come in"), Room.Map->GetStagedRelay() == Relay.Get() && Relay.IsValid() && !Relay->IsHidden())) return false;
        Terminal->OnMemoOpened.Broadcast(Desk::UnlockMemo);
        TestTrue(TEXT("The door waits for the floor check"), Room.Map->GetDesk()->Waiting() && !Room.Map->GetDesk()->Open());
        // This seed's pane is in the west wall, in the room's third row.
        if (bInSight) Room.Stand({5.f, 0.f, 7.5f}, Room.PlaceInWorld({0.f, 1.2f, 7.5f}));

        FVector Last = Relay->GetActorLocation();
        double Walked = 0., Nearest = TNumericLimits<double>::Max(), Fastest = 0.;
        float Played = 0.f;
        bool bOpenEarly = false;
        int32 Lit = 0, Dark = 0, Stray = 0;
        float OverIt = 1.f, OverPlayer = 1.f;
        FNearness Near;
        bool bMeasured = true;
        while (Room.Map->GetStagedRelay() && Played < 70.f)
        {
            // From the charge until it walks away again in frames as a game has them.
            using EStage = frontrooms::migration::hall_scene::Stage;
            const bool bAtGlass = Hall->Scene.Now() >= EStage::Charge && Hall->Scene.Now() <= EStage::ToPhone;
            const float By = bAtGlass ? 1.f / 30.f : FFirstRoom::Step;
            Played += By;
            Room.Tick(By, By);
            if (!Relay.IsValid()) break;
            const double Gone = FVector::Dist2D(Last, Relay->GetActorLocation());
            Walked += Gone;
            Fastest = FMath::Max(Fastest, Gone / By);
            Nearest = FMath::Min(Nearest, FVector::Dist2D(Relay->GetActorLocation(), Room.EyeAt()));
            Last = Relay->GetActorLocation();
            const bool bLit = Hall->RingLight->IsVisible() && Hall->Glow->IsVisible();
            if (Hall->Scene.Ringing()) ++(bLit ? Lit : Dark);
            else if (bLit) ++Stray;
            if (bAtGlass) bMeasured &= Near.Read(*Room.Map, Hall->Scene, *Relay);
            OverIt = FMath::Min(OverIt, Room.LampOver(Relay->GetActorLocation()));
            OverPlayer = FMath::Min(OverPlayer, Room.LampOver(Room.EyeAt()));
            bOpenEarly |= Room.Map->GetStagedRelay() && Played < Desk::HoldSeconds - 5.f && Room.Map->GetDesk()->Open();
        }
        AddInfo(FString::Printf(TEXT("%s: %.1f s, %.1f m walked, %.2f m/s at its fastest, %.1f m from the player at its nearest, lamps down to %.2f over it and %.2f over the player"),
            bInSight ? TEXT("Seen") : TEXT("Not seen"), Played, Walked / 100., Fastest / 100., Nearest / 100., OverIt, OverPlayer));
        if (bInSight)
        {
            AddInfo(FString::Printf(TEXT("At the glass: %.1f cm before the pane (%s), %.1f cm before the wall (%s)"), Near.Pane, *Near.PaneBy, Near.Wall, *Near.WallBy));
            TestTrue(TEXT("No part of it comes through the pane or the wall round it"), bMeasured && Near.Pane > 2. && Near.Wall > 0.);
        }
        TestTrue(TEXT("It runs at the glass only for a player it can see"), bInSight ? Fastest > 400. && Nearest < 620. : Fastest < 200. && Nearest > 1350.);
        TestTrue(TEXT("It walks the hall and back in less than a minute"), Played > 15.f && Played < 60.f && Walked > 2000.);
        TestFalse(TEXT("The door does not open while it is there"), bOpenEarly);
        TestTrue(TEXT("The far phone flashes red while it rings, and only then"), Lit > 5 && Dark > 5 && Stray == 0);
        TestEqual(TEXT("Only who stands at the glass watches it go there"), Hall->Scene.WasSeenToPhone(), bInSight);
        TestTrue(TEXT("The lamps go out over it, and at the glass the reception's own sink with it"), OverIt < .15f && (!bInSight || OverPlayer < .7f));
        if (const auto* Records = Room.Map->GetRunRecords(); Records && bInSight)
        {
            using ERule = frontrooms::migration::run_records::Rule;
            TestTrue(TEXT("And has learned that it goes to a phone that rings"), Records->Knows(ERule::GoesToRingingPhone));
            TestTrue(TEXT("And that lamps which flicker mean it is near"), Records->Knows(ERule::FlickerMeansNear));
        }
        Room.Tick(.3f);
        TestTrue(TEXT("Then it opens"), Room.Map->GetDesk()->Open() && Room.Map->GetReception()->IsUnlocked());
        TestFalse(TEXT("The body is gone"), Relay.IsValid() && !Relay->IsActorBeingDestroyed());
        Room.Tick(14.f);
        TestTrue(TEXT("The lamps come back after it"), Room.LampOver(Room.EyeAt()) > .95f);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomCallTest, "FrontRooms.FirstRoom.Call",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The desk down the hall is called from the terminal while the body stands there. The eye that reads the screen is close to it, in the
// line of the glass, and is seen; the eye of a player who stands at the desk is behind the wall.
bool FFrontRoomsFirstRoomCallTest::RunTest(const FString&)
{
    using EStage = frontrooms::migration::hall_scene::Stage;
    for (const bool bReads : {false, true})
    {
        FFirstRoom Room;
        if (!Room.Open(*this, FFrontRoomsGameRules::Current())) return false;
        auto* Terminal = Room.Map->GetDeskTerminal();
        const auto* Scene = Room.Map->GetHallScene();
        if (!TestTrue(TEXT("The terminal and the hall"), Terminal && Scene) ||
            !TestTrue(TEXT("The phone is held up to the terminal"), Room.SignIn(*Terminal)) ||
            !TestTrue(TEXT("The stair key is taken"), Room.TakeStairKey())) return false;
        for (int32 Count = 0; Count < 400 && Scene->Now() != EStage::Stand; ++Count) Room.Tick(FFirstRoom::Step);
        if (!TestTrue(TEXT("It stands in the hall"), Scene->Now() == EStage::Stand)) return false;
        if (bReads)
        {
            // The reader's camera, 25 cm before the glass of the screen. Without a local player the manager has to be told to follow it.
            const FTransform Glass = Terminal->GetScreenPose();
            const FVector Front = Glass.GetUnitAxis(EAxis::X);
            auto* View = Room.World->SpawnActor<ACameraActor>(Glass.GetLocation() + Front * 25.1, (-Front).Rotation());
            auto* Manager = Room.Controller->PlayerCameraManager.Get();
            if (!TestTrue(TEXT("A camera before the screen"), View && Manager)) return false;
            Room.Controller->SetViewTarget(View);
            Room.World->TimeSeconds = 1.;
            Manager->bUseClientSideCameraUpdates = false;
            Manager->UpdateCamera(FFirstRoom::Step);
            TestTrue(TEXT("The game is seen from there"), Manager->GetCameraLocation().Equals(View->GetActorLocation(), .1));
        }
        Terminal->OnMemoOpened.Broadcast(Desk::CallMemo);
        TestTrue(TEXT("The phone down the hall rings"), Scene->Ringing() && Scene->LineRings());
        TestTrue(bReads ? TEXT("It sees who reads and runs at the glass") : TEXT("It sees nobody and turns to the phone"),
            Scene->Now() == (bReads ? EStage::Charge : EStage::Ring));
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomVisitTest, "FrontRooms.FirstRoom.FirstVisit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The run's first visit: never while the scene plays, nor while the player stays in the room with its one door; soon after they leave it.
bool FFrontRoomsFirstRoomVisitTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    const auto Rules = FFrontRoomsGameRules::Current();
    FFirstRoom Room;
    if (!Room.Open(*this, Rules)) return false;
    auto* Terminal = Room.Map->GetDeskTerminal();
    auto* Relay = Room.Map->GetRelay();
    if (!TestTrue(TEXT("The terminal and the Relay"), Terminal && Relay && !Relay->IsReleased())) return false;
    if (!TestTrue(TEXT("The phone is taken and held up to the terminal"), Room.SignIn(*Terminal))) return false;
    if (!TestTrue(TEXT("The stair key is taken"), Room.TakeStairKey())) return false;
    // One frame later, the key still shown in the hand, the terminal already answers that the floor is being checked.
    Room.Tick(FFirstRoom::Step);
    TestFalse(TEXT("The key is still shown in the hand"), Room.Map->GetExitInteraction()->IsStairKeyReadyForHud());
    Terminal->OnMemoOpened.Broadcast(Desk::UnlockMemo);
    TestTrue(TEXT("The door waits from the moment of the take"), Room.Map->GetDesk()->Waiting() && !Room.Map->GetDesk()->Open());
    bool bCameEarly = false;
    float Waited = 0.f;
    for (; Waited < 70.f && !Room.Map->GetDesk()->Open(); Waited += FFirstRoom::Step)
    {
        Room.Tick(FFirstRoom::Step);
        bCameEarly |= Relay->IsReleased();
    }
    if (!TestTrue(TEXT("The door opens in the end"), Room.Map->GetDesk()->Open())) return false;
    const relay::PaceRules Pace{Rules.bEncounterPace, Rules.bGuaranteedEncounter, Rules.bGentleFirstMeeting};
    for (float Stayed = 0.f; Stayed < Pace.FirstSendSeconds() + 20.f; Stayed += FFirstRoom::Step)
    {
        Room.Tick(FFirstRoom::Step);
        bCameEarly |= Relay->IsReleased();
    }
    TestFalse(TEXT("It comes neither during the scene nor while the player stays in the room"), bCameEarly);

    // Four squares on, beyond the one door.
    const auto E1 = Room.Map->GetReceptionEdge(0);
    const auto* Door = Room.Map->FindLoadedDoor(E1);
    if (!TestNotNull(TEXT("The one door"), Door)) return false;
    const FVector Out = Door->GetActorLocation() + Room.Map->GetActorForwardVector() * (3.5 * MapConstants::CellSizeMeters * 100.);
    Room.Player->SetActorLocation(FVector(Out.X, Out.Y, Room.Player->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
    float Outside = 0.f;
    for (; Outside < 30.f && !Relay->IsReleased(); Outside += FFirstRoom::Step) Room.Tick(FFirstRoom::Step);
    AddInfo(FString::Printf(TEXT("The door was let go after %.1f s; the first visit came %.1f s after the player had left the room"), Waited, Outside));
    TestTrue(TEXT("Then it comes"), Relay->IsReleased());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomPagesTest, "FrontRooms.FirstRoom.Pages",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// Both sets of the reception's pages, in every language, against Unity's own pictures of them: the menu, and what stands on the screen after
// each step of a round through the machine, with the keys of every device and by touch (ExportPages in FrontRoomsUnrealRuleGoldens.FirstRoom.cs).
bool FFrontRoomsFirstRoomPagesTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::terminal;
    static constexpr Verb Keys[] = {
        Verb::Down, Verb::Down, Verb::Down, Verb::Down, Verb::Down, Verb::Down, Verb::Down, Verb::Down,
        Verb::First, Verb::Select, Verb::Next, Verb::Next, Verb::Next, Verb::Next, Verb::Next, Verb::Next,
        Verb::Next, Verb::Next, Verb::Cancel, Verb::Last, Verb::Up, Verb::Select, Verb::Down, Verb::Down,
        Verb::Select, Verb::Cancel, Verb::Help, Verb::Next, Verb::Cancel
    };
    // Every row twice, so that it is lit and then opened, and the bottom row's first key after it; then all along the two rows of keys.
    TArray<FIntPoint> Taps;
    for (int32 Row = 3; Row <= 22; ++Row) Taps.Append({{20, Row}, {20, Row}, {2, 24}});
    for (int32 Col = 0; Col <= 36; Col += 3) Taps.Add({Col, 23 + Col % 2});

    TMap<FString, TArray<FString>> Unity;
    TArray<FString> Lines;
    FFileHelper::LoadFileToStringArray(Lines, *(FrontRoomsRuleGoldens::DefaultFolder() / TEXT("first-room-pages.txt")));
    for (const FString& Line : Lines)
    {
        TArray<FString> Parts;
        if (!Line.StartsWith(TEXT("#")) && Line.ParseIntoArray(Parts, TEXT(" ")) > 3)
            Unity.Add(FString::Printf(TEXT("%s %s %s"), *Parts[0], *Parts[1], *Parts[2]), Parts);
    }
    // -FirstRoomPages=<folder> keeps every page as it is drawn, 720 x 400 pixels of blue, green, red and a spare byte each.
    FString Folder;
    FParse::Value(FCommandLine::Get(), TEXT("FirstRoomPages="), Folder);

    struct FRound { const TCHAR* Name; EFrontRoomsTerminalKeys Keys; };
    using enum EFrontRoomsTerminalKeys;
    static constexpr FRound Rounds[] = {{TEXT("pc"), Pc}, {TEXT("mac"), Mac}, {TEXT("pad"), Pad}, {TEXT("padplaystation"), PlayStation}, {TEXT("web"), Handheld}, {TEXT("touch"), Touch}};
    const FDateTime Now(2026, 12, 24, 23, 10);
    for (const TCHAR* Language : {TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"), TEXT("ko"), TEXT("pt-BR"), TEXT("ru"),
        TEXT("zh-Hans"), TEXT("zh-Hant")})
    for (const int32 Key : {Desk::PagesBefore, Desk::PagesAfter})
    for (const FRound& Round : Rounds)
    {
        const bool bTouch = Round.Keys == Touch;
        FString Error;
        auto Program = FFrontRoomsOfficeTerminalProgram::Load(Key, Error);
        if (!TestTrue(FString::Printf(TEXT("Pages %d: %s"), Key, *Error), Program.IsValid())) return false;
        const bool bEnglish = FStringView(Language) == TEXTVIEW("en");
        TestEqual(FString::Printf(TEXT("Pages %d have words and a face in %s"), Key, Language), Program->SetDisplayLanguage(Language), !bEnglish);
        Program->SetWord(TEXT("LOBBY_DOOR"), UTF8_TO_TCHAR(Desk::Words(Desk::LobbyDoor::Locked)));
        Program->SetWord(TEXT("LINE_214"), TEXT("No answer."));
        Program->SetKeys(Round.Keys);
        State Machine(Program->GetShape(Now));
        TestEqual(TEXT("Pages on the menu"), Machine.MemoCount(), Key == Desk::PagesBefore ? 4 : 6);
        Machine.Open();

        const int32 Steps = bTouch ? Taps.Num() : int32(UE_ARRAY_COUNT(Keys));
        const FString Name = FString::Printf(TEXT("%s %s %d"), Round.Name, Language, Key);
        const auto* Expected = Unity.Find(Name);
        if (!TestTrue(FString::Printf(TEXT("Unity drew the round %s"), *Name), Expected && Expected->Num() == Steps + 4)) continue;
        FString Different;
        for (int32 Step = 0; Step <= Steps; ++Step)
        {
            if (Step > 0)
            {
                Machine.Tick(1.f);
                if (bTouch) Machine.Tap(Program->At(Machine, Taps[Step - 1].X, Taps[Step - 1].Y));
                else Machine.Press(Keys[Step - 1]);
                Machine.Tick(1.f);
            }
            TArray<FColor> Pixels;
            Program->Raster(Machine, Now, Pixels);
            uint64 Digest = 14695981039346656037ull;
            for (const FColor Pixel : Pixels) Digest = (Digest ^ uint32(Pixel.R << 16 | Pixel.G << 8 | Pixel.B)) * 1099511628211ull;
            if (FString::Printf(TEXT("%016llx"), Digest) != (*Expected)[Step + 3]) Different += FString::Printf(TEXT(" %d"), Step);
            if (Folder.IsEmpty()) continue;
            const TConstArrayView<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor));
            FFileHelper::SaveArrayToFile(Bytes, *(Folder / FString::Printf(TEXT("%s-%d-%s-%02d.bgra"), Round.Name, Key, Language, Step)));
        }
        TestEqual(FString::Printf(TEXT("Pictures of the round %s that are not Unity's, by the number of steps before them"), *Name), Different, FString());
    }
    return !HasAnyErrors();
}
#endif
