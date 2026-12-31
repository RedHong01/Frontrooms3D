#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsAlarmZoneCardArt.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsProceduralRun.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRuntime.h"
#include "../../../UnrealCore/FrontRoomsMapCarve.hpp"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunRoomsGenerationTest, "FrontRooms.RunRooms.Generation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunRoomsGenerationTest::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    using frontrooms::migration::run_rooms::VisitResult;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Run! world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Production streamed world"), Runtime)) return false;
    Runtime->PrepareRunRooms(true);
    TestTrue(TEXT("A plain world has no Run! rooms; the campaign's rules deal them by floor"), !Runtime->RuntimeRunRooms &&
        !Runtime->Rules.bRunRooms && FFrontRoomsGameRules::Current().bRunRooms);
    // The rest of this test follows the older deal by tier, whose source rooms it pins.
    Runtime->bUseRunRooms = true;
    Runtime->bUseFoiledWindows = true;
    Runtime->bFollowPlayer = false;
    Runtime->Seed = 20656951;
    Runtime->Tier = 3;
    Runtime->ChunkRadius = 0;
    Runtime->PrepareRunRooms(false);
    const GridCoord Prior{9, 9};
    Runtime->MeetRunZone(Prior, 1);
    Runtime->LatchRunRoomFirstSend(true);

    // Unity's actual source oracle selects this seven-cell first card from the host at tier 3.
    constexpr GridCoord Host{-5, 2};
    constexpr double ChunkCm = MapConstants::ChunkSizeMeters * 100.;
    const FVector Focus((Host.y + .5) * ChunkCm, (Host.x + .5) * ChunkCm, 88.);
    if (!TestTrue(TEXT("Normal native streaming entry builds the opted-in host chunk"), Runtime->RefreshAtWorldLocation(Focus)))
        return false;
    const auto& Run = *Runtime->RuntimeRunRooms;
    const auto& Plan = Run.Floor->Planner;
    const auto* Room = Plan.Room();
    if (!TestNotNull(TEXT("The host's first visit dealt the source Run! corridor"), Room))
        return false;
    TestTrue(TEXT("The teaching room keeps the Unity source cells and one real crossing"),
        Room->zone == Host && Room->cells.size() == 7 && Room->cells.front() == GridCoord{-31, 19} &&
        Room->Goal() == GridCoord{-31, 25} && Run.Floor->Borders.size() == 1);
    TestTrue(TEXT("The native foil allocator shares a budget already held by the run room"),
        Runtime->RunRoomBudget() == Run.Floor->Budget && Run.Floor->Budget->HolderOf(Host) == TriggerDeviceKind::Run);
    const auto* Visited = Plan.Visit(Prior);
    TestTrue(TEXT("The earlier zone keeps tier and readiness even after first send"),
        Visited && Visited->tier == 1 && !Visited->afterFirstSend && Visited->result == VisitResult::NotReady);

    Runtime->MarkRunRoomMet(Room->outside);
    TestFalse(TEXT("A planned corridor does not count as met before both chunks exist"), Run.Deck.HasMet());
    Runtime->ChunkRadius = 1;
    if (!TestTrue(TEXT("Real streaming builds both corridor chunks"), Runtime->RefreshAtWorldLocation(Focus)))
        return false;

    const auto Kind = [&](GridCoord A, GridCoord B)
    {
        return Runtime->TryRuntimeEdge(FIntPoint(A.x, A.y), FIntPoint(B.x, B.y)).Get(EdgeKind::Wall);
    };
    MapCarveArch Arch;
    TestTrue(TEXT("The loaded entrance uses the real centred 1.4 m arch"),
        Kind(Room->outside, Room->cells.front()) == EdgeKind::Arch &&
        Runtime->RunRoomArch(Room->outside, Room->cells.front(), Arch) &&
        FMath::IsNearlyEqual(Arch.width, 1.4f) && FMath::IsNearlyEqual(Arch.center, 1.5f));

    for (std::size_t I = 0; I < Room->cells.size(); ++I)
    {
        const auto C = Room->cells[I];
        if (I + 1 < Room->cells.size())
            TestEqual(TEXT("The native corridor interior stays open, including its chunk crossing"),
                Kind(C, Room->cells[I + 1]), EdgeKind::Open);
        TestTrue(TEXT("Both corridor sides are real walls in the streamed graph"),
            Kind(C, {C.x - 1, C.y}) == EdgeKind::Wall && Kind(C, {C.x + 1, C.y}) == EdgeKind::Wall);
    }
    const auto Beyond = Room->beyond;
    const auto Goal = Room->Goal();
    const FFrontRoomsDoorEdgeKey DoorKey{{FMath::Min(Goal.x, Beyond.x), FMath::Min(Goal.y, Beyond.y)}, Goal.x == Beyond.x};
    auto* Door = Runtime->FindLoadedDoor(DoorKey);
    TestTrue(TEXT("The exit of the corridor is the real streamed, free RN-F door"),
        Kind(Goal, Beyond) == EdgeKind::Door && Door && Door->IsRunGoal() &&
        Door->HasAuthoredAppearance() && !Door->IsOpeningLocked() && !Door->UsesSteelBreakFamily());

    const auto FindDoorPart = [](AFrontRoomsStreamedDoor& Actor, FName Tag, FName MeshName) -> UStaticMeshComponent*
    {
        TInlineComponentArray<UStaticMeshComponent*> Props(&Actor);
        for (auto* Part : Props)
            if ((Tag.IsNone() || Part->ComponentHasTag(Tag)) && Part->GetStaticMesh() &&
                Part->GetStaticMesh()->GetFName() == MeshName) return Part;
        return nullptr;
    };
    if (Door)
    {
        auto* Ward = FindDoorPart(*Door,TEXT("FrontRooms.RunGoal.Leaf"),TEXT("Kit_DoorLeaf_Ward_DA_Kit_DoorLeaf_Ward_DA_LOD0"));
        auto* Frame = FindDoorPart(*Door,NAME_None,TEXT("Kit_DoorFrame_Steel_DA_Kit_DoorFrame_Steel_DA_LOD0"));
        auto* Latch = FindDoorPart(*Door,NAME_None,TEXT("Kit_Lock_Latchbolt_Bored_DA_Kit_Lock_Latchbolt_Bored_DA_LOD0"));
        auto* Strike = FindDoorPart(*Door,NAME_None,TEXT("Kit_Lock_StrikeBored_DA_Kit_Lock_StrikeBored_DA_LOD0"));
        TestTrue(TEXT("RN-F binds the source Ward F5 leaf, steel frame and bored latch and strike"),
            Ward && Frame && Latch && Strike && FMath::IsNearlyEqual(Strike->GetRelativeLocation().Z,100.));
        if (Ward)
        {
            const auto* Collision = Door->FindComponentByClass<UBoxComponent>();
            const FVector Centre = Ward->GetComponentTransform().TransformPosition(FVector(34.,0.,138.43));
            const FVector Out = Ward->GetComponentTransform().TransformPosition(FVector(14.95,0.,138.43));
            TestTrue(TEXT("The built goal has a solid leaf and only the ready inset F5 aperture passes the player's sight"),
                Collision && Collision->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics &&
                Door->IsVisionLiteLeaf(Collision) && Door->PassesPlayerVisionLite(Collision,Centre) &&
                !Door->PassesPlayerVisionLite(Collision,Out));
            Door->SetRunGoalLiteReady(false);
            TestFalse(TEXT("A far chunk that is unready immediately stops player-side sight"),Door->PassesPlayerVisionLite(Collision,Centre));
            Door->SetRunGoalLiteReady(true);
        }
    }
    TestTrue(TEXT("Actual placement masks its own module Relay entries"), Runtime->RunRoomExcludesRelayEntry(Goal));

    Runtime->BindRelay();
    auto& Relay = *Runtime->RelayLayer;
    Relay.ArmFloor(3, false);
    const run_rooms::PlainRoomFrame RoomFrame(*Room);
    const auto At = [&](float Lateral, float Depth)
    {
        const auto Position = RoomFrame.ToMap({Lateral, 0.f, Depth});
        return Runtime->GetActorTransform().TransformPosition(FVector(Position.z, Position.x, Position.y) * 100.);
    };
    int32 DeviceEvents = 0;
    TOptional<FVector> DevicePoint;
    Relay.OnPolicyEvent.AddLambda([&](const relay::Event& Event)
    {
        if (Event.kind != relay::EventKind::DeviceTriggered || !Event.call) return;
        ++DeviceEvents;
        DevicePoint = Relay.WorldPoint(Event.call->estimate);
        TestEqual(TEXT("Original device reports with zero error"), Event.call->errorCells, 0);
    });
    auto& Alarm = Run.Floor->Alarm;
    auto& AlarmRig = Run.Floor->AlarmRig;
    TestTrue(TEXT("Streaming both chunks loads one authored strip per cell and an alarm tell per opening"),
        AlarmRig.IsBuilt() && Run.Floor->Art.StripCount() == int32(Room->cells.size()) && Run.Floor->Art.TellCount() == 4);
    const auto SpotAt = [&](float Depth) -> USpotLightComponent*
    {
        const FVector Expected = At(0.f, Depth) + FVector::UpVector * 280.8;
        TInlineComponentArray<USpotLightComponent*> Spots(Runtime);
        for (auto* Spot : Spots)
            if (Spot->GetComponentLocation().Equals(Expected, .02f)) return Spot;
        return nullptr;
    };
    auto* FirstStrip = SpotAt(1.8f);
    auto* SecondStrip = SpotAt(4.8f);
    TestTrue(TEXT("The first two authored strips have actual downward spots while armed"),
        FirstStrip && SecondStrip && FirstStrip->IsVisible() && SecondStrip->IsVisible() &&
        FirstStrip->GetForwardVector().Z < -.999f && FirstStrip->CastShadows);
    const bool bAuditAlarmCards = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestRunAlarmZoneCardPrint"));
    const FString CardLanguage = bAuditAlarmCards ? FrontRoomsPhoneText::Language() : FString{};
    int32 Cards = 0, Detectors = 0, WhiteTubes = 0, BatteryTubes = 0, AnimatedDetectors = 0;
    const FHashedMaterialParameterInfo EmissionParameter{FName(FrontRoomsRunArt::EmissionParameter)};
    TInlineComponentArray<UStaticMeshComponent*> Models(Runtime);
    for (const auto* Model : Models)
    {
        if (!Model->GetStaticMesh()) continue;
        const FString Name = Model->GetStaticMesh()->GetName();
        if (Name.StartsWith(TEXT("Kit_AlarmZoneCard")))
        {
            ++Cards;
            if (bAuditAlarmCards)
            {
                using namespace FrontRoomsAlarmZoneCardArt;
                const int32 Slot = Model->GetMaterialIndex(SlotName);
                const auto* Material = Model->GetMaterial(Slot);
                const auto& Stock = Model->GetStaticMesh()->GetStaticMaterials();
                TestTrue(TEXT("The real Run card shows the selected native material in authored slot 1"),
                    Model->IsRegistered() && Model->ShouldRender() && Slot == 1 && Stock.IsValidIndex(Slot) &&
                    GetPathNameSafe(Stock[Slot].MaterialInterface.Get()) == EnglishMaterialPath &&
                    GetPathNameSafe(Material) == MaterialPath(CardLanguage).ToString());
                TArray<UTexture*> Textures;
                if (Material) Material->GetUsedTextures(Textures);
                for (int32 Channel = 0; Channel < 2; ++Channel)
                {
                    const FSoftObjectPath Source = TexturePath(CardLanguage, Channel);
                    TestTrue(FString::Printf(TEXT("The real Run card samples original non-streamed %s"), *Source.ToString()),
                        Textures.ContainsByPredicate([&](const UTexture* Texture) {
                            return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == Source;
                        }));
                }
                AddInfo(FString::Printf(TEXT("Run card %d, locale %s, mesh %s, position %s, material %s."),
                    Cards, *CardLanguage, *Name, *Model->GetComponentLocation().ToCompactString(), *GetPathNameSafe(Material)));
            }
        }
        else if (Name.StartsWith(TEXT("Kit_AlarmDetector")))
        {
            ++Detectors;
            for (const auto* Material : Model->GetMaterials())
            {
                FLinearColor Value;
                if (Cast<UMaterialInstanceDynamic>(Material) && Material->GetVectorParameterValue(EmissionParameter, Value))
                    ++AnimatedDetectors;
            }
        }
        else if (Name == TEXT("ZL_STRIP_Lens") || Name == TEXT("ZL_STRIP_LensRed"))
        {
            FLinearColor Value;
            const auto* Material = Cast<UMaterialInstanceDynamic>(Model->GetMaterial(0));
            const bool bHasDrive = Material && Material->GetVectorParameterValue(EmissionParameter, Value);
            if (Name == TEXT("ZL_STRIP_Lens")) WhiteTubes += bHasDrive ? 1 : 0;
            else BatteryTubes += bHasDrive ? 1 : 0;
        }
        else continue;
        TestTrue(TEXT("An authored alarm tell is render-only"),
            Model->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Model->CastShadow);
    }
    TestEqual(TEXT("Two real imported ALARM ZONE card meshes"), Cards, 2);
    TestEqual(TEXT("Two real imported detector meshes"), Detectors, 2);
    TestEqual(TEXT("Both imported detectors receive the regenerated live LED parameter"), AnimatedDetectors, 2);
    TestEqual(TEXT("Every white strip mesh receives the regenerated live tube parameter"), WhiteTubes, int32(Room->cells.size()));
    TestEqual(TEXT("Every battery tube receives the regenerated parameter with a black asset default"), BatteryTubes, int32(Room->cells.size()));

    const auto TestDressing = [&](FName Tag, std::initializer_list<FName> Expected, bool bShadow) -> UStaticMeshComponent*
    {
        const auto* Match = Models.FindByPredicate([Tag](const UStaticMeshComponent* Part) { return Part->ComponentHasTag(Tag); });
        if (!TestTrue(TEXT("The streamed Run! mounting path creates the expected finish batch"), Match != nullptr)) return nullptr;
        auto* Part = *Match;
        TSet<FName> Bound;
        for (const auto* Material : Part->GetMaterials())
            if (Material) Bound.Add(Material->GetFName());
        TestTrue(TEXT("The finish is render-only and keeps source shadow participation"),
            Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->CastShadow == bShadow);
        TestEqual(TEXT("Exact source profiles in the finish batch"), Bound.Num(), int32(Expected.size()));
        for (FName Material : Expected)
            TestTrue(FString::Printf(TEXT("Actual finish mesh material %s"), *Material.ToString()), Bound.Contains(Material));
        return Part;
    };
    auto* Vct = TestDressing(TEXT("FrontRooms.RunDress.Floor"),
        {TEXT("M_RunB_Floor"), TEXT("M_RunB_FloorLane"), TEXT("M_RunB_FloorAccent"), TEXT("M_RunB_FloorWax")}, true);
    if (FrontRoomsRunD9::PrototypeEnabled())
    {
        using frontrooms::migration::run_d9::Receiver;
        auto* Walls = TestDressing(TEXT("FrontRooms.RunDress.Skin"),
            {TEXT("M_RunB_BlockLower"),TEXT("M_RunB_BlockUpper"),TEXT("M_RunB_Cove")},false);
        auto* Soffit = TestDressing(TEXT("FrontRooms.RunDress.Soffit"),{TEXT("M_RunB_Soffit")},false);
        TestTrue(TEXT("Actual floor, wall and soffit meshes have the exact authored D9 bands"),
            Vct && Walls && Soffit && Vct->bRenderCustomDepth && Walls->bRenderCustomDepth && Soffit->bRenderCustomDepth &&
            Vct->CustomDepthStencilValue == int32(Receiver::Low) &&
            Walls->CustomDepthStencilValue == int32(Receiver::Low) &&
            Soffit->CustomDepthStencilValue == int32(Receiver::High));
    }
    else
        TestDressing(TEXT("FrontRooms.RunDress.Skin"),
            {TEXT("M_RunB_BlockLower"),TEXT("M_RunB_BlockUpper"),TEXT("M_RunB_Cove"),TEXT("M_RunB_Soffit")},false);
    if (Vct && Vct->GetStaticMesh())
    {
        const auto Box = Vct->GetStaticMesh()->GetBoundingBox();
        TestTrue(TEXT("Native VCT bounds keep the 2.84 m field, source length and 1 mm lift"),
            Box.Min.Equals(FVector(0.,-142.,-1.9),.01) &&
            Box.Max.Equals(FVector(RoomFrame.Length()*100.,142.,.1),.01));
    }

    TSet<FName> WardBacking;
    int32 RunSideFrames = 0;
    for (const auto* Model : Models)
    {
        if (const auto* Structural = Cast<UInstancedStaticMeshComponent>(Model))
        {
            if (const auto* Material = Structural->GetMaterial(0); Material && Structural->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
                WardBacking.Add(Material->GetFName());
        }
        else if (Model->GetStaticMesh() && Model->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_DoorFrame_Steel_DA_Wall")))
        {
            ++RunSideFrames;
            TestTrue(TEXT("An authored RN-K side frame is mounted on the existing solid wall"),
                Model->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        }
    }
    TestTrue(TEXT("All three original Ward structural finish assets remain collidable behind the Run! skin"),
        WardBacking.Contains(TEXT("M_Run_Floor")) && WardBacking.Contains(TEXT("M_Run_Wall")) &&
        WardBacking.Contains(TEXT("M_Run_Ceiling")));
    TestEqual(TEXT("Seven-cell room mounts the two authored side-door wall frames"), RunSideFrames, 2);

    // The authored electric door is 5m from the entrance on the right wall.
    const FVector ElectricEye = At(.1f,5.f) + FVector::UpVector*162.;
    const FVector Face = At(1.44f,5.f) + FVector::UpVector*162.;
    FHitResult LeafHit;
    const bool bFound = World->LineTraceSingleByChannel(LeafHit,ElectricEye,Face,ECC_Visibility);
    TestTrue(TEXT("Normal visibility traces find the RN-K leaf before the solid backing"),
        bFound && Runtime->IsRunSideDoorHit(LeafHit.GetComponent()));
    if (bFound && Runtime->IsRunSideDoorHit(LeafHit.GetComponent()))
    {
        auto* LeafComponent = LeafHit.GetComponent();
        const FVector Home = LeafComponent->GetComponentLocation();
        TestTrue(TEXT("A real locked use is consumed, without creating a traversable map door"),
            Runtime->TryRunSideDoorUse(LeafComponent) && LeafComponent->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
        Runtime->AdvanceRunRoomAlarm(.06f);
        const FVector Jolt = LeafComponent->GetComponentLocation();
        TestTrue(TEXT("The physical queried lock follows the authentic two-millimetre leaf rattle"), FVector::Distance(Home,Jolt) > .05);
        TestTrue(TEXT("An early repeat is handled by the same lock"), Runtime->TryRunSideDoorUse(LeafComponent));
        Runtime->AdvanceRunRoomAlarm(.34f);
        TestTrue(TEXT("The lock settles back to the exact mounted pose"), LeafComponent->GetComponentLocation().Equals(Home,.01));
    }
    Runtime->TickRunRoomAlarm(At(0.f, -.25f));
    TestTrue(TEXT("Meeting the built room changes the shared run deck"), Run.Deck.HasMet());
    Runtime->TickRunRoomAlarm(At(0.f, 1.49f));
    TestTrue(TEXT("A player within the entrance buffer does not trip"), !Alarm.tripped && DeviceEvents == 0);
    Runtime->TickRunRoomAlarm(At(0.f, 1.5f));
    TestTrue(TEXT("Entry threshold trips through the actual native director"),
        Alarm.tripped && !Alarm.fromGoal && Alarm.trips == 1 && DeviceEvents == 1 &&
        DevicePoint && DevicePoint->Equals(At(0.f, 1.5f), .02f) &&
        AlarmRig.State() == run_rooms::AlarmRigState::Tripping);
    TestEqual(TEXT("In the corridor the FMOD Zone is Corridor"), Runtime->RelayAudioZone(At(0.f, 2.f)), 5);
    Runtime->AdvanceRunRoomAlarm(.1f);
    if (FirstStrip && SecondStrip)
    {
        if (!FrontRoomsProceduralLighting::GetReduceFlashing())
            TestTrue(TEXT("The travelling main drop reaches the first fixture before the second"),
                !FirstStrip->IsVisible() && SecondStrip->IsVisible());
        else
            TestTrue(TEXT("Reduce Flashing cross-fades both fixtures together"),
                FMath::IsNearlyEqual(FirstStrip->Intensity, SecondStrip->Intensity, 1e-4f));
        for (int32 I = 0; I < 6; ++I) Runtime->AdvanceRunRoomAlarm(.1f);
        const auto Colour = FirstStrip->GetLightColor();
        TestTrue(TEXT("The existing strip's actual light drives the authored red battery tint on trip"),
            FirstStrip->IsVisible() && Colour.R > .9f && Colour.G < .02f && Colour.B < .02f);
    }

    auto* Hunter = World->SpawnActor<AFrontRoomsRelayActor>();
    FFrontRoomsRelayRigFrame Active;
    Active.Feet = At(0.f, RoomFrame.Length() - 1.f);
    Active.BodyForward = Active.HeadForward = Runtime->GetActorForwardVector();
    Active.State = EFrontRoomsRelayRigState::Hunt;
    if (TestTrue(TEXT("The armed device call can acquire a real loaded native hunter"),
        Hunter && Relay.CommitPlacement(Hunter, Active)))
    {
        Relay.NotifyAway(relay::AwayReason::ExitReached);
        TestTrue(TEXT("Actual hunter Away rearms but an occupied room waits for exit"),
            !Alarm.tripped && Alarm.waitForExit && AlarmRig.State() == run_rooms::AlarmRigState::Resetting);
        Runtime->TickRunRoomAlarm(At(0.f, 4.f));
        TestTrue(TEXT("Remaining inside cannot retrigger the rearmed device"), Alarm.waitForExit && DeviceEvents == 1);

        for (int32 I = 0; I < 40; ++I) Runtime->AdvanceRunRoomAlarm(.1f);
        Runtime->TickRunRoomAlarm(At(0.f, RoomFrame.Length() + .25f));
        Runtime->TickRunRoomAlarm(At(0.f, RoomFrame.Length() - 1.49f));
        TestFalse(TEXT("The goal entrance has the same unarmed buffer"), Alarm.tripped);
        Runtime->TickRunRoomAlarm(At(0.f, RoomFrame.Length() - 1.5f));
        TestTrue(TEXT("Goal entry trips again with the same source device point at the entrance"),
            Alarm.tripped && Alarm.fromGoal && Alarm.trips == 2 && DeviceEvents == 2 &&
            DevicePoint && DevicePoint->Equals(At(0.f, 1.5f), .02f));
        Runtime->RemoveChunk(FIntPoint(Room->chunkB.x, Room->chunkB.y));
        TestTrue(TEXT("Dropping one real chunk removes the rig and imported artwork but keeps the map alarm"),
            !AlarmRig.IsBuilt() && !Run.Floor->Art.IsBuilt() && Alarm.tripped);
        TestTrue(TEXT("A restored tripped room is already tripped without replaying the device"),
            Runtime->RefreshAtWorldLocation(Focus) && AlarmRig.IsBuilt() &&
            AlarmRig.State() == run_rooms::AlarmRigState::Tripped && DeviceEvents == 2);
        if (auto* RestoredDoor = Runtime->FindLoadedDoor(DoorKey))
        {
            TestTrue(TEXT("The real RN-F actor takes a standard wood-core blow"), RestoredDoor->StrikeForRelay(1,5));
            TestTrue(TEXT("RN-F selects its Ward body rather than swapping to a non-window veneer leaf"),
                FindDoorPart(*RestoredDoor,NAME_None,TEXT("Kit_DoorLeafBreak_Ward_DA_body_L0")) != nullptr);
        }
    }
    return true;
}

#endif
