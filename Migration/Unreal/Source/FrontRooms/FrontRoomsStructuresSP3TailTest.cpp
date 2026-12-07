#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3MezzanineBodies.hpp"
#include "FrontRoomsStructuresSP3Spiral.hpp"
#include "FrontRoomsProceduralWorld.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Source=frontrooms::migration::structures_sp3;
    namespace Tail=Source::tail;
    namespace Spiral=Source::spiral;
    FVector Native(Source::Point P){return FVector(P.z,P.x,P.y);}

    struct FPlayPlate
    {
        explicit FPlayPlate(FAutomationTestBase& InTest):Test(InTest) {}
        ~FPlayPlate()
        {
            if (!World) return;
            GEngine->DestroyWorldContext(World);
            World->DestroyWorld(false);
        }

        bool Mount(bool bFlat)
        {
            World=UWorld::CreateWorld(EWorldType::Game,false);
            if (!Test.TestNotNull(TEXT("Isolated SP3 tail client world"),World)) return false;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
            if (!Test.TestNotNull(TEXT("Generated SP3 tail owner"),Owner)) return false;
            auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
            Owner->AddInstanceComponent(Root);
            Owner->SetRootComponent(Root);
            Root->RegisterComponent();
            Root->SetWorldLocation(Origin);
            FrontRoomsStructuresSP3::FOptions Options;
            Options.bV2=Options.bV4=Options.bComputerRamp=Options.bSplitL=Options.bSpiral=true;
            Options.bFileMezzanine=!bFlat;
            Options.bF8FlatLid=bFlat;
            if (!Test.TestTrue(TEXT("Compose original eastern tail and actual imported mesh families"),
                FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
            {
                Test.AddError(Plate.Error);
                return false;
            }
            World->UpdateWorldComponents(false,false);
            return true;
        }

        bool Ray(const TCHAR* Label,Source::Point From,Source::Point To,Source::Point At) const
        {
            FHitResult Hit;
            return Test.TestTrue(Label,World->LineTraceSingleByChannel(Hit,Origin+Native(From),Origin+Native(To),ECC_Visibility)&&
                Hit.ImpactPoint.Equals(Origin+Native(At),.15));
        }

        bool BeginWalk(Source::Point SpawnFeet,bool bRelay=false)
        {
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const double HalfHeight=bRelay?102.5:87.5;
            const FVector First=Origin+Native(SpawnFeet)+FVector(0,0,HalfHeight+2.15);
            using FPawn=AFrontRoomsProceduralPreviewCharacter;
            Walker=World->SpawnActor<FPawn>(FPawn::StaticClass(),FTransform(First),Spawn);
            if (!Test.TestNotNull(TEXT("Real FrontRooms capsule and movement component"),Walker)) return false;
            Walker->GetCapsuleComponent()->SetCapsuleHalfHeight(HalfHeight,true);
            Movement=Walker->GetCharacterMovement();
            Movement->bRunPhysicsWithNoController=true;
            Movement->MaxWalkSpeed=165.f;
            if (bRelay) Movement->MaxStepHeight=30.f;
            World->InitializeActorsForPlay(FURL());
            World->GetWorldSettings()->NotifyBeginPlay();
            World->BeginPlay();
            return true;
        }

        bool Walk(const TCHAR* Label,double X,double Z,double Height)
        {
            const FVector Target=Origin+Native({X,0.,Z});
            for (int32 Frame=0;Frame<1300;++Frame)
            {
                const FVector Gap=Target-Walker->GetActorLocation();
                if (Gap.SizeSquared2D()<25.) break;
                Walker->AddMovementInput(Gap.GetSafeNormal2D(),1.f,true);
                AdvanceMovement();
            }
            Movement->StopMovementImmediately();
            for (int32 Frame=0;Frame<12;++Frame) AdvanceMovement();
            const FVector Here=Walker->GetActorLocation();
            const double Floor=Movement->CurrentFloor.HitResult.ImpactPoint.Z-Origin.Z;
            return Test.TestTrue(FString::Printf(TEXT("%s. Pawn %s, floor %.3f expected %.3f"),Label,*Here.ToString(),Floor,Height),
                (Here-Target).SizeSquared2D()<49. && Movement->IsMovingOnGround() &&
                Movement->CurrentFloor.IsWalkableFloor() && FMath::IsNearlyEqual(Floor,Height,.8));
        }

        FAutomationTestBase& Test;
        UWorld* World=nullptr;
        FrontRoomsStructuresSP3::FPlate Plate;
        const FVector Origin{710,-15100,170};

    private:
        void AdvanceMovement()
        {
            // One actual character physics step; nested UWorld ticks would
            // share the same engine frame and skip the later queued ticks.
            Movement->TickComponent(1.f/60.f,LEVELTICK_All,&Movement->PrimaryComponentTick);
        }
        AFrontRoomsProceduralPreviewCharacter* Walker=nullptr;
        UCharacterMovementComponent* Movement=nullptr;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3MezzTest,"FrontRooms.Structures.SP3.FileMezzanine",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3MezzTest::RunTest(const FString&)
{
    FPlayPlate Scene(*this);
    if (!Scene.Mount(false)) return false;
    TestEqual(TEXT("Only the source Mezzanine local probe belongs to this slice"),Scene.Plate.LocalProbes.Num(),1);
    if (Scene.Plate.LocalProbes.Num()==1)
    {
        const auto& Probe=Scene.Plate.LocalProbes[0];
        TestTrue(TEXT("Mezzanine original off-centre probe eye and 256px box"),
            Probe.Capture.Equals(Native(Tail::MezzProbe.eye),.01) && Probe.Influence.GetCenter().Equals(Native(Tail::MezzProbe.centre),.01) &&
            Probe.Influence.GetSize().Equals(Native(Tail::MezzProbe.extent),.01) && Probe.Resolution==256);
    }
    TestEqual(TEXT("The prior Spiral physics is still preserved"),Scene.Plate.SpiralWalkTriangles,120);
    TestEqual(TEXT("Original equally profiled but translated B4-S has real walk triangles"),Scene.Plate.MezzanineSpiralWalkTriangles,120);
    TestEqual(TEXT("Each of two B4-S entrances and exits has its own conditional Relay box"),
        Scene.Plate.SpiralRelayBlockers.Num(),4);
    Scene.Ray(TEXT("Original Mezzanine stop floor"),Tail::MezzStop+Source::Point{0,12,0},
        Tail::MezzStop-Source::Point{0,12,0},Tail::MezzStop);
    Scene.Ray(TEXT("The gallery is 270cm above the main floor"),{17700,300,1100},{17700,262,1100},{17700,270,1100});
    Scene.Ray(TEXT("The file room main lid is 540cm high"),{17700,480,800},{17700,550,800},{17700,540,800});
    Scene.Ray(TEXT("The authored collision-only straight-flight subspace blocker"),{18055,100,890},{18055,100,970},{18055,100,930});
    const auto Plan=Spiral::Make();
    for (const int32 Index : {12,26,39,53})
    {
        const auto& Quad=Plan.walk[Index];
        const auto Sample=(Quad[0]+Quad[1]+Quad[2])*(1./3.)+Tail::SpiralOffset;
        Scene.Ray(TEXT("Translated B4-S walk ramp physically exists"),Sample+Source::Point{0,12,0},
            Sample-Source::Point{0,10,0},Sample);
    }

    int32 TallTroffers=0,UnderTroffers=0;
    for (const auto& Reference:Scene.Plate.Components)
    {
        const auto* Lamp=Cast<USpotLightComponent>(Reference.Get());
        if (!Lamp || Lamp->GetRelativeLocation().Y<17100. || Lamp->GetRelativeLocation().Y>=18300. ||
            Lamp->GetRelativeLocation().X<600.) continue;
        const FVector Mount=Lamp->GetRelativeLocation();
        if (FMath::IsNearlyEqual(Mount.Z,534.,.1)) ++TallTroffers;
        if (FMath::IsNearlyEqual(Mount.Z,244.,.1) && FMath::IsNearlyEqual(Mount.X,1275.,.1)) ++UnderTroffers;
    }
    TestEqual(TEXT("12 main tall-lid luminaires"),TallTroffers,12);
    TestEqual(TEXT("4 truly unshifted gallery underfill luminaires"),UnderTroffers,4);

    int32 Bodies=0;
    for (const auto& Pose:Tail::Furniture())
    {
        const auto* Kit=Tail::FindKit(Pose.name);
        if (!TestNotNull(TEXT("Original File Room mesh + sidecar"),Kit)) return false;
        const FTransform Local(FRotator(0.,Pose.yaw,0.),Native(Pose.floor));
        int32 Models=0;
        for (const auto& Reference:Scene.Plate.Components)
        {
            const auto* Draw=Cast<UStaticMeshComponent>(Reference.Get());
            if (Draw && Draw->GetStaticMesh() && Draw->GetStaticMesh()->GetName()==UTF8_TO_TCHAR(Kit->asset.data()) &&
                Draw->GetRelativeTransform().Equals(Local,.01)) ++Models;
        }
        TestEqual(TEXT("Original imported file room prop at its exact pivot"),Models,1);
        for (std::size_t I=0;I<Kit->bodyCount;++I)
        {
            const auto& Definition=Tail::Bodies[Kit->firstBody+I];
            int32 Matches=0;
            for (const auto& Reference:Scene.Plate.Components)
            {
                const auto* Box=Cast<UBoxComponent>(Reference.Get());
                if (Box && Box->GetRelativeLocation().Equals(Local.TransformPosition(Native(Definition.centre)),.01) &&
                    Box->GetUnscaledBoxExtent().Equals(Native(Definition.size)*.5,.01) &&
                    Box->GetRelativeRotation().Quaternion().Equals(Local.GetRotation(),.0001)) ++Matches;
            }
            TestEqual(TEXT("Real sidecar body and source no-collision overrides"),Matches,Pose.body?1:0);
            Bodies+=Matches;
        }
    }
    TestEqual(TEXT("Exactly 25 original physical furniture volumes in the file room"),Bodies,25);

    const auto ObstructsB4=[&](bool bRelay)
    {
        Scene.Plate.SetSpiralRelayBody(bRelay);
        const auto* Part=Scene.Plate.SpiralRelayBlockers[2].Get();
        if (!Part) return false;
        const FVector At=Part->GetComponentLocation();
        TArray<FOverlapResult> Overlaps;
        Scene.World->OverlapMultiByChannel(Overlaps,At,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(3.));
        return Overlaps.ContainsByPredicate([&](const FOverlapResult& Hit){return Hit.GetComponent()==Part;});
    };
    TestFalse(TEXT("Normal player B4-S entrance has no Relay volume"),ObstructsB4(false));
    TestTrue(TEXT("Relay body activates the same B4-S exclusion authored by Unity"),ObstructsB4(true));
    // Source beyond cell (42,1), north face: x=17490..17640, z=600.
    constexpr double MezzArchCentre=17565.;
    Scene.Ray(TEXT("The actual Mezzanine arch has the authored 2.20m head"),
        {MezzArchCentre,205,600},{MezzArchCentre,240,600},{MezzArchCentre,220,600});
    if (!Scene.BeginWalk({15400,0,455},true) ||
        !Scene.Walk(TEXT("Walk from the Lounge corridor to the original Mezzanine arch"),MezzArchCentre,455,0) ||
        !Scene.Walk(TEXT("A 2.05 metre Relay body fits through the original arch"),MezzArchCentre,665,0) ||
        !Scene.Walk(TEXT("Clear the Spiral screen via the straight flight aisle"),17450,665,0) ||
        !Scene.Walk(TEXT("Reach the original straight flight's walk line"),17450,990,0) ||
        !Scene.Walk(TEXT("Ascend the original Relay B2 ramp"),18200,990,270) ||
        !Scene.Walk(TEXT("Exit the B2 directly onto its gallery"),18200,1140,270)) return false;
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3FlatLidTest,"FrontRooms.Structures.SP3.F8FlatLid",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3FlatLidTest::RunTest(const FString&)
{
    FPlayPlate Scene(*this);
    if (!Scene.Mount(true)) return false;
    TestEqual(TEXT("F8 adds its source probe beside the surviving Mezzanine probe"),Scene.Plate.LocalProbes.Num(),2);
    if (Scene.Plate.LocalProbes.Num()==2)
    {
        const auto& Probe=Scene.Plate.LocalProbes[1];
        TestTrue(TEXT("F8 original 128px centre-of-bounds probe"),
            Probe.Capture.Equals(Native(Tail::F8Probe.eye),.01) && Probe.Influence.GetCenter().Equals(Native(Tail::F8Probe.centre),.01) &&
            Probe.Influence.GetSize().Equals(Native(Tail::F8Probe.extent),.01) && Probe.Resolution==128);
    }
    constexpr double Heights[]{-120,-60,0,60};
    for (int32 Column=0;Column<4;++Column)
    {
        const double X=19650.+300.*Column,Floor=Heights[Column];
        Scene.Ray(TEXT("Original F8 floor continuum"),{X,Floor+15,1200},{X,Floor-15,1200},{X,Floor,1200});
        Scene.Ray(TEXT("One flat 2.9m ceiling across all source floor heights"),{X,260,1200},{X,300,1200},{X,290,1200});
    }
    Scene.Ray(TEXT("The original closed east boundary of the full corridor"),{20900,85,450},{21100,85,450},{20992,85,450});
    if (!Scene.BeginWalk({20100,0,455}) ||
        !Scene.Walk(TEXT("Walk to the F8 arch"),20255,455,0) ||
        !Scene.Walk(TEXT("Enter F8 on its zero level"),20255,780,0) ||
        !Scene.Walk(TEXT("Descend the near western connection to minus .6m"),19950,780,-60) ||
        !Scene.Walk(TEXT("Line up with the next F8 stair"),19950,1020,-60) ||
        !Scene.Walk(TEXT("Cross to minus 1.2m"),19650,1020,-120) ||
        !Scene.Walk(TEXT("Walk on the far side of the low terrace"),19650,1650,-120) ||
        !Scene.Walk(TEXT("Climb its different return connection"),19950,1650,-60) ||
        !Scene.Walk(TEXT("Reach the other step to the zero level"),19950,1320,-60) ||
        !Scene.Walk(TEXT("Climb back to zero on the second upper connection"),20250,1320,0) ||
        !Scene.Walk(TEXT("Align with the high side flight"),20250,990,0) ||
        !Scene.Walk(TEXT("Climb to plus .6m under the same flat lid"),20550,990,60) ||
        !Scene.Walk(TEXT("Walk along the upper terrace"),20550,1680,60) ||
        !Scene.Walk(TEXT("Return by the second upper stair run"),20250,1680,0))return false;
    return !HasAnyErrors();
}

#endif
