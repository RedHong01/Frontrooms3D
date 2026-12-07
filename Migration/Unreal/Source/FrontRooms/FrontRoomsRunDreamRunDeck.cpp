#include "FrontRoomsRunDreamRunDeck.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "UDynamicMesh.h"

namespace FrontRoomsRunDreamRun
{
    namespace
    {
        using UE::Geometry::FDynamicMesh3;
        using UE::Geometry::FIndex3i;

        FVector Translate(const std::array<float,3>& Point)
        {
            return 100. * FVector(Point[2],Point[0],Point[1]);
        }
        FVector3f SurfaceNormal(const std::array<float,3>& Point)
        {
            return FVector3f(Point[2],Point[0],Point[1]);
        }
        FVector2f MeshUV(const std::array<float,2>& Uv)
        {
            return FVector2f(Uv[0],1.f-Uv[1]);
        }

        FDynamicMesh3 DrawMesh(const Source::Pallets& Pallets)
        {
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto& Attributes=*Mesh.Attributes();
            Attributes.EnableMaterialID();
            Attributes.EnableTangents();
            auto& Normals=*Attributes.PrimaryNormals();
            auto& UV=*Attributes.PrimaryUV();
            auto& Tangents=*Attributes.PrimaryTangents();
            auto& Bitangents=*Attributes.PrimaryBiTangents();
            const FVector3f Across(0.f,1.f,0.f);
            for (const auto& Vertex : Pallets.Vertices())
            {
                const FVector3f Normal=SurfaceNormal(Vertex.normal);
                Mesh.AppendVertex(Translate(Vertex.point));
                Normals.AppendElement(Normal);
                UV.AppendElement(MeshUV(Vertex.uv));
                Tangents.AppendElement(Across);
                Bitangents.AppendElement(-FVector3f::CrossProduct(Normal,Across));
            }
            for (const auto& Quad : Pallets.Quads())
            {
                const int32 Base=static_cast<int32>(Quad.first);
                for (const FIndex3i Triangle : {FIndex3i(Base,Base+2,Base+1),FIndex3i(Base,Base+3,Base+2)})
                {
                    const int32 Id=Mesh.AppendTriangle(Triangle);
                    check(Id>=0);
                    Attributes.GetMaterialID()->SetValue(Id,static_cast<int32>(Quad.material));
                    Normals.SetTriangle(Id,Triangle);
                    UV.SetTriangle(Id,Triangle);
                    Tangents.SetTriangle(Id,Triangle);
                    Bitangents.SetTriangle(Id,Triangle);
                }
            }
            return Mesh;
        }
    }

    bool FDeck::Build(USceneComponent& Corridor, TConstArrayView<UMaterialInterface*> Finishes)
    {
        AActor* Owner=Corridor.GetOwner();
        if (!Owner || !Corridor.IsRegistered() || Finishes.Num()!=4 || Finishes.Contains(nullptr)) return false;

        Reset();
        Pallets.Build(Source::AuthoredBands,Source::SiteX,Source::SiteZ);
        Pallets.Update(Source::Cycle{},0.f,false);

        auto* Visible=NewObject<UDynamicMeshComponent>(Owner,MakeUniqueObjectName(Owner,UDynamicMeshComponent::StaticClass(),TEXT("DreamRunPallets")),RF_Transient);
        Owner->AddInstanceComponent(Visible);
        Visible->SetupAttachment(&Corridor);
        Visible->SetMobility(EComponentMobility::Movable);
        Visible->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Visible->SetCastShadow(false);
        Visible->SetTangentsType(EDynamicMeshComponentTangentsMode::ExternallyProvided);
        Visible->SetMesh(DrawMesh(Pallets));
        for (int32 I=0; I<Finishes.Num(); ++I) Visible->SetMaterial(I,Finishes[I]);
        Visible->RegisterComponent();

        auto* Floor=NewObject<UBoxComponent>(Owner,MakeUniqueObjectName(Owner,UBoxComponent::StaticClass(),TEXT("DreamRunRisingFloor")),RF_Transient);
        Owner->AddInstanceComponent(Floor);
        Floor->SetupAttachment(&Corridor);
        Floor->SetMobility(EComponentMobility::Movable);
        Floor->InitBoxExtent({50.*(Source::Far-Source::Near),50.*(Source::AuthoredBands[4].east-Source::AuthoredBands[0].west),1.});
        Floor->SetRelativeLocation({50.*(Source::Far+Source::Near),50.*(Source::AuthoredBands[4].east+Source::AuthoredBands[0].west),-1.});
        Floor->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
        Floor->SetCanEverAffectNavigation(false);
        Floor->RegisterComponent();

        Draw=Visible;
        Top=Floor;
        return true;
    }

    void FDeck::Update(const Source::Cycle& Cycle, float Clock, bool bReduced, bool bForce)
    {
        auto* Visible=Draw.Get();
        auto* Floor=Top.Get();
        if (!Visible || !Floor) return;
        const auto State=Cycle.State();
        if (bForce || bLastReduced!=bReduced || LastState!=State || State!=Source::Belt::Locked)
        {
            Pallets.Update(Cycle,Clock,bReduced);
            FDynamicMesh3& Mesh=Visible->GetDynamicMesh()->GetMeshRef();
            auto& UV=*Mesh.Attributes()->PrimaryUV();
            int32 Index=0;
            for (const auto& Vertex : Pallets.Vertices())
            {
                Mesh.SetVertex(Index,Translate(Vertex.point),false);
                UV.SetElement(Index,MeshUV(Vertex.uv));
                ++Index;
            }
            Visible->FastNotifyPositionsUpdated(false,false,true);
            LastState=State;
            bLastReduced=bReduced;
        }
        const float Lift=Cycle.ColliderLift(Clock)+Cycle.BaseHeight();
        if (Lift!=LastLift)
        {
            auto At=Floor->GetRelativeLocation();
            At.Z=100.*Lift-1.;
            Floor->SetRelativeLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
            LastLift=Lift;
        }
    }

    void FDeck::Reset()
    {
        for (UActorComponent* Piece : {static_cast<UActorComponent*>(Draw.Get()),static_cast<UActorComponent*>(Top.Get())})
        {
            if (!Piece) continue;
            if (auto* Owner=Piece->GetOwner()) Owner->RemoveInstanceComponent(Piece);
            Piece->DestroyComponent();
        }
        Draw.Reset();
        Top.Reset();
        LastLift=-1.f;
        bLastReduced=false;
        LastState=Source::Belt::Locked;
    }

    const UDynamicMeshComponent* FDeck::GetPallets() const { return Draw.Get(); }
    const UBoxComponent* FDeck::GetCollision() const { return Top.Get(); }
}
