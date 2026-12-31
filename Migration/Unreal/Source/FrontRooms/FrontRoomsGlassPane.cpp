#include "FrontRoomsGlassPane.h"

#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

namespace FrontRoomsGlassPane
{
    using UE::Geometry::FDynamicMesh3;
    using UE::Geometry::FIndex3i;

    namespace
    {
        struct FPane
        {
            TArray<int32, TInlineAllocator<12>> Triangles;
            FVector Normal = FVector::ZeroVector;
            double Largest = 0.;
        };

        // The faces of one pane are separate quads that meet in the same corners. Two panes never share one.
        TArray<FPane> Collect(const FDynamicMesh3& Mesh, int32 GlassSlot)
        {
            const auto* Slots = Mesh.Attributes()->GetMaterialID();
            TArray<int32> Glass, Parent;
            TMap<FIntVector, int32> Corners;
            const auto Root = [&Parent](int32 Id)
            {
                while (Parent[Id] != Id) Id = Parent[Id] = Parent[Parent[Id]];
                return Id;
            };
            for (const int32 Triangle : Mesh.TriangleIndicesItr())
            {
                if (Slots->GetValue(Triangle) != GlassSlot) continue;
                const int32 Id = Glass.Add(Triangle);
                Parent.Add(Id);
                const FIndex3i Vertices = Mesh.GetTriangle(Triangle);
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const FVector At = Mesh.GetVertex(Vertices[Corner]) * 50.;
                    const FIntVector Key(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y), FMath::RoundToInt32(At.Z));
                    if (const int32* Known = Corners.Find(Key)) Parent[Root(Id)] = Root(*Known);
                    else Corners.Add(Key, Id);
                }
            }

            TArray<FPane> Panes;
            TMap<int32, int32> ByRoot;
            for (int32 Id = 0; Id < Glass.Num(); ++Id)
            {
                const int32 Base = Root(Id);
                const int32* Known = ByRoot.Find(Base);
                const int32 Index = Known ? *Known : ByRoot.Add(Base, Panes.AddDefaulted());
                FPane& Pane = Panes[Index];
                Pane.Triangles.Add(Glass[Id]);
                const FIndex3i Vertices = Mesh.GetTriangle(Glass[Id]);
                const FVector A = Mesh.GetVertex(Vertices.A);
                const FVector Cross = FVector::CrossProduct(Mesh.GetVertex(Vertices.B) - A, Mesh.GetVertex(Vertices.C) - A);
                if (Cross.Size() <= Pane.Largest) continue;
                Pane.Largest = Cross.Size();
                Pane.Normal = Cross / Pane.Largest;
            }
            return Panes;
        }
    }

    void Frame(FDynamicMesh3& Mesh, int32 GlassSlot, double FloorBelowPane)
    {
        if (!Mesh.HasAttributes() || !Mesh.Attributes()->HasMaterialID()) return;
        const TArray<FPane> Panes = Collect(Mesh, GlassSlot);
        if (Panes.IsEmpty()) return;
        auto& Attributes = *Mesh.Attributes();
        if (Attributes.NumUVLayers() < 4) Attributes.SetNumUVLayers(4);

        struct FCorner { double U, V, N; };
        for (const FPane& Pane : Panes)
        {
            // The same directions the shader takes from the drawn face: v up the pane, u along it towards the positive axis.
            const FVector Up = FMath::Abs(Pane.Normal.Z) < .95 ? FVector::UpVector : FVector::ForwardVector;
            const FVector V = (Up - Pane.Normal * (Up | Pane.Normal)).GetSafeNormal();
            FVector U = FVector::CrossProduct(V, Pane.Normal);
            if ((FMath::Abs(U.X) > FMath::Abs(U.Y) ? U.X : U.Y) < 0.) U = -U;

            TArray<FCorner, TInlineAllocator<36>> Corners;
            FBox Bounds(ForceInit);
            for (const int32 Triangle : Pane.Triangles)
            {
                const FIndex3i Vertices = Mesh.GetTriangle(Triangle);
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const FVector At = Mesh.GetVertex(Vertices[Corner]);
                    Corners.Add({At | U, At | V, At | Pane.Normal});
                    Bounds += FVector(Corners.Last().U, Corners.Last().V, Corners.Last().N);
                }
            }
            const FVector Size = Bounds.GetSize(), Middle = Bounds.GetCenter();
            const bool bGuard = Size.Z > .9 && Size.Z < 1.5;
            const FVector Centre = U * Middle.X + V * Middle.Y + Pane.Normal * Middle.Z;
            const FVector Cell(FMath::FloorToDouble(Centre.Y / 10.), FMath::FloorToDouble(Centre.Z / 10.), FMath::FloorToDouble(Centre.X / 10.));
            const FVector2f Keys(static_cast<float>(FMath::Fmod(Cell.X + Cell.Y * 57. + Cell.Z * 113., 4096.)),
                static_cast<float>(FMath::Fmod(Cell.X * 7. + Cell.Y * 3. + Cell.Z * 29., 4096.)));

            int32 Read = 0;
            for (const int32 Triangle : Pane.Triangles)
            {
                const bool bSheet = FMath::Abs(FVector(Mesh.GetTriNormal(Triangle)) | Pane.Normal) > .5;
                FIndex3i Elements[4];
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const FCorner& At = Corners[Read++];
                    // A stair guard is a raked parallelogram: measure up from its own foot at this end.
                    double Foot = At.V, Head = At.V;
                    for (const FCorner& Other : Corners)
                        if (FMath::Abs(Other.U - At.U) < .2)
                        {
                            Foot = FMath::Min(Foot, Other.V);
                            Head = FMath::Max(Head, Other.V);
                        }
                    const double Half = (Head - Foot) * .5;
                    const FVector2f Values[] = {
                        FVector2f(static_cast<float>(Size.X * .005), static_cast<float>(Half * .01)),
                        FVector2f(static_cast<float>((At.U - Middle.X) * .01), static_cast<float>((At.V - Foot - Half) * .01)),
                        Keys,
                        FVector2f(static_cast<float>((Half + FloorBelowPane) * .01), FaceCode(bSheet ? EFace::Sheet : EFace::Edge, true, bGuard))};
                    for (int32 Layer = 0; Layer < 4; ++Layer)
                        Elements[Layer][Corner] = Attributes.GetUVLayer(Layer)->AppendElement(Values[Layer]);
                }
                for (int32 Layer = 0; Layer < 4; ++Layer) Attributes.GetUVLayer(Layer)->SetTriangle(Triangle, Elements[Layer]);
            }
        }
    }
}
