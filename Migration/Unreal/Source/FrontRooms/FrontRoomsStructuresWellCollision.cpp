#include "FrontRoomsStructuresWellCollision.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/CollisionProfile.h"
#include "../../../UnrealCore/FrontRoomsStructuresWellCore.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellEdges.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellF0.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellGallery.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellPlates.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellSpiral.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellUpperDetails.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellWallSolids.hpp"
#include "GameFramework/Actor.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresWellCollision
{
namespace
{
    namespace Well = frontrooms::migration::structures_well;
    namespace Spiral = Well::spiral;
    namespace Upper = Well::upper;

    FVector Centimetres(Well::Point Point)
    {
        return FVector(Point.north, Point.east, Point.up) * 100.;
    }

    class FBuilder
    {
    public:
        FBuilder(AActor& InOwner, USceneComponent& InRoot, FParts& InParts)
            : Owner(InOwner), Root(InRoot), Parts(InParts) {}

        void Box(Well::Point Min, Well::Point Max)
        {
            const FVector A = Centimetres(Min), B = Centimetres(Max);
            Add((A+B)*.5, (B-A)*.5, FQuat::Identity);
        }

        void operator()(Well::Element E)
        {
            if (E.surface != Well::Surface::Lamp)
                Box({E.minEast,E.low,E.minNorth}, {E.maxEast,E.high,E.maxNorth});
        }

        void operator()(const Well::Wall& W)
        {
            Well::EmitWallSolids(W,[&](const Well::WallSolid& Solid){Box(Solid.min,Solid.max);});
        }

        void operator()(const Well::PlateWall& W)
        {
            Well::EmitWallSolids(W,[&](const Well::WallSolid& Solid){Box(Solid.min,Solid.max);});
        }

        void operator()(const Well::PlateGuard& G)
        {
            const bool bHalfWall=G.style==Well::GuardStyle::HalfWall;
            const float HalfThickness=bHalfWall?.08f:.03f;
            const float Top=G.floor+Well::CoreGuardHeight-(bHalfWall?.04f:0.f);
            if (G.axis==0) Box({G.at-HalfThickness,G.floor,G.from},{G.at+HalfThickness,Top,G.to});
            else Box({G.from,G.floor,G.at-HalfThickness},{G.to,Top,G.at+HalfThickness});
        }

        void operator()(const Well::PlateStepRun& S)
        {
            constexpr float Tread=.3f, Course=.15f;
            const int32 Count=FMath::Max(1,FMath::RoundToInt((S.high-S.low)/Course));
            const float Rise=(S.high-S.low)/Count;
            const float Foot=S.at-S.upSign*((Count-1)*Tread);
            if (S.axis==0)
                Flight({Foot,S.low,S.centre},S.upSign*FVector::RightVector,S.width,Count,Rise,Tread);
            else
                Flight({S.centre,S.low,Foot},S.upSign*FVector::ForwardVector,S.width,Count,Rise,Tread);
        }

        void operator()(const Well::Flight& F)
        {
            Flight(F.foot,FVector(F.northSign,0.,0.),F.width,F.risers,F.rise,F.tread);
        }

        void Flight(Well::Point Foot, FVector Direction, float Width, int32 Risers, float Rise, float Tread)
        {
            const FVector Origin=Centimetres(Foot);
            const FVector Start=Origin-Direction*(Tread*100.);
            const FVector End=Origin+Direction*((Risers-1)*Tread*100.)+FVector::UpVector*(Risers*Rise*100.);
            const FVector Along=End-Start;
            const FVector Forward=Along.GetSafeNormal();
            const FVector Side=FVector::CrossProduct(FVector::UpVector,Direction);
            const FVector Normal = FVector::CrossProduct(Forward,Side).GetSafeNormal();
            const FQuat Rotation = FRotationMatrix::MakeFromXZ(Forward,Normal).ToQuat();
            Add((Start+End)*.5-Normal*15., FVector(Along.Length()*.5,Width*50.,15.), Rotation);
            ++Parts.Flights;
        }

        void operator()(const Well::Landing& L)
        {
            Box({L.x0,L.top-Well::CoreSlabThickness,L.z0},{L.x1,L.top,L.z1});
        }

        void operator()(const Well::Scissor& S)
        {
            Box({S.east-S.thickness*.5f,S.bottom,S.fromNorth},{S.east+S.thickness*.5f,S.top,S.toNorth});
        }

        void operator()(const Well::Guard& G)
        {
            Box({G.fromEast,G.bottom,G.north-.025f},{G.toEast,G.bottom+Well::CoreGuardHeight,G.north+.025f});
        }

        void operator()(const Well::f0::Block& P)
        {
            const FQuat Rotation=P.axis==0?FQuat::Identity:FVector::RightVector.Rotation().Quaternion();
            if (Add(Centimetres(P.centre),Centimetres(P.localSize)*.5,Rotation)) ++Parts.HallBoxes;
        }

        void operator()(const Well::f0::ExitStairs& P)
        {
            Flight(P.foot,Centimetres(P.direction).GetSafeNormal(),P.width,P.risers,P.rise,P.tread);
        }

        void AddPoolGallery()
        {
            Well::gallery::EmitGallery([&](const auto& Piece)
            {
                using Source=std::decay_t<decltype(Piece)>;
                if constexpr (std::is_same_v<Source,Well::gallery::TileBlock>)
                    Box(Piece.lo,Piece.hi);
                else
                    HorizontalSpan(Piece.start,Piece.end,Piece.floor,Piece.floor+Piece.height,Piece.width);
            });
        }

        void AddUpperDetails()
        {
            const auto Visit=[&](const auto& Part)
            {
                using Source = std::decay_t<decltype(Part)>;
                if constexpr (std::is_same_v<Source,Upper::Block>)
                {
                    if (Part.solid) Box(Part.lo,Part.hi);
                }
                else if constexpr (std::is_same_v<Source,Upper::GlassPavers>)
                {
                    Box({Part.x0,Part.base,Part.z0},{Part.x1,Part.top,Part.z1});
                }
                else if constexpr (std::is_same_v<Source,Upper::Prism>)
                {
                    if (Part.solid) HorizontalSpan(Part.start,Part.end,Part.low,Part.high,Part.width);
                }
                else if constexpr (std::is_same_v<Source,Upper::Guard>)
                {
                    HorizontalSpan(Part.start,Part.end,Part.floor,Part.floor+Part.height,
                        Part.style==Well::GuardStyle::Glass?.06f:.05f);
                }
            };
            Upper::EmitServiceDetails(Visit);
            Upper::EmitOfficeDetails(Visit);
            Upper::EmitTopDetails(Visit);
            Upper::EmitRimBands(Visit);
        }

        void HorizontalSpan(Well::Point Start, Well::Point End, float Bottom, float Top, float Width)
        {
            const FVector A=Centimetres(Start), B=Centimetres(End);
            const FVector Delta=B-A;
            const double Length=Delta.Length();
            if (Length <= UE_SMALL_NUMBER) return;
            FVector Centre=(A+B)*.5;
            Centre.Z=(Bottom+Top)*50.;
            Add(Centre,FVector(Length*.5,Width*50.,(Top-Bottom)*50.),Delta.Rotation().Quaternion());
        }

        void AddSpiral()
        {
            UE::Geometry::FDynamicMesh3 Walk;
            Spiral::EmitDrySpiral([&](const auto& Piece)
            {
                using Record = std::decay_t<decltype(Piece)>;
                if constexpr (std::is_same_v<Record,Spiral::Quad>)
                {
                    const int32 A=Walk.AppendVertex(Centimetres(Piece.points[0]));
                    const int32 B=Walk.AppendVertex(Centimetres(Piece.points[1]));
                    const int32 C=Walk.AppendVertex(Centimetres(Piece.points[2]));
                    const int32 D=Walk.AppendVertex(Centimetres(Piece.points[3]));
                    Walk.AppendTriangle(A,C,B);
                    Walk.AppendTriangle(A,D,C);
                }
                else if constexpr (std::is_same_v<Record,Spiral::Barrier>)
                {
                    Add(Centimetres(Piece.centre),Centimetres(Piece.size)*.5,
                        Centimetres(Piece.forward).Rotation().Quaternion());
                    ++Parts.SpiralRibbonBoxes;
                }
                else if constexpr (std::is_same_v<Record,Spiral::Blocker>)
                {
                    const FVector Min=Centimetres(Piece.min), Max=Centimetres(Piece.max);
                    Parts.SpiralRelayBlockers.Add(Add((Min+Max)*.5,(Max-Min)*.5,FQuat::Identity,false));
                }
            });

            Parts.SpiralWalkTriangles=Walk.TriangleCount();
            auto* Contact=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Contact);
            Contact->SetupAttachment(&Root);
            Contact->SetHiddenInGame(true);
            Contact->SetVisibility(false);
            Contact->SetCanEverAffectNavigation(false);
            Contact->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Contact->RegisterComponent();
            Contact->SetComplexAsSimpleCollisionEnabled(true,false);
            Contact->SetMesh(MoveTemp(Walk));
            Contact->UpdateCollision(false);
            Contact->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Parts.SpiralWalk=Contact;
        }

    private:
        UBoxComponent* Add(FVector Centre, FVector Half, const FQuat& Rotation, bool bEnabled=true)
        {
            if (Half.GetMin() <= 0.) return nullptr;
            auto* Component=NewObject<UBoxComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCanEverAffectNavigation(false);
            Component->SetRelativeTransform(FTransform(Rotation,Centre));
            Component->InitBoxExtent(Half);
            if (!bEnabled) Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->RegisterComponent();
            Parts.Colliders.Add(Component);
            return Component;
        }

        AActor& Owner;
        USceneComponent& Root;
        FParts& Parts;
    };
}

void FParts::SetRelayBody(bool bEnabled)
{
    for (const auto& Weak : SpiralRelayBlockers)
        if (UBoxComponent* Gate=Weak.Get())
            Gate->SetCollisionEnabled(bEnabled?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
}

void Build(AActor& Owner, USceneComponent& Root, FParts& Out)
{
    FBuilder Builder(Owner,Root,Out);
    for (const auto& Storey : Well::Storeys)
    {
        Well::EmitPlate(Storey.plate,Builder);
        Well::EmitPlateEdges(Storey,Builder);
    }
    Well::EmitCore(Builder);
    Builder.AddSpiral();

    Well::f0::EmitHall(Builder);

    Builder.AddPoolGallery();
    Builder.AddUpperDetails();
}
}
