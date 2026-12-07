#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3EasternBodies.hpp"
#include "FrontRoomsStructuresSP3Materials.h"
#include "FrontRoomsProceduralWorld.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source=frontrooms::migration::structures_sp3;
    namespace East=Source::east;
    FVector Unreal(Source::Point P) { return FVector(P.z,P.x,P.y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3EasternTest,"FrontRooms.Structures.SP3.EasternTrainingBowl",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3EasternTest::RunTest(const FString& Parameters)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Private SP3 test client world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("Eastern plate component owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(2100,-3400,140);
    Root->SetWorldLocation(Origin);
    FrontRoomsStructuresSP3::FPlate Plate;
    FrontRoomsStructuresSP3::FOptions Options;
    Options.bV2=Options.bV4=Options.bComputerRamp=Options.bSplitL=Options.bSpiral=Options.bEasternTrainingBowl=true;
    if (!TestTrue(TEXT("Native SP3 source plate and imported Training binding"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);

    for (const Source::Point Stop:{East::TrainingStop,East::BowlStop})
    {
        FHitResult Support,Lid;
        const FVector Floor=Origin+Unreal(Stop);
        // The Training photo stop's feet can overlap the original table's body
        // projection. Ray to the authored plate for this dimensional assertion;
        // the later gameplay walk keeps every body and wall blocking the pawn.
        FCollisionQueryParams PlateQuery;
        for (const auto& Reference:Plate.Components)
        {
            const auto* Shape=Cast<UPrimitiveComponent>(Reference.Get());
            const auto* Slab=Cast<UBoxComponent>(Shape);
            if (Shape && (!Slab || !Slab->GetUnscaledBoxExtent().Equals(FVector(150,150,2.5),.01)))
                PlateQuery.AddIgnoredComponent(Shape);
        }
        const auto Ray=[&](FHitResult& Hit,double A,double B,const FCollisionQueryParams& Params)
        {
            return World->LineTraceSingleByChannel(Hit,Floor+FVector(0,0,A),Floor+FVector(0,0,B),ECC_Visibility,Params);
        };
        TestTrue(TEXT("Original Unity eastern chapter stop has exact physical floor and lid"),
            Ray(Support,20.,-20.,PlateQuery) && Support.ImpactPoint.Equals(Floor,.1) &&
            Ray(Lid,250.,295.,FCollisionQueryParams::DefaultQueryParam) && Lid.ImpactPoint.Equals(Floor+FVector(0,0,290),.1));
    }
    int32 EasternLights=0, FarBowl=0;
    for (const auto& Reference:Plate.Components)
    {
        const auto* Lamp=Cast<USpotLightComponent>(Reference.Get());
        if (!Lamp || Lamp->GetRelativeLocation().Y<East::OriginX) continue;
        const FVector At=Lamp->GetRelativeLocation();
        ++EasternLights;
        if (At.Y>=7500 && At.X>=2400)
        {
            ++FarBowl;
            TestTrue(TEXT("Far Bowl source troffer stays on the two stepped source lids"),
                FMath::IsNearlyEqual(At.Z,At.X<2700?224.:284.,.1));
        }
    }
    TestEqual(TEXT("71 regular and 12 original view troffers"),EasternLights,83);
    TestEqual(TEXT("Far Bowl authored view assignment"),FarBowl,12);
    TestNotNull(TEXT("Original dark dielectric shape witness material"),
        LoadObject<UMaterialInterface>(nullptr,FrontRoomsStructuresSP3Materials::WitnessMaterial));
    int32 BodyCount=0;
    for (const auto& Placement:East::Furniture())
    {
        const auto* Kit=East::FindKit(Placement.name);
        if (!TestNotNull(TEXT("Exact source mesh and sidecar binding"),Kit)) return false;
        const FTransform Pose(FRotator(0.,Placement.yaw,0.),Unreal(Placement.floor));
        int32 DrawCount=0;
        for (const auto& Reference:Plate.Components)
        {
            const auto* Draw=Cast<UStaticMeshComponent>(Reference.Get());
            if (Draw && Draw->GetStaticMesh() && Draw->GetStaticMesh()->GetName()==UTF8_TO_TCHAR(Kit->asset.data()) &&
                Draw->GetRelativeTransform().Equals(Pose,.01))
            {
                ++DrawCount;
                TestTrue(TEXT("Render mesh uses authored sidecar collision exactly once at component level"),
                    Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            }
        }
        TestEqual(TEXT("Exactly one source LOD0 kit per Training placement"),DrawCount,1);
        for (std::size_t Index=0;Index<Kit->bodyCount;++Index)
        {
            const auto& Body=East::Bodies[Kit->firstBody+Index];
            const FVector BodyOrigin=Pose.TransformPosition(Unreal(Body.centre));
            int32 Matches=0;
            for (const auto& Reference:Plate.Components)
            {
                const auto* Box=Cast<UBoxComponent>(Reference.Get());
                if (Box && Box->GetRelativeLocation().Equals(BodyOrigin,.01) &&
                    Box->GetUnscaledBoxExtent().Equals(Unreal(Body.size)*.5,.01) &&
                    Box->GetRelativeRotation().Quaternion().Equals(Pose.GetRotation(),.0001))
                    ++Matches;
            }
            TestEqual(TEXT("Body center, rotation, extent and no-body override match the shipped sidecar"),
                Matches,Placement.body?1:0);
            if (Placement.body) BodyCount+=Matches;
        }
    }
    TestEqual(TEXT("Exact 29 Training sidecar bodies for non-display furniture"),BodyCount,29);

    using FPawn=AFrontRoomsProceduralPreviewCharacter;
    auto* Walker=World->SpawnActor<FPawn>(FPawn::StaticClass(),
        FTransform(Origin+Unreal({4650,89.7,455})),Spawn);
    if (!TestNotNull(TEXT("Real FrontRooms player"),Walker)) return false;
    auto* Movement=Walker->GetCharacterMovement();
    Movement->bRunPhysicsWithNoController=true;
    Movement->MaxWalkSpeed=140.f;
    Movement->MaxStepHeight=30.f;
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    World->BeginPlay();
    // Automation runs this offscreen world inside one engine frame; scheduling a
    // world tick repeatedly would only tick the registered mover once.
    const auto Advance=[&](float Seconds=1.f/60.f)
    {
        Movement->TickComponent(Seconds,LEVELTICK_All,&Movement->PrimaryComponentTick);
    };
    // The third east run is still sloped at z=15.35m, before the lower
    // floor ends at the perpendicular six-riser return. Probe that lower
    // slab separately and validate the walk contact on the actual ramp.
    FHitResult LowerTraining;
    TestTrue(TEXT("The third Training ramp reaches an actual minus .90m slab"),
        World->LineTraceSingleByChannel(LowerTraining,Origin+Unreal({6540,-85,1577}),Origin+Unreal({6540,-97,1577}),ECC_Visibility) &&
        FMath::IsNearlyEqual(LowerTraining.ImpactPoint.Z,Origin.Z-90.,.1));
    const auto TrainingPlate=East::MakePlate();
    const auto RampFloor=[&](const Source::Flight& Flight,FVector Contact)
    {
        const FVector Bottom=Unreal(Flight.RampStart());
        const FVector Top=Unreal(Flight.RampEnd());
        const FVector Horizontal=(Top-Bottom)*FVector(1,1,0);
        const double Alpha=FVector::DotProduct(Contact-Origin-Bottom,Horizontal)/Horizontal.SizeSquared();
        return FMath::Lerp(Bottom.Z,Top.Z,FMath::Clamp(Alpha,0.,1.));
    };
    enum class EFloorWitness { Exact, Walkable, ThirdTrainingRamp, TrainingReturnRamp };
    const auto To=[&](const TCHAR* Name,double X,double Z,double Y,EFloorWitness Witness=EFloorWitness::Exact,
        double ArrivalRadius=5.)
    {
        const FVector Target=Origin+Unreal({X,0.,Z});
        for (int32 Frame=0;Frame<900;++Frame)
        {
            const FVector Gap=Target-Walker->GetActorLocation();
            const double Distance=Gap.Size2D();
            if (Distance<ArrivalRadius) break;
            Walker->AddMovementInput(Gap.GetSafeNormal2D(),1.f,true);
            // The presenter aisle has only a few centimetres of spare width.
            // End each narrow leg without advancing past its aim point.
            const float Step=ArrivalRadius<5. ?
                FMath::Min(1.f/60.f,static_cast<float>(Distance/(2.*Movement->MaxWalkSpeed))) : 1.f/60.f;
            Advance(Step);
        }
        Movement->StopMovementImmediately();
        for (int32 Frame=0;Frame<12;++Frame) Advance();
        const FVector Here=Walker->GetActorLocation();
        const FVector Contact=Movement->CurrentFloor.HitResult.ImpactPoint;
        double ExpectedFloor=Y;
        if (Witness==EFloorWitness::ThirdTrainingRamp) ExpectedFloor=RampFloor(TrainingPlate.flights[5],Contact);
        if (Witness==EFloorWitness::TrainingReturnRamp) ExpectedFloor=RampFloor(TrainingPlate.flights.back(),Contact);
        const double ReachedRadius=ArrivalRadius<5. ? ArrivalRadius+.15 : 7.;
        const bool bActuallyReached=(Here-Target).SizeSquared2D()<FMath::Square(ReachedRadius) &&
            Movement->IsMovingOnGround() && Movement->CurrentFloor.bWalkableFloor &&
            (Witness==EFloorWitness::Walkable || FMath::IsNearlyEqual(Contact.Z,Origin.Z+ExpectedFloor,.7));
        return TestTrue(FString::Printf(TEXT("%s. World pawn %s floor hit %.3f expected %.3f"),
            Name,*Here.ToString(),Contact.Z,Origin.Z+ExpectedFloor),bActuallyReached);
    };
    const auto ThroughPresenter=[&](const TCHAR* Name,double X,double Z,double Y,
        EFloorWitness Witness=EFloorWitness::Exact)
    {
        return To(Name,X,Z,Y,Witness,.5);
    };
    if (!To(TEXT("Walk across the original field's east arch"),5050,455,0) ||
        !To(TEXT("Reach Training mail aisle entrance"),5835,455,0) ||
        !To(TEXT("Pass through Training upper arch"),5835,645,0) ||
        !To(TEXT("Keep to the original east stair side"),6540,645,0) ||
        !To(TEXT("Descend first two-riser flight"),6540,1010,-30) ||
        !To(TEXT("Descend second two-riser flight"),6540,1300,-60) ||
        !To(TEXT("Descend third two-riser flight"),6540,1535,-90,EFloorWitness::ThirdTrainingRamp) ||
        // The right-angle return reaches -30 cm at x=65.4 m. Approach
        // its low end around the actual table, lectern and easel.
        !ThroughPresenter(TEXT("Reach the foot of the third eastern flight"),6540,1554,-90,EFloorWitness::ThirdTrainingRamp) ||
        !ThroughPresenter(TEXT("Leave the eastern flight for the lower presenter strip"),6474,1544,-90,EFloorWitness::Walkable) ||
        !ThroughPresenter(TEXT("Pass south of the original modesty table"),6125,1544,-90) ||
        !ThroughPresenter(TEXT("Turn at the western end of the table"),6088,1570,-90) ||
        !ThroughPresenter(TEXT("Pass west of the lectern to the rear aisle"),6088,1756,-90) ||
        !ThroughPresenter(TEXT("Follow the north presenter aisle behind the lectern"),6370,1756,-90) ||
        !ThroughPresenter(TEXT("Join the six-riser ramp at its low end"),6444,1670,-78,EFloorWitness::Walkable) ||
        !ThroughPresenter(TEXT("Turn between the original modesty table and easel"),6476,1656,-62,EFloorWitness::Walkable) ||
        !ThroughPresenter(TEXT("Climb on the authored six-riser collision plane"),6530,1638,-35,EFloorWitness::TrainingReturnRamp) ||
        !To(TEXT("Cross the Training bottom arch onto the east side passage"),6710,1638,0) ||
        !To(TEXT("Walk out of the side passage to the shared corridor"),6710,455,0) ||
        !To(TEXT("Reach the Bowl's real entrance"),7945,455,0) ||
        !To(TEXT("Walk through the Bowl arch"),7945,760,0) ||
        !To(TEXT("Align with first staggered Bowl flight"),7620,760,0) ||
        !To(TEXT("Descend to the minus 0.60 metre terrace"),7620,1056,-60) ||
        !To(TEXT("Cross the Bowl terrace"),8280,1056,-60) ||
        !To(TEXT("Descend to the minus 1.20 metre floor"),8280,1356,-120) ||
        !To(TEXT("Travel on the low central Bowl floor"),7950,1780,-120) ||
        !To(TEXT("Climb the centre of the far 0.60 metre step"),7950,2250,-60) ||
        !To(TEXT("Align at last Bowl offset flight"),7710,2500,-60) ||
        !To(TEXT("Climb to the original far Bowl rim"),7710,2810,0))
        return false;
    return !HasAnyErrors();
}

#endif
