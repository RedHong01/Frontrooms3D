#include "FrontRoomsRunLightLeavesBody.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace Leaves = frontrooms::migration::run_recede::light_leaves;
namespace Body = Leaves::body;

namespace FrontRoomsRunLightLeavesBody
{
    namespace
    {
        const TCHAR* Finishes[]={
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockLower.M_RunB_BlockLower"),
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_RunB_BlockUpper.M_RunB_BlockUpper")
        };

        FTransform Native(const Body::Block& Shape, const Body::Pose& Pose)
        {
            const auto& P=Pose.center;
            const auto& Q=Pose.rotation;
            return FTransform(FQuat(Q.z,Q.x,Q.y,Q.w).GetNormalized(),FVector(P.z,P.x,P.y)*100.,
                FVector(Body::Depth,Shape.width,Shape.height));
        }
    }

    bool FState::Build(AActor& Owner,USceneComponent& Root)
    {
        if (!Keys.IsEmpty()) return Panels[0].IsValid() && Panels[1].IsValid();
        auto* Cube=FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        if (!Cube) return false;
        for (int32 Group=0;Group<2;++Group)
        {
            auto* Finish=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,Finishes[Group]));
            if (!Finish) return false;
            auto* Panel=NewObject<UInstancedStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Panel);
            Panel->SetupAttachment(&Root);
            Panel->SetMobility(EComponentMobility::Movable);
            Panel->SetStaticMesh(Cube);
            Panel->SetMaterial(0,Finish);
            Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Panel->SetCanEverAffectNavigation(false);
            Panel->SetCastShadow(false);
            Panel->SetAffectDistanceFieldLighting(false);
            Panel->SetVisibility(false);
            Panel->ComponentTags.Add(TEXT("SP7LightLeavesLetGo"));
            Panels[Group]=Panel;
        }
        Keys.Reserve(static_cast<int32>(std::size(Body::Blocks)));
        for (const auto& Shape : Body::Blocks)
        {
            const int32 Group=Shape.y<1.2f?0:1;
            Keys.Add({Group,Poses[Group].Add(Native(Shape,{{Shape.x,Shape.y,27.f},{}}))});
        }
        for (int32 Group=0;Group<2;++Group)
        {
            auto& Panel=*Panels[Group].Get();
            Panel.AddInstances(Poses[Group],false,false,false);
            Panel.RegisterComponent();
        }
        Reset(27.f);
        return true;
    }

    void FState::Reset(float Line)
    {
        Cloud.Reset(Line);
        for (const auto& Weak : Panels)
            if (auto* Panel=Weak.Get()) Panel->SetVisibility(false);
    }

    bool FState::Begin(float Time,float Rest,float Final,bool bBreath,bool bHaul)
    {
        if (Keys.IsEmpty() || Cloud.Visible()) return false;
        const float Travel=Time+Leaves::TellTime;
        const float TravelEnd=Travel+Leaves::TravelTime(Final-Rest,bBreath);
        const float Brake=TravelEnd-(bBreath?Leaves::BreathEase:Leaves::RampDown);
        Cloud.Start(Time,Travel,bHaul?-1.f:Brake,bHaul?-1.f:TravelEnd+Leaves::SeatTime);
        return true;
    }

    void FState::HaulBrake(float Time,float Line,float PreviousSeat,float Final)
    {
        if (Cloud.Visible() && Line>PreviousSeat+.01f && Final-Line<1.2f) Cloud.Brake(Time);
    }

    void FState::HaulDone(float Time)
    {
        Cloud.HaulDone(Time);
    }

    bool FState::Tick(float Time,float Line,bool bReduce)
    {
        const bool bWasVisible=Cloud.Visible();
        Cloud.Advance(Time,Line,bReduce);
        const bool bVisible=Cloud.Visible();
        if (bVisible)
            for (int32 Index=0;Index<Keys.Num();++Index)
            {
                const auto& Key=Keys[Index];
                const auto& Shape=Body::Blocks[Index];
                Poses[Key.Group][Key.Index]=Native(Shape,Cloud.Sample(Shape,Time));
            }
        for (int32 Group=0;Group<2;++Group)
            if (auto* Panel=Panels[Group].Get())
            {
                if (bVisible)
                    Panel->BatchUpdateInstancesTransforms(0,Poses[Group],false,true,false);
                if (Panel->GetVisibleFlag()!=bVisible) Panel->SetVisibility(bVisible);
            }
        return bWasVisible!=bVisible;
    }

    int32 FState::GetBlockCount() const
    {
        int32 Count=0;
        for (const auto& Weak : Panels)
            if (const auto* Panel=Weak.Get()) Count+=Panel->GetInstanceCount();
        return Count;
    }

    TOptional<FTransform> FState::GetPose(int32 Index) const
    {
        if (!Keys.IsValidIndex(Index)) return {};
        const auto& Key=Keys[Index];
        const auto* Panel=Panels[Key.Group].Get();
        FTransform Out;
        return Panel && Panel->GetInstanceTransform(Key.Index,Out) ? TOptional<FTransform>(Out) : TOptional<FTransform>();
    }
}
