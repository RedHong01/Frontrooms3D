#include "FrontRoomsRunLookBackHardware.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "../../../UnrealCore/FrontRoomsRunEndLookBack.hpp"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLookBackHardwareTest,
    "FrontRooms.Run.LookBack.HardwareArt", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLookBackHardwareTest::RunTest(const FString&)
{
    namespace Source = frontrooms::migration::run_recede::look_back;
    namespace Native = FrontRoomsRunLookBackHardware;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    const auto Finish=[World]()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Scene owner"),Owner))
    {
        Finish();
        return false;
    }
    auto* Head=NewObject<USceneComponent>(Owner);
    Head->SetMobility(EComponentMobility::Movable);
    Owner->SetRootComponent(Head);
    Head->RegisterComponent();
    auto* Hinge=NewObject<USceneComponent>(Owner);
    Hinge->SetupAttachment(Head);
    Hinge->SetMobility(EComponentMobility::Movable);
    Hinge->SetRelativeRotation(FRotator(0,90,0));
    Hinge->SetRelativeLocation(FVector(0,-50,0));
    Hinge->RegisterComponent();

    Native::FSweeps Sweeps;
    auto* Bar=Native::MountPanicBar(*Owner,*Hinge);
    if (!TestTrue(TEXT("Load real generated rubber and steel and register three sweeps"),Sweeps.Build(*Owner,*Head)) ||
        !TestNotNull(TEXT("Mount original stainless bar"),Bar))
    {
        Finish();
        return false;
    }

    auto* Leaf=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_SteelRun_DA/")
        TEXT("Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0.Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0"));
    TestTrue(TEXT("Actual native leaf has no overlap with the standalone bar beyond 3.5 cm"),
        Leaf && Leaf->GetBoundingBox().Max.Y<3.5 && Leaf->GetBoundingBox().Min.Y>-3.5);

    auto* Left=Sweeps.GetSide(0);
    auto* Right=Sweeps.GetSide(1);
    auto* Top=Sweeps.GetTop();
    TestTrue(TEXT("Satin stainless material bound to a collisionless 80 × 5 × 5 cm Cube"),
        Bar->GetMaterial(0)->GetName()==TEXT("M_Prop_StainlessSatin") &&
        Bar->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Bar->GetAttachParent()==Hinge &&
        Bar->GetRelativeScale3D().Equals(FVector(.8,.05,.05),1.e-6) && Bar->GetComponentLocation().Equals(FVector(-6,0,100),1.e-6));
    TestTrue(TEXT("Both side sweeps and the permanent top are rooted on the head"),
        Left->GetAttachParent()==Head && Right->GetAttachParent()==Head && Top->GetAttachParent()==Head &&
        Left->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Right->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
        Top->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
        Left->GetRelativeLocation().Equals(FVector(0,-141,144),1.e-4) &&
        Right->GetRelativeLocation().Equals(FVector(0,141,144),1.e-4) &&
        Top->GetRelativeLocation().Equals(FVector(0,0,289),1.e-4) &&
        Top->GetRelativeScale3D().Equals(FVector(.06,2.8,.02),1.e-6));

    const auto Size=[this,Left,Right,Top](const TCHAR* Label, double Depth, double Width)
    {
        TestTrue(Label,Left->GetRelativeScale3D().Equals(FVector(Depth,Width,2.88),1.e-6) &&
            Right->GetRelativeScale3D().Equals(FVector(Depth,Width,2.88),1.e-6) &&
            Top->GetRelativeScale3D().Equals(FVector(.06,2.8,.02),1.e-6));
    };
    Source::Motion State(27,42);
    const auto Advance=[&](float Delta,float Angle)
    {
        State.Tick({Source::Phase::Tripped,Delta,0,Angle,false},
            [](const Source::Bounds&){return false;},[](const Source::Signal&){});
        Sweeps.Apply(State);
    };
    Sweeps.Apply(State);
    Size(TEXT("Initial seating"),.06,.02);
    Advance(.101f,180);
    TestTrue(TEXT("The unseen step waits with the original hanging tail"),State.TailState()==Source::TailPhase::Hanging);
    Size(TEXT("Relaxed at step during wait"),.05,.012);
    Advance(.001f,0);
    Advance(State.Geometry().LastLand()+.02f,0);
    Size(TEXT("Quarter elapsed uses cubic smoothstep"),.0515625,.01325);
    Advance(.020f,0);
    Size(TEXT("Mid compression"),.055,.016);
    Advance(.040f,0);
    Size(TEXT("Fully compressed 80 ms after knock"),.06,.02);
    Advance(.75f,0);
    Size(TEXT("Return to rest retains the seated dimensions"),.06,.02);

    const auto Lift=Source::Tail::Knock(.02f,true,true).barLift;
    Native::SetPanicBarLift(*Bar,Lift);
    TestTrue(TEXT("Bar moves independently of door yaw, even with Reduce Flashing"),
        FMath::IsNearlyEqual(Bar->GetRelativeLocation().Z,100.1945011,1.e-5) &&
        Hinge->GetRelativeRotation().Equals(FRotator(0,90,0),1.e-6));
    Native::SetPanicBarLift(*Bar,Source::Tail::Knock(.05f,false,false).barLift);
    TestTrue(TEXT("Bar crosses its own hinge-local resting height"),Bar->GetRelativeLocation().Z<100);
    Native::SetPanicBarLift(*Bar,0.f);
    TestTrue(TEXT("Clearing the signal returns to the real mount exactly"),
        Bar->GetRelativeLocation()==FVector(50,6,100));
    Finish();
    return true;
}
#endif
