#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP4PitCubicles.h"

#include "../../../UnrealCore/FrontRoomsStructuresSP4Controls.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP4PitCubicles.hpp"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP4RaisedCubicles,"FrontRooms.Structures.SP4.RaisedCubicles",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP4RaisedCubicles::RunTest(const FString&)
{
    namespace Layout=frontrooms::structures::sp4::pit_cubicles;
    namespace Office=frontrooms::structures::sp4;
    if (!GEngine) return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A native world hosts the authored raised floor station clusters"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!Owner) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(FVector(-1500.,7100.,15.));

    FrontRoomsStructuresSP4PitCubicles::FParts Raised;
    if (!FrontRoomsStructuresSP4PitCubicles::BuildRaised(*Owner,*Root,Raised))
    {
        AddError(Raised.Error);
        return false;
    }
    if (!TestTrue(TEXT("Only the raised floor's two real models and 16 original prisms are mounted"),
        Raised.Batches.Num()==2 && Raised.Bodies.Num()==16)) return false;
    const auto* Panels=Raised.Batches[0].Get();
    const auto* Posts=Raised.Batches[1].Get();
    if (!Panels || !Posts || !Panels->GetStaticMesh() || !Posts->GetStaticMesh()) return false;
    TSet<FName> PanelMaterials;
    for (int32 I=0;I<Panels->GetNumMaterials();++I)
        if (const auto* Material=Panels->GetMaterial(I)) PanelMaterials.Add(Material->GetFName());

    bool bOk=TestTrue(TEXT("The 16 original P17 panels use their own materials and no model collider"),
        Panels->GetInstanceCount()==16 && Panels->GetStaticMesh()->GetFName()==
        TEXT("Kit_CubiclePanel_1350_Kit_CubiclePanel_1350_LOD0") &&
        Panels->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
        PanelMaterials.Num()==3 && PanelMaterials.Contains(TEXT("M_Prop_FabricCubicle")) &&
        PanelMaterials.Contains(TEXT("M_Prop_PlasticBlack")) && PanelMaterials.Contains(TEXT("M_Prop_SteelPutty")));
    bOk &= TestTrue(TEXT("Ten authored 1350 posts preserve the putty finish and remain render-only"),
        Posts->GetInstanceCount()==10 && Posts->GetStaticMesh()->GetFName()==
        TEXT("Kit_PanelPost_1350_Kit_PanelPost_1350_LOD0") &&
        Posts->GetCollisionEnabled()==ECollisionEnabled::NoCollision && Posts->GetMaterial(0) &&
        Posts->GetMaterial(0)->GetFName()==TEXT("M_Prop_SteelPutty"));

    const auto ToUE=[](Office::V P){return FVector(P.z,P.x,P.y)*100.;};
    int32 ModelIndex[2]{};
    int32 BodyIndex=0;
    Layout::BuildRaised([&](Layout::Placement Part)
    {
        const int32 Batch=Part.kit==Layout::Kit::Panel135?0:1;
        FTransform Transform;
        bOk &= TestTrue(TEXT("RaisedBay installs the exact Unity pivot, heading and source model scale"),
            Raised.Batches[Batch]->GetInstanceTransform(ModelIndex[Batch]++,Transform,false) &&
            Transform.GetLocation().Equals(ToUE(Part.foot),1.e-5) &&
            Transform.GetRotation().Equals(FRotator(0.,Part.yaw,0.).Quaternion(),1.e-6) &&
            Transform.GetScale3D().Equals(FVector::OneVector));
        if (Part.bodyKind==Layout::BodyKind::None) return;
        const auto* Body=Raised.Bodies[BodyIndex++].Get();
        bOk &= TestTrue(TEXT("The rotated 60mm original prism is a 135cm blocker independent of the render model"),
            Part.bodyKind==Layout::BodyKind::SourcePrism && Body &&
            Body->GetUnscaledBoxExtent().Equals(ToUE(Part.bodySize)*.5,1.e-5) &&
            Body->GetRelativeLocation().Equals(ToUE(Part.bodyCentre),1.e-5) &&
            Body->GetForwardVector().Equals(ToUE(Part.bodyForward).GetSafeNormal(),1.e-6));
    });

    // Existing SP4 FullPlate acceptance covers the actual door, steps and ramp supports.
    // These checks start on the plateau after those entrances and sweep the added obstructions.
    const FVector2d B1[]{{19.5,13.8},{19.5,9.},{23.6,9.}};
    const FVector2d B7[]{{29.3,9.45},{28.1,9.45},{28.1,8.7},{23.6,8.7},{23.6,9.}};
    const FVector2d B9[]{{28.5,3.},{28.5,8.7},{23.6,8.7},{23.6,9.}};
    const FVector2d WestHook[]{{23.6,9.},{22.35,9.},{22.35,7.3}};
    const FVector2d EastHook[]{{23.6,9.},{23.6,11.8},{25.20,11.8}};
    const auto Blocked=[&](FVector2d From,FVector2d To,float Height)
    {
        const float Half=Height*50.f;
        const auto Point=[&](FVector2d P){return Root->GetComponentLocation()+
            FVector(P.Y*100.,P.X*100.,Layout::RaisedDeck*100.+Half+2.);};
        FHitResult Hit;
        return World->SweepSingleByChannel(Hit,Point(From),Point(To),FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Office::BodyRadius*100.f,Half));
    };
    const auto Open=[&](TConstArrayView<FVector2d> Route,float Height)
    {
        for (int32 I=1;I<Route.Num();++I)
            if (Blocked(Route[I-1],Route[I],Height)) return false;
        return true;
    };
    for (const float Height:{Office::PlayerBody,Office::RelayBody})
    {
        bOk &= TestTrue(TEXT("The three original raised entry paths still reach the 23.6m authored viewing stop"),
            Open(B1,Height) && Open(B7,Height) && Open(B9,Height));
        bOk &= TestTrue(TEXT("Both original turning entrances remain traversable with either body"),
            Open(WestHook,Height) && Open(EastHook,Height));
        bOk &= TestTrue(TEXT("The same player cannot cut straight through the original 1350mm partition"),
            Blocked({21.10,5.9},{22.,5.9},Height));
    }

    Raised.Reset(*Owner);
    bOk &= TestTrue(TEXT("Raised station release removes only its own art and colliders"),
        Owner->GetComponents().Num()==1 && !Blocked({21.10,5.9},{22.,5.9},Office::PlayerBody));
    return bOk;
}

#endif
