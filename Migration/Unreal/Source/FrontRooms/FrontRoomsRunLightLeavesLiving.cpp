#include "FrontRoomsRunLightLeavesLiving.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace Leaves = frontrooms::migration::run_recede::light_leaves;
namespace Living = Leaves::living;

namespace FrontRoomsRunLightLeavesLiving
{
    namespace
    {
        constexpr TCHAR LowerPath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockLower_LivingHead.M_RunB_BlockLower_LivingHead");
        constexpr TCHAR UpperPath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockUpper_LivingHead.M_RunB_BlockUpper_LivingHead");
        constexpr TCHAR CorePath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockCore_LivingHead.M_RunB_BlockCore_LivingHead");

        FVector Position(Leaves::Point Point)
        {
            return FVector(Point.z,Point.x,Point.y)*100.;
        }

        void Populate(UDynamicMeshComponent& Component,const Living::BrickMesh& Art,UMaterialInterface& Face,UMaterialInterface& Core)
        {
            using namespace UE::Geometry;
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto& Attributes=*Mesh.Attributes();
            Attributes.EnableMaterialID();
            auto& UVs=*Attributes.PrimaryUV();
            auto& Normals=*Attributes.PrimaryNormals();
            int32 Vertices[24],Texels[24],Directions[24];
            for (int32 Index=0;Index<24;++Index)
            {
                const auto& V=Art.vertices[Index];
                Vertices[Index]=Mesh.AppendVertex(Position({V.x,V.y,V.z}));
                Texels[Index]=UVs.AppendElement(FVector2f(V.u,1.f-V.v));
                Directions[Index]=Normals.AppendElement(FVector3f(V.nz,V.nx,V.ny));
            }
            for (int32 Start=0;Start<36;Start+=3)
            {
                // Source triangle normal is geometric cross product; DynamicMesh winds the front the other way.
                const int32 A=Art.indices[Start],B=Art.indices[Start+2],C=Art.indices[Start+1];
                const int32 Id=Mesh.AppendTriangle(Vertices[A],Vertices[B],Vertices[C]);
                UVs.SetTriangle(Id,{Texels[A],Texels[B],Texels[C]});
                Normals.SetTriangle(Id,{Directions[A],Directions[B],Directions[C]});
                Attributes.GetMaterialID()->SetScalarValue(Id,Start<Living::BrickMesh::PaintIndices ? 0 : 1);
            }
            Component.SetMesh(MoveTemp(Mesh));
            Component.ConfigureMaterialSet({&Face,&Core});
            Component.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        }
    }

    bool FState::Build(AActor& Owner,USceneComponent& Root)
    {
        if (!Blocks.IsEmpty()) return true;
        if (bBuildFailed) return false;
        auto* Lower=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,LowerPath));
        auto* Upper=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,UpperPath));
        auto* Core=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,CorePath));
        if (!Lower || !Upper || !Core)
        {
            UE_LOG(LogTemp,Error,TEXT("SP7 needs baked Living Head paint and raw concrete materials. Run -RunLightLeavesLivingHeadOnly."));
            bBuildFailed=true;
            return false;
        }
        for (int32 Index=0;Index<static_cast<int32>(std::size(Living::Meshes));++Index)
        {
            auto* Block=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Block);
            Block->SetupAttachment(&Root);
            Block->SetMobility(EComponentMobility::Movable);
            Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Block->SetCanEverAffectNavigation(false);
            Block->SetCastShadow(true);
            Block->SetVisibility(false);
            Block->ComponentTags.Add(TEXT("SP7LightLeavesLivingHead"));
            const auto& Brick=Living::Geometry[Index];
            Block->SetRelativeLocation(Position({Brick.x,Brick.y,27.f}));
            Populate(*Block,Living::Meshes[Index],Brick.y<1.2f ? *Lower : *Upper,*Core);
            Block->RegisterComponent();
            Blocks.Add(Block);
        }
        return true;
    }

    bool FState::Begin(AActor& Owner,USceneComponent& Root,float Time,float Distance,bool bReduced)
    {
        if (bReduced || !Build(Owner,Root)) return false;
        const float Travel=Time+Leaves::TellTime;
        const float TravelEnd=Travel+Leaves::TravelTime(Distance,false);
        Head.Tell(Time,Travel,TravelEnd-Leaves::RampDown,TravelEnd+Leaves::SeatTime,false);
        return true;
    }

    bool FState::Tick(float Now,float Delta,float Line,float Acceleration,bool bReduced)
    {
        const bool bWasVisible=Head.Visible();
        Head.Advance(Now,Delta,Line,Acceleration,bReduced);
        if (!bWasVisible && !Head.Visible()) return false;
        for (int32 Index=0;Index<Blocks.Num();++Index)
            if (auto* Block=Blocks[Index].Get())
            {
                if (Head.Visible())
                {
                    const auto Pose=Head.Sample(Index,Now);
                    const auto& Q=Pose.rotation;
                    Block->SetRelativeLocationAndRotation(Position(Pose.center),FQuat(Q.z,Q.x,Q.y,Q.w).GetNormalized());
                }
                if (Block->GetVisibleFlag()!=Head.Visible()) Block->SetVisibility(Head.Visible());
            }
        return bWasVisible!=Head.Visible();
    }

    void FState::Calm(float Now)
    {
        Head.Calm(Now);
    }

    void FState::Reset()
    {
        Head.Hide();
        for (const auto& Weak : Blocks)
            if (auto* Block=Weak.Get()) Block->SetVisibility(false);
    }
}
