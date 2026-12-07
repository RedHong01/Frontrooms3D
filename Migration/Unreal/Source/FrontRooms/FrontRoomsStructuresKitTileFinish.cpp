#include "FrontRoomsStructuresKitTileFinish.h"

#include "FrontRoomsSurfaceBinding.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresKitTileFinish
{
    namespace
    {
        using UE::Geometry::FDynamicMesh3;
        using UE::Geometry::FIndex3i;

        struct FSourceVertex { float X,Y,Z,Nx,Ny,Nz,U,V; };

#include "FrontRoomsStructuresKitTileFinishSource.inl"

        constexpr TCHAR CovePath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_Cove.M_Prop_PoolTile_Cove");
        constexpr TCHAR TrimPath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StructTrim.M_Prop_StructTrim");
        constexpr TCHAR GutterPath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PoolTile_Gutter.M_Prop_PoolTile_Gutter");
        constexpr TCHAR DrainPath[]=TEXT("/Game/FrontRooms/UnityImported/Props/Kit_FloorDrain/Kit_FloorDrain_Kit_FloorDrain_LOD0.Kit_FloorDrain_Kit_FloorDrain_LOD0");

        FVector Cm(float X,float Y,float Z) { return FVector(Z,X,Y)*100.; }

        template<class T>
        T& Part(AActor& Actor,USceneComponent& Root,FName Tag)
        {
            auto* Component=NewObject<T>(&Actor,NAME_None,RF_Transient);
            Actor.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            Component->SetMobility(EComponentMobility::Static);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->ComponentTags.Add(Tag);
            return *Component;
        }

        bool Draw(AActor& Actor,USceneComponent& Root,UMaterialInterface& Finish,FName Tag,
            TConstArrayView<FSourceVertex> Vertices,TConstArrayView<uint16> Indices)
        {
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto& Normals=*Mesh.Attributes()->PrimaryNormals();
            auto& UV=*Mesh.Attributes()->PrimaryUV();
            for (const auto& P:Vertices)
            {
                Mesh.AppendVertex(Cm(P.X,P.Y,P.Z));
                Normals.AppendElement(FVector3f(P.Nz,P.Nx,P.Ny));
                // Native SurfaceBinding restores the Unity V coordinate for these metre-UV materials.
                UV.AppendElement(FVector2f(P.U,1.f-P.V));
            }
            for (int32 I=0;I<Indices.Num();I+=3)
            {
                // Unreal's front face has the opposite winding to the original profile sweeps.
                const FIndex3i Corners(Indices[I],Indices[I+2],Indices[I+1]);
                const int32 Triangle=Mesh.AppendTriangle(Corners);
                if (Triangle<0) return false;
                Normals.SetTriangle(Triangle,Corners);
                UV.SetTriangle(Triangle,Corners);
            }

            auto& DrawMesh=Part<UDynamicMeshComponent>(Actor,Root,Tag);
            DrawMesh.SetMaterial(0,&Finish);
            DrawMesh.SetMesh(MoveTemp(Mesh));
            DrawMesh.RegisterComponent();
            return true;
        }
    }

    bool FState::Build(UWorld& World)
    {
        Reset();
        auto* Cove=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,CovePath));
        auto* Trim=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,TrimPath));
        auto* Gutter=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,GutterPath));
        auto* Drain=FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,DrainPath));
        if (!Cove || !Trim || !Gutter || !Drain) return false;

        FActorSpawnParameters Params;
        Params.ObjectFlags|=RF_Transient;
        auto* Actor=World.SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if (!Actor) return false;
        Owner=Actor;
        auto* Root=NewObject<USceneComponent>(Actor,TEXT("KitRowTileFinish"),RF_Transient);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->SetMobility(EComponentMobility::Static);
        Root->RegisterComponent();

        if (!Draw(*Actor,*Root,*Cove,TEXT("KitRowDeckCove"),CoveVertices,CoveIndices) ||
            !Draw(*Actor,*Root,*Trim,TEXT("KitRowDeckEJ171"),EJ171Vertices,EJ171Indices) ||
            !Draw(*Actor,*Root,*Gutter,TEXT("KitRowRollOut"),RollOutVertices,RollOutIndices) ||
            !Draw(*Actor,*Root,*Gutter,TEXT("KitRowRimFlow"),RimFlowVertices,RimFlowIndices) ||
            !Draw(*Actor,*Root,*Gutter,TEXT("KitRowRecessed"),RecessedVertices,RecessedIndices))
        {
            Reset();
            return false;
        }
        auto& Fitting=Part<UStaticMeshComponent>(*Actor,*Root,TEXT("KitRowDeckDrain"));
        Fitting.SetStaticMesh(Drain);
        Fitting.SetRelativeLocation(Cm(DrainSourceAt[0],DrainSourceAt[1],DrainSourceAt[2]));
        // The real kit is 140 mm wide, below the source kit's 300 mm shadow cutoff.
        Fitting.SetCastShadow(false);
        Fitting.RegisterComponent();

        UE_LOG(LogTemp,Display,TEXT("KIT mounted the original tile cove, EJ171 joints, three gutter assemblies and deck drain."));
        return true;
    }

    void FState::Reset()
    {
        if (auto* Actor=Owner.Get()) Actor->Destroy();
        Owner.Reset();
    }
}
