#include "FrontRoomsRunRemoteCircuit.h"
#include "FrontRoomsRunD9.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "PhysicsEngine/BodySetup.h"

namespace FrontRoomsRunRemoteCircuit
{
    namespace
    {
        namespace Run = frontrooms::migration::run_rooms;
        namespace Source = Run::remote_circuit;

        FVector Direction(Run::AlarmPoint P) { return FVector(P.z,P.x,P.y); }

        UStaticMesh* LoadOriginal(const TCHAR* Kit)
        {
            const FString Object = FString::Printf(TEXT("%s_%s_LOD0"),Kit,Kit);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),Kit,*Object,*Object);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn | LOAD_Quiet));
        }

        UStaticMesh* MakeBend(AActor& Owner, UMaterialInterface& Aluminium)
        {
            FMeshDescription Description;
            FStaticMeshAttributes Attributes(Description);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            const FName Slot(TEXT("Prop_Aluminium"));
            const FPolygonGroupID Group = Description.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
            TStaticArray<FVertexInstanceID,Source::bendVertices> Corners;

            for (int32 Row = 0; Row <= Source::axialSegments; ++Row)
                for (int32 Across = 0; Across <= Source::tubeSegments; ++Across)
                {
                    const auto SourceVertex = Source::BendPoint(Row,Across);
                    const FVertexID Vertex = Description.CreateVertex();
                    const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
                    Corners[Row*(Source::tubeSegments+1)+Across] = Instance;
                    Attributes.GetVertexPositions()[Vertex] = FVector3f(Direction(SourceVertex.position)*100.);
                    Attributes.GetVertexInstanceNormals()[Instance] = FVector3f(Direction(SourceVertex.normal));
                    Attributes.GetVertexInstanceTangents()[Instance] = FVector3f(Direction(SourceVertex.tangent));
                    Attributes.GetVertexInstanceBinormalSigns()[Instance] = 1.f;
                    Attributes.GetVertexInstanceUVs().Set(Instance,0,FVector2f(SourceVertex.u,1.f-SourceVertex.v));
                }

            for (int32 Row = 0; Row < Source::axialSegments; ++Row)
                for (int32 Across = 0; Across < Source::tubeSegments; ++Across)
                {
                    const auto Indices = Source::BendQuad(Row,Across);
                    const FVertexInstanceID First[] = {Corners[Indices[0]],Corners[Indices[2]],Corners[Indices[1]]};
                    const FVertexInstanceID Second[] = {Corners[Indices[3]],Corners[Indices[5]],Corners[Indices[4]]};
                    Description.CreateTriangle(Group,First);
                    Description.CreateTriangle(Group,Second);
                }

            auto* Mesh = NewObject<UStaticMesh>(&Owner,NAME_None,RF_Transient);
            Mesh->GetStaticMaterials().Emplace(&Aluminium,Slot);
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh,{&Description});
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild = true;
            Params.bCommitMeshDescription = false;
            Params.bMarkPackageDirty = false;
            if (!Mesh->BuildFromMeshDescriptions({&Description},Params)) return nullptr;
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
            return Mesh;
        }
    }

    bool Mount(AActor& Owner, USceneComponent& Parent, const Run::PlainRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        const auto Plan = Source::Plan({Frame.cells});
        if (Plan.empty()) return false;
        auto* Tile = LoadOriginal(TEXT("Kit_ConduitEMT"));
        auto* Strap = LoadOriginal(TEXT("Kit_ConduitStrap"));
        auto* Aluminium = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_Aluminium.M_Prop_Aluminium"),nullptr,LOAD_NoWarn | LOAD_Quiet));
        auto* Bend = Aluminium ? MakeBend(Owner,*Aluminium) : nullptr;
        if (!Tile || !Strap || !Bend) return false;

        const FQuat RoomRotation = FVector(Frame.axis.y,Frame.axis.x,0.).Rotation().Quaternion();
        const TCHAR* Tags[] = {TileTag,StrapTag,BendTag};
        UStaticMesh* Meshes[] = {Tile,Strap,Bend};
        for (const auto& Part : Plan)
        {
            const auto Index = static_cast<int32>(Part.kind);
            auto* Component = NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Parent);
            Component->SetMobility(EComponentMobility::Movable);
            const FQuat Rotation = FRotationMatrix::MakeFromXZ(Direction(Part.forward),Direction(Part.up)).ToQuat();
            Component->SetRelativeLocationAndRotation(Direction(Frame.ToMap(Part.origin))*100.,RoomRotation*Rotation);
            Component->SetRelativeScale3D(FVector(1.,1.,Part.lengthScale));
            Component->SetStaticMesh(Meshes[Index]);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(false);
            Component->SetAffectDistanceFieldLighting(false);
            Component->ComponentTags.Add(Tags[Index]);
            FrontRoomsRunD9::Mark(*Component,frontrooms::migration::run_d9::Receiver::High);
            Component->RegisterComponent();
            Parts.Add(Component);
        }
        return true;
    }
}
