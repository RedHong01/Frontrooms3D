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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP4PitCubicles,"FrontRooms.Structures.SP4.PitCubicles",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP4PitCubicles::RunTest(const FString&)
{
    namespace Pit=frontrooms::structures::sp4::pit_cubicles;
    namespace Office=frontrooms::structures::sp4;
    if (!GEngine) return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An Unreal physics world mounts the original pit stations"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("A native SP4 district owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocationAndRotation(FVector(2400.,-1200.,50.),FRotator(0.,17.,0.));

    FrontRoomsStructuresSP4PitCubicles::FParts Art;
    if (!FrontRoomsStructuresSP4PitCubicles::Build(*Owner,*Root,Art))
    {
        AddError(Art.Error);
        return false;
    }
    if (!TestTrue(TEXT("Eleven real art groups and 44 independent original panel colliders are mounted"),
        Art.Batches.Num()==11 && Art.Bodies.Num()==44)) return false;
    const auto ToUE=[](Office::V P) { return FVector(P.z,P.x,P.y)*100.; };
    constexpr int32 SourceCounts[]={4,8,8,4,8,4,8,13,13,13,13};
    bool bOk=true;
    for (int32 Index=0;Index<Art.Batches.Num();++Index)
    {
        const auto* Draw=Art.Batches[Index].Get();
        if (!Draw || !Draw->GetStaticMesh()) return false;
        const FString Kit(UTF8_TO_TCHAR(Pit::Assets[Index].kit));
        const FString Name=Pit::Assets[Index].lod0?Kit+TEXT("_")+Kit+TEXT("_LOD0"):Kit;
        TSet<FName> Slots;
        for (int32 Slot=0;Slot<Draw->GetNumMaterials();++Slot)
            if (const auto* Surface=Draw->GetMaterial(Slot)) Slots.Add(Surface->GetFName());
        bOk &= TestTrue(FString::Printf(TEXT("%s preserves its actual imported mesh and original opaque slots"),*Kit),
            Draw->GetStaticMesh()->GetName()==Name && Draw->CastShadow && Draw->GetAttachParent()==Root &&
            Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
            Slots.Contains(TEXT("M_Prop_SteelPutty")) && (Index>=7 ? Slots.Num()==1 :
            Slots.Num()==3 && Slots.Contains(TEXT("M_Prop_PlasticBlack")) && Slots.Contains(TEXT("M_Prop_FabricCubicle"))));
        bOk &= TestEqual(TEXT("All source instances are accounted for"),Draw->GetInstanceCount(),SourceCounts[Index]);
    }

    int32 BodyIndex=0;
    int32 Instances[11]{};
    Pit::Build([&](const Pit::Placement& Placement)
    {
        const int32 Asset=static_cast<int32>(Placement.kit);
        auto* Draw=Art.Batches[Asset].Get();
        FTransform Pose;
        bOk &= TestTrue(TEXT("Exact source pivot, unit scale and 0/90 degree row orientation"),
            Draw && Draw->GetInstanceTransform(Instances[Asset]++,Pose,false) &&
            Pose.GetLocation().Equals(ToUE(Placement.foot),1.e-5) &&
            Pose.GetRotation().Equals(FRotator(0.,Placement.yaw,0.).Quaternion(),1.e-6) &&
            Pose.GetScale3D().Equals(FVector::OneVector));
        if (Placement.bodyKind==Pit::BodyKind::None) return;
        const auto* Authored=Art.Bodies[BodyIndex++].Get();
        bOk &= TestTrue(TEXT("Each original prism or sidecar collider keeps its own source thickness, length and height"),
            Authored && Authored->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
            Authored->GetRelativeLocation().Equals(ToUE(Placement.bodyCentre),1.e-5) &&
            Authored->GetUnscaledBoxExtent().Equals(ToUE(Placement.bodySize)*.5,1.e-5) &&
            Authored->GetForwardVector().Equals(Root->GetComponentTransform().TransformVectorNoScale(ToUE(Placement.bodyForward)).GetSafeNormal(),1.e-6));
    });

    // The normal SP4 route already provides stairs. These points start just beyond the
    // accepted west and south run toes and finish through each box's outer T-cap opening.
    const FVector2d WestRun[]{{5.75,13.8},{5.75,8.15},{10.05,8.15}};
    const FVector2d SouthRun[]{{16.8,5.75},{16.8,8.15},{10.05,8.15}};
    const FVector2d SouthWest[]{{10.05,8.15},{8.87,8.15},{8.87,6.92},{8.30,6.78}};
    const FVector2d SouthEast[]{{10.05,8.15},{11.24,8.15},{11.24,6.92},{11.85,6.78}};
    const FVector2d NorthWest[]{{10.05,8.15},{8.87,8.15},{8.87,9.38},{8.30,9.52}};
    const FVector2d NorthEast[]{{10.05,8.15},{11.24,8.15},{11.24,9.38},{11.85,9.52}};
    const FVector2d SourcePitStopPath[]{{4.6,8.15},{10.05,8.15}};
    const auto IsBlocked=[&](FVector2d A,FVector2d B,float BodyHeight)
    {
        const float Half=BodyHeight*50.f;
        const auto WorldPoint=[&](FVector2d P)
        {
            return Root->GetComponentTransform().TransformPosition(FVector(P.Y*100.,P.X*100.,Pit::Floor*100.+Half+2.));
        };
        FHitResult Hit;
        return World->SweepSingleByChannel(Hit,WorldPoint(A),WorldPoint(B),FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Office::BodyRadius*100.f,Half));
    };
    const auto IsOpen=[&](TConstArrayView<FVector2d> Route,float BodyHeight)
    {
        for (int32 I=1;I<Route.Num();++I)
            if (IsBlocked(Route[I-1],Route[I],BodyHeight)) return false;
        return true;
    };
    for (const float Height:{Office::PlayerBody,Office::RelayBody})
    {
        bOk &= TestTrue(TEXT("Original west and south run exits reach the central aisle with either original body"),
            IsOpen(WestRun,Height) && IsOpen(SouthRun,Height) && IsOpen(SourcePitStopPath,Height));
        bOk &= TestTrue(TEXT("Each T-cap opening permits real collision sweeps from the original main aisle"),
            IsOpen(SouthWest,Height) && IsOpen(SouthEast,Height) && IsOpen(NorthWest,Height) && IsOpen(NorthEast,Height));
        bOk &= TestTrue(TEXT("A direct shortcut through the 1.35m source division blocks both bodies"),
            IsBlocked({7.30,5.50},{8.15,5.50},Height));
    }

    const int32 Count=Owner->GetComponents().Num();
    bOk &= TestTrue(TEXT("The same full district never mounts a duplicate set"),
        FrontRoomsStructuresSP4PitCubicles::Build(*Owner,*Root,Art) && Owner->GetComponents().Num()==Count);
    Art.Reset(*Owner);
    bOk &= TestTrue(TEXT("Unloading the workstations leaves only the district root and releases their original blockade"),
        Owner->GetComponents().Num()==1 && Art.Batches.IsEmpty() && Art.Bodies.IsEmpty() &&
        !IsBlocked({7.30,5.50},{8.15,5.50},Office::PlayerBody));
    return bOk;
}

#endif
