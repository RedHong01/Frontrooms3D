#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP4.h"
#include "FrontRoomsStructuresSP3Materials.h"

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP4PitRelayStandIn, "FrontRooms.Structures.SP4.PitRelayStandIn",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FSP4PitRelayStandIn::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("The SP4 fixture creates a physics world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* District=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("The native SP4 district owns its full plate"),District)) return false;
    auto* Root=NewObject<USceneComponent>(District);
    District->AddInstanceComponent(Root);
    District->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(FVector(-76800.,38400.,0.));

    FrontRoomsStructuresSP4::FScene Scene;
    if (!TestTrue(TEXT("The normal full SP4 plate includes the Relay witness"),FrontRoomsStructuresSP4::BuildFullPlate(*District,*Root,Scene)))
    {
        AddError(Scene.Error);
        return false;
    }

    UCapsuleComponent* Body=nullptr;
    USphereComponent* Head=nullptr;
    UDynamicMeshComponent* Draw=nullptr;
    int32 BodyCount=0,HeadCount=0,DrawCount=0;
    for (const auto& Component:Scene.Components)
    {
        if (auto* Shape=Cast<UCapsuleComponent>(Component.Get())) { Body=Shape; ++BodyCount; }
        if (auto* Shape=Cast<USphereComponent>(Component.Get())) { Head=Shape; ++HeadCount; }
        if (auto* Mesh=Cast<UDynamicMeshComponent>(Component.Get()); Mesh && Mesh->GetMaterial(0) &&
            Mesh->GetMaterial(0)->GetPathName()==FrontRoomsStructuresSP3Materials::WitnessMaterial)
        {
            Draw=Mesh;
            ++DrawCount;
        }
    }
    if (!TestTrue(TEXT("One original draw, body capsule and head sphere are owned by the district"),
        DrawCount==1 && BodyCount==1 && HeadCount==1 && Draw->GetAttachParent()==Root &&
        Body->GetAttachParent()==Root && Head->GetAttachParent()==Root)) return false;

    const auto* Mesh=Draw->GetMesh();
    if (!TestTrue(TEXT("The source stock capsule and head retain all native geometry"),
        Mesh && Mesh->VertexCount()==1065 && Mesh->TriangleCount()==1600 &&
        Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        return false;

    const FVector Feet(815.,1005.,-120.);
    const FVector Arrival(220.,450.,0.);
    const FVector ExpectedForward=(Arrival-Feet).GetSafeNormal2D();
    // This was the world facing of the captured F1 draw in district-local Unreal axes.
    const FVector SourceForward(-1.1920929e-7,-1.00000012,0.);
    const FTransform Pose=Draw->GetRelativeTransform();
    FBox VisibleBounds(ForceInit);
    for (const int32 Index:Mesh->VertexIndicesItr()) VisibleBounds+=Pose.TransformPosition(Mesh->GetVertex(Index));
    bool bOk=TestTrue(TEXT("The visible 2.05 m witness stands at the source pit crossing and faces the arrival horizontally"),
        FMath::IsNearlyEqual(VisibleBounds.Min.Z,Feet.Z,.01) &&
        FMath::IsNearlyEqual(VisibleBounds.Max.Z,Feet.Z+205.,.01) &&
        VisibleBounds.GetCenter().Equals(Feet+FVector(0.,0.,102.5),.03) &&
        Pose.TransformVectorNoScale(SourceForward).GetSafeNormal().Equals(ExpectedForward,.00001));

    bOk &= TestTrue(TEXT("The original capsule and sphere are enabled with their separate dimensions and centres"),
        Body->IsCollisionEnabled() && Head->IsCollisionEnabled() &&
        Body->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block && Head->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
        Body->GetRelativeLocation().Equals(Feet+FVector(0.,0.,87.5),.01) &&
        Head->GetRelativeLocation().Equals(Feet+FVector(0.,0.,190.),.01) &&
        FMath::IsNearlyEqual(Body->GetUnscaledCapsuleHalfHeight(),87.5f) &&
        FMath::IsNearlyEqual(Body->GetUnscaledCapsuleRadius(),30.f) &&
        FMath::IsNearlyEqual(Head->GetUnscaledSphereRadius(),15.f));

    FCollisionQueryParams Params;
    FHitResult Hit;
    const FVector BodyCentre=Body->GetComponentLocation();
    const FVector HeadCentre=Head->GetComponentLocation();
    bOk &= TestTrue(TEXT("A horizontal approach collides with the body 30 cm before its center"),
        Body->LineTraceComponent(Hit,BodyCentre+FVector(70.,0.,0.),BodyCentre,Params) &&
        FMath::IsNearlyEqual(Hit.Distance,40.f,.15f));
    Hit=FHitResult();
    bOk &= TestTrue(TEXT("The head has its own 15 cm obstruction above the capsule"),
        Head->LineTraceComponent(Hit,HeadCentre+FVector(50.,0.,0.),HeadCentre,Params) &&
        FMath::IsNearlyEqual(Hit.Distance,35.f,.15f));

    Scene.Reset(*District);
    bOk &= TestTrue(TEXT("District scene reset unregisters all three parts"),
        !Body->IsRegistered() && !Head->IsRegistered() && !Draw->IsRegistered());
    return bOk;
}

#endif
