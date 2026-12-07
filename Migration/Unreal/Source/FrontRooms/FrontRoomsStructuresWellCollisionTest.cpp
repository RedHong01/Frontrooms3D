#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresWellCollision.h"
#include "../../../UnrealCore/FrontRoomsStructuresWellCore.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellSpiral.hpp"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStructuresWellCollisionTest,"FrontRooms.Structures.SP2.CollisionPlan",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStructuresWellCollisionTest::RunTest(const FString&)
{
    namespace Well = frontrooms::migration::structures_well;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Independent SP2 physics world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
    if(!TestNotNull(TEXT("Well collider owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FrontRoomsStructuresWellCollision::FParts Parts;
    FrontRoomsStructuresWellCollision::Build(*Owner,*Root,Parts);
    if(!TestEqual(TEXT("Eight B3 slopes, two basin exits and two Office balcony approaches"),Parts.Flights,12)) return false;
    const auto InUnreal=[](double East,double Up,double North){return 100.*FVector(North,East,Up);};
    const auto Trace=[&](FHitResult& Hit, FVector A, FVector B)
    {
        return World->LineTraceSingleByChannel(Hit,A,B,ECC_Pawn,FCollisionQueryParams(SCENE_QUERY_STAT(SP2WellCollision),false));
    };
    const auto Surface=[&](const TCHAR* Label,double East,double North,double From,double To,double ExpectedHeight)
    {
        FHitResult Hit;
        const bool bFound=Trace(Hit,InUnreal(East,From,North),InUnreal(East,To,North));
        return TestTrue(Label,bFound && Hit.GetActor()==Owner && FMath::IsNearlyEqual(Hit.Location.Z,100.*ExpectedHeight,.035));
    };

    Surface(TEXT("Sightline through all three floor openings reaches original basin bottom"),10.5,16.5,18.,-1.4,-1.12);
    Surface(TEXT("On arrival the Level 0 floor is at 16.8 m"),10.5,8.,17.,16.6,16.8);
    Surface(TEXT("The Office north balcony sits 0.30 m below its level"),10.5,19.5,12.85,12.4,12.6);
    Surface(TEXT("The extra Level 0 notch exposes the office below"),13.5,7.5,17.,12.7,12.9);
    Surface(TEXT("The actual Office bridge spans the void at level height"),10.5,13.5,13.12,12.6,12.9);
    Surface(TEXT("The reserved glass-block floor has its source collision"),16.5,13.5,17.,16.6,16.8);
    for (double Story : Well::CoreLevels)
    {
        FHitResult Opening,Jamb;
        const auto A=InUnreal(20.65,Story+1.,10.5), B=InUnreal(21.5,Story+1.,10.5);
        TestFalse(TEXT("The authored west doorway is physically open on this storey"),Trace(Opening,A,B));
        TestTrue(TEXT("The nearby west wall stays collidable beside that doorway"),
            Trace(Jamb,InUnreal(20.65,Story+1.,9.25),InUnreal(21.5,Story+1.,9.25)));
    }
    Well::EmitCore([&](const auto& Element)
    {
        if constexpr (std::is_same_v<std::decay_t<decltype(Element)>,Well::Flight>)
        {
            const double North=Element.foot.north+Element.northSign*(Element.risers*.5-1.)*Element.tread;
            const double Height=Element.foot.up+Element.risers*Element.rise*.5;
            Surface(TEXT("B3 has one collision ramp through the original nosing line"),
                Element.foot.east,North,Height+.18,Height-.18,Height);
        }
    });

    {
        FHitResult Slot, Wall, Frame, Bridge, Glass;
        TestFalse(TEXT("Service cascade slot stays open through the south wall"),
            Trace(Slot,InUnreal(10.5,9.15,8.7),InUnreal(10.5,9.15,9.3)));
        TestTrue(TEXT("The structural band above the service slot retains collision"),
            Trace(Wall,InUnreal(10.5,9.65,8.7),InUnreal(10.5,9.65,9.3)));
        TestFalse(TEXT("The Office bridge leaves its actual exit clear"),
            Trace(Bridge,InUnreal(14.75,13.8,13.5),InUnreal(15.25,13.8,13.5)));
        TestTrue(TEXT("The opaque frame stays beside the Office bridge opening"),
            Trace(Frame,InUnreal(14.75,13.8,12.675),InUnreal(15.25,13.8,12.675)));
        TestTrue(TEXT("The Level 0 arrival glass guard contains the shaft"),
            Trace(Glass,InUnreal(10.5,17.6,8.7),InUnreal(10.5,17.6,9.02)) &&
            FMath::IsNearlyEqual(Glass.Location.X,889.,.05));
    }
    Surface(TEXT("The west approach rises two authored nosings to the Office gallery"),
        9.45,19.5,12.99,12.57,12.675);
    Surface(TEXT("The east approach rises two authored nosings to the Office gallery"),
        11.55,19.5,12.99,12.57,12.675);


    {
        namespace Spiral=Well::spiral;
        TestEqual(TEXT("The source half-landing keeps all 66 physical walk triangles"),Parts.SpiralWalkTriangles,66);
        TestEqual(TEXT("Both authored B4-L ribbons retain their collision bands"),Parts.SpiralRibbonBoxes,64);
        TestEqual(TEXT("Both authored B4-L entrances are Relay restricted"),Parts.SpiralRelayBlockers.Num(),2);
        if(!TestNotNull(TEXT("The original helical contact geometry is built in Chaos"),Parts.SpiralWalk.Get()))return false;
        int32 Sample=0;
        Spiral::EmitDrySpiral([&](const auto& Piece)
        {
            if constexpr (std::is_same_v<std::decay_t<decltype(Piece)>,Spiral::Quad>)
            {
                if (Sample++ % 6 != 3) return;
                const auto A=Piece.points[0], C=Piece.points[2];
                const auto From=InUnreal((A.east+C.east)*.5,(A.up+C.up)*.5+.04,(A.north+C.north)*.5);
                FHitResult Hit;
                TestTrue(TEXT("Ray meets the authored helical face including the flat middle landing"),
                    Trace(Hit,From,From-FVector(0,0,8.)) && Hit.GetComponent()==Parts.SpiralWalk.Get() &&
                    FMath::IsNearlyEqual(Hit.Location.Z,From.Z-4.,.055));
            }
        });
        const auto Openings=[&](bool bRelay)
        {
            Parts.SetRelayBody(bRelay);
            FHitResult Foot, Landing;
            const bool bAtFoot=Trace(Foot,InUnreal(18.525,1.2,.02),InUnreal(18.525,1.2,1.95));
            const bool bAtLanding=Trace(Landing,InUnreal(19.72,5.45,8.3),InUnreal(18.42,5.45,8.3));
            if(bRelay && Parts.SpiralRelayBlockers.Num()==2)
                return bAtFoot && bAtLanding && Foot.GetComponent()==Parts.SpiralRelayBlockers[0].Get() &&
                    Landing.GetComponent()==Parts.SpiralRelayBlockers[1].Get();
            return !bAtFoot && !bAtLanding;
        };
        TestTrue(TEXT("Player can approach both entrance gates"),Openings(false));
        TestTrue(TEXT("Relay cannot enter the B4-L stair from either direction"),Openings(true));
        TestTrue(TEXT("Switching back to the player reopens both gates"),Openings(false));
    }

    {
        FHitResult Side, Crown, Head, SpringEdge, FallsWall, Lid;
        TestEqual(TEXT("F0 dry collision exactly matches all captured original boxes"),Parts.HallBoxes,179);
        TestFalse(TEXT("The arcade's middle arch admits the original aisle to basin route"),
            Trace(Side,InUnreal(5.1,1.6,13.5),InUnreal(6.4,1.6,13.5)));
        TestFalse(TEXT("The exact round arcade crown leaves headroom at its centre"),
            Trace(Crown,InUnreal(5.1,5.5,13.5),InUnreal(6.4,5.5,13.5)));
        TestTrue(TEXT("The original wall above the round crown remains solid"),
            Trace(Head,InUnreal(5.1,5.9,13.5),InUnreal(6.4,5.9,13.5)));
        TestTrue(TEXT("The original arch's curved spandrel blocks below the crown toward the jamb"),
            Trace(SpringEdge,InUnreal(5.1,5.35,12.425),InUnreal(6.4,5.35,12.425)));
        TestTrue(TEXT("The original wall south of the basin stays physical"),
            Trace(FallsWall,InUnreal(10.5,3.0,8.6),InUnreal(10.5,3.0,9.15)));
        TestTrue(TEXT("The tile lid has its original 8.7 metre soffit"),
            Trace(Lid,InUnreal(1.5,8.55,5.0),InUnreal(1.5,8.9,5.0)) &&
            FMath::IsNearlyEqual(Lid.Location.Z,870.,.03));
        TestFalse(TEXT("The six by six metre B4-L laylight opening stays open"),
            Trace(Lid,InUnreal(19.5,8.55,4.5),InUnreal(19.5,8.9,4.5)));
    }

    {
        FHitResult Centre, Pane, BridgeGuard, ServiceFront, ServiceMesh, WestTop;
        TestFalse(TEXT("The Office passage is still unobstructed at the midpoint of the bridge"),
            Trace(Centre,InUnreal(14.75,13.8,13.5),InUnreal(15.25,13.8,13.5)));
        TestTrue(TEXT("The adjacent 12 mm assembly retains original glazing collision"),
            Trace(Pane,InUnreal(14.75,13.8,12.4),InUnreal(15.25,13.8,12.4)) &&
            FMath::IsNearlyEqual(Pane.Location.Y,1499.4,.03));
        TestTrue(TEXT("The east-west bridge physically guards its south edge"),
            Trace(BridgeGuard,InUnreal(10.5,13.6,12.92),InUnreal(10.5,13.6,12.63)));
        TestTrue(TEXT("The actual long service window is solid across the original opening"),
            Trace(ServiceFront,InUnreal(10.5,10.65,17.85),InUnreal(10.5,10.65,18.15)) &&
            FMath::IsNearlyEqual(ServiceFront.Location.X,1799.4,.03));
        TestTrue(TEXT("The service mesh starts above its .60 m block upstand and keeps its source height"),
            Trace(ServiceMesh,InUnreal(15.32,10.4,13.5),InUnreal(14.95,10.4,13.5)));
        TestTrue(TEXT("The Level 0 west window has native collision throughout the authored frame"),
            Trace(WestTop,InUnreal(5.82,18.3,10.5),InUnreal(6.15,18.3,10.5)) &&
            FMath::IsNearlyEqual(WestTop.Location.Y,599.4,.03));
    }

    {
        FHitResult Column,Fence;
        TestTrue(TEXT("The first authored gallery column physically supports the pool deck"),
            Trace(Column,InUnreal(15.28,3.1,12.0),InUnreal(16.0,3.1,12.0)) &&
            FMath::IsNearlyEqual(Column.Location.Y,1540.,.05));
        TestTrue(TEXT("The north gallery rim has its original 1.07 metre safety wall"),
            Trace(Fence,InUnreal(18.3,5.45,17.62),InUnreal(18.3,5.45,18.03)) &&
            FMath::IsNearlyEqual(Fence.Location.X,1780.,.05));
    }
    return !HasAnyErrors();
}

#endif
