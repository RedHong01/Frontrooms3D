#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "StaticMeshAttributes.h"

namespace FrontRoomsShellMeshAsset
{
    /** A thin strip along a wall from its cross-sections. Marks are the second texture coordinate of their points, in cm. */
    class FLoft
    {
    public:
        FLoft(TConstArrayView<double> InMarks) : Marks(InMarks), Across(InMarks.Num()), Attributes(Mesh)
        {
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(2);
            Group = Mesh.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Surface0");
        }

        /** One cross-section: its points from the wall outwards, the foot of the wall there and which way is out. */
        struct FStation { TArray<FVector> Points; double Along = 0., Bent = 0.; FVector Out, Foot; };

        /** Joins the stations. bCaps closes both cut ends. */
        void Join(const TArray<FStation>& Stations, bool bCaps)
        {
            const auto Normal = [&](int32 S, int32 P)
            {
                const auto& Points = Stations[S].Points;
                const FVector Down = Points[FMath::Min(P + 1, Across - 1)] - Points[FMath::Max(P - 1, 0)];
                const FVector Run = Stations[FMath::Min(S + 1, Stations.Num() - 1)].Points[P] - Stations[FMath::Max(S - 1, 0)].Points[P];
                const FVector N = FVector::CrossProduct(Down, Run).GetSafeNormal();
                const FVector Guess = P == 0 ? FVector::UpVector : Stations[S].Out + FVector::UpVector * .2;
                return (N | Guess) < 0. ? -N : N;
            };
            const auto Corner = [&](int32 S, int32 P)
            {
                return Add(Stations[S].Points[P], Normal(S, P), FVector2D(Stations[S].Along, Marks[P]), Stations[S].Bent);
            };
            for (int32 S = 0; S + 1 < Stations.Num(); ++S)
                for (int32 P = 0; P + 1 < Across; ++P)
                {
                    const FVertexInstanceID Ids[] = {Corner(S, P), Corner(S + 1, P), Corner(S + 1, P + 1), Corner(S, P + 1)};
                    Triangle(Ids[0], Ids[1], Ids[2], Normal(S, P));
                    Triangle(Ids[0], Ids[2], Ids[3], Normal(S, P));
                }
            if (!bCaps) return;
            for (const bool bLast : {false, true})
            {
                const auto& Station = bLast ? Stations.Last() : Stations[0];
                const FVector Side = (bLast ? 1. : -1.) * (Stations.Last().Points[5] - Stations[0].Points[5]).GetSafeNormal();
                const FVector Foot = Station.Points.Last() - Station.Out * (Station.Points.Last() - Station.Foot).Dot(Station.Out);
                TArray<FVertexInstanceID> Ring;
                for (int32 P = 0; P < Across; ++P) Ring.Add(Add(Station.Points[P], Side, FVector2D(Station.Along, Marks[P]), 0.));
                const FVertexInstanceID Heel = Add(Foot, Side, FVector2D(Station.Along, 0.), 0.);
                for (int32 P = 0; P + 1 < Across; ++P) Triangle(Heel, Ring[P], Ring[P + 1], Side);
            }
        }

        FMeshDescription Mesh;

    private:
        FVertexInstanceID Add(const FVector& Position, const FVector& Normal, const FVector2D& UV, double Bent)
        {
            const FVertexID Vertex = Mesh.CreateVertex();
            Attributes.GetVertexPositions()[Vertex] = FVector3f(Position);
            const FVertexInstanceID Id = Mesh.CreateVertexInstance(Vertex);
            Attributes.GetVertexInstanceNormals()[Id] = FVector3f(Normal);
            const FVector Axis = FMath::Abs(Normal.Z) > .9 ? FVector::ForwardVector : FVector::UpVector;
            Attributes.GetVertexInstanceTangents()[Id] = FVector3f(FVector::CrossProduct(Axis, Normal).GetSafeNormal());
            Attributes.GetVertexInstanceBinormalSigns()[Id] = 1.f;
            Attributes.GetVertexInstanceUVs().Set(Id, 0, FVector2f(UV * .01));
            Attributes.GetVertexInstanceUVs().Set(Id, 1, FVector2f(Bent, 0.f));
            return Id;
        }

        void Triangle(FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C, const FVector& Facing)
        {
            const auto At = [&](FVertexInstanceID Id) { return FVector(Attributes.GetVertexPositions()[Mesh.GetVertexInstanceVertex(Id)]); };
            const FVector Front = FVector::CrossProduct(At(C) - At(A), At(B) - At(A));     // Unreal's front
            if (Front.SizeSquared() < 1.e-12) return;
            const FVertexInstanceID Ids[] = {A, (Front | Facing) < 0. ? C : B, (Front | Facing) < 0. ? B : C};
            Mesh.CreateTriangle(Group, Ids);
        }

        TConstArrayView<double> Marks;
        const int32 Across;
        FStaticMeshAttributes Attributes;
        FPolygonGroupID Group;
    };
}
#endif
