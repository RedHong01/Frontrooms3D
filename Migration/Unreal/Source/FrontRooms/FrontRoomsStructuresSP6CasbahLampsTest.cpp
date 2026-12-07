#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6Approach.h"
#include "FrontRoomsStructuresSP6Casbah.h"
#include "FrontRoomsStructuresSP6PoolFixtures.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6CasbahLamps,"FrontRooms.Structures.SP6.Casbah.Lamps",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6CasbahLamps::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresSP6PoolFixtures;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Casbah native light test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Casbah district owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Root->SetMobility(EComponentMobility::Static);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FrontRoomsStructuresSP6Casbah::FParts Room;
    FState Lamps;
    if (!TestTrue(TEXT("Build the authentic shells before the physical fitting pass"),
            FrontRoomsStructuresSP6Approach::Mount(*Owner,*Root) && FrontRoomsStructuresSP6Casbah::Mount(*Owner,*Root,Room)) ||
        !TestTrue(TEXT("Mount the original admitted Casbah dry fixture set"),Lamps.Build(*Owner,*Root,true,40,true)))
    {
        if (!Room.Error.IsEmpty()) AddError(Room.Error);
        if (!Lamps.GetError().IsEmpty()) AddError(Lamps.GetError());
        return false;
    }

    const TConstArrayView<FFixture> SourceSlots=Lamps.Fixtures();
    int32 NewWalls=0,NewFollowers=0;
    bool bGood=TestEqual(TEXT("The 22 existing requests plus the 14 dry Casbah slots mount"),SourceSlots.Num(),36);
    constexpr int32 ExpectedLeaders[]{63,66,64,65,62,68,68};
    for (const FFixture& Lamp:SourceSlots)
    {
        if (Lamp.SourceOrdinal<62) continue;
        if (!TestTrue(TEXT("No Casbah underwater lamp slot is mounted"),Lamp.SourceOrdinal<76)) return false;
        bGood&=TestTrue(TEXT("Original scene budget ordinal and non-view membership"),
            Lamp.ShadowOrdinal==40+Lamp.SourceOrdinal && !Lamp.bView);
        auto* Light=Lamp.Light.Get();
        if (!TestNotNull(TEXT("Each admitted request owns its registered native spotlight"),Light)) return false;
        bGood&=TestTrue(TEXT("Authentic authored 11 metre light range on Casbah sources"),
            Light->IsRegistered() && FMath::IsNearlyEqual(Light->AttenuationRadius,1100.));
        if (Lamp.bWallBox)
        {
            ++NewWalls;
            bGood&=TestTrue(TEXT("Original seven 2 m P1-A lid fits have real housing, lens and collision-free glow"),
                Lamp.Wall.foundWall && Lamp.Wall.flat && FMath::IsNearlyEqual(Lamp.Wall.rise,2.f,.015f) &&
                Lamp.Housing.IsValid() && !Lamp.Housing->IsQueryCollisionEnabled() &&
                Lamp.LensDrive.IsValid() && Lamp.GlowDrive.IsValid() && Lamp.Glow.IsValid() &&
                !Lamp.Glow->IsQueryCollisionEnabled());
        }
        else
        {
            ++NewFollowers;
            const int32 SourceIndex=Lamp.SourceOrdinal-69;
            bGood&=TestTrue(TEXT("The seven original existing down-fill followers retain their exact wall fixture IDs without standalone hardware"),
                SourceIndex>=0 && SourceIndex<UE_ARRAY_COUNT(ExpectedLeaders) && Lamp.Leader>=0 && Lamp.Leader<SourceSlots.Num() &&
                SourceSlots[Lamp.Leader].SourceOrdinal==ExpectedLeaders[SourceIndex] && Lamp.Fill.kind==Source::FillKind::Follow &&
                !Lamp.Housing.IsValid() && !Lamp.Glow.IsValid());
        }
    }
    bGood&=TestEqual(TEXT("Seven real Casbah P1-A fixtures"),NewWalls,7);
    bGood&=TestEqual(TEXT("Seven followers on those Casbah P1-A fixtures"),NewFollowers,7);
    Lamps.Reset();
    bGood&=TestTrue(TEXT("Fixture teardown leaves the authentic Casbah structure in place"),
        Lamps.Fixtures().IsEmpty() && Room.Solids.Num()==88 && Room.Solids[0].IsValid() && Room.Solids[0]->IsRegistered());
    return bGood;
}

#endif
