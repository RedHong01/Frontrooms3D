#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsLumenShell.h"

#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Materials/Material.h"
#include "MeshCardBuild.h"
#include "Misc/AutomationTest.h"

namespace
{
    using UE::Geometry::FDynamicMesh3;
    using UE::Geometry::FIndex3i;

    void AddQuad(FDynamicMesh3& Mesh, const FVector (&P)[4], const FVector& Normal, int32 Slot)
    {
        auto& Attributes = *Mesh.Attributes();
        const bool bTurn = FVector::DotProduct(FVector::CrossProduct(P[1] - P[0], P[2] - P[0]), Normal) < 0.;
        int32 V[4], N[4], T[4];
        for (int32 I = 0; I < 4; ++I)
        {
            V[I] = Mesh.AppendVertex(P[I]);
            N[I] = Attributes.PrimaryNormals()->AppendElement(FVector3f(Normal));
            T[I] = Attributes.PrimaryUV()->AppendElement(FVector2f(P[I].X + P[I].Z, P[I].Y));
        }
        for (int32 I = 1; I < 3; ++I)
        {
            const int32 B = bTurn ? I : I + 1, C = bTurn ? I + 1 : I;
            const int32 Triangle = Mesh.AppendTriangle(V[0], V[B], V[C]);
            Attributes.PrimaryNormals()->SetTriangle(Triangle, FIndex3i(N[0], N[B], N[C]));
            Attributes.PrimaryUV()->SetTriangle(Triangle, FIndex3i(T[0], T[B], T[C]));
            Attributes.GetMaterialID()->SetValue(Triangle, Slot);
        }
    }

    // Axes names the sides that show: 1 for the two that face along X, 2 for Y, 4 for Z.
    void AddBox(FDynamicMesh3& Mesh, const FVector& Low, const FVector& High, int32 Axes, int32 Slot = 0)
    {
        for (int32 Axis = 0; Axis < 3; ++Axis)
            for (const bool bHigh : {false, true})
            {
                if (!(Axes >> Axis & 1)) continue;
                const int32 U = (Axis + 1) % 3, V = (Axis + 2) % 3;
                FVector P[4], Normal = FVector::ZeroVector;
                Normal[Axis] = bHigh ? 1. : -1.;
                for (int32 I = 0; I < 4; ++I)
                {
                    P[I][Axis] = bHigh ? High[Axis] : Low[Axis];
                    P[I][U] = I == 1 || I == 2 ? High[U] : Low[U];
                    P[I][V] = I >= 2 ? High[V] : Low[V];
                }
                AddQuad(Mesh, P, Normal, Slot);
            }
    }

    /** Rooms of 6 m with 16 cm walls, floors and lids of 3 m tiles, a column in each room and a pane of glass. */
    FDynamicMesh3 Rooms(int32 Columns, int32 Rows)
    {
        FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        Mesh.Attributes()->EnableMaterialID();
        for (double X = 0.; X < Columns * 600.; X += 300.)
            for (double Y = 0.; Y < Rows * 600.; Y += 300.)
            {
                AddBox(Mesh, {X, Y, -5.}, {X + 300., Y + 300., 0.}, 4);
                AddBox(Mesh, {X, Y, 290.}, {X + 300., Y + 300., 306.}, 4);
            }
        for (int32 I = 0; I <= Columns; ++I)
            for (int32 J = 0; J <= Rows; ++J)
            {
                const double X = I * 600., Y = J * 600.;
                if (J < Rows) AddBox(Mesh, {X - 8., Y, 0.}, {X + 8., Y + 600., 290.}, 1);
                if (I < Columns) AddBox(Mesh, {X, Y - 8., 0.}, {X + 600., Y + 8., 290.}, 2);
                if (I < Columns && J < Rows) AddBox(Mesh, {X + 285., Y + 285., 0.}, {X + 315., Y + 315., 290.}, 3);
            }
        AddBox(Mesh, {100., 300., 0.}, {101., 500., 200.}, 7, 1);
        return Mesh;
    }

    TArray<FString> Describe(const FDynamicMesh3& Mesh)
    {
        TArray<FString> Out;
        const auto& Attributes = *Mesh.Attributes();
        for (const int32 Triangle : Mesh.TriangleIndicesItr())
        {
            FString Text = FString::FromInt(Attributes.GetMaterialID()->GetValue(Triangle));
            const FIndex3i V = Mesh.GetTriangle(Triangle), N = Attributes.PrimaryNormals()->GetTriangle(Triangle), T = Attributes.PrimaryUV()->GetTriangle(Triangle);
            for (int32 I = 0; I < 3; ++I)
                Text += TEXT(" ") + Mesh.GetVertex(V[I]).ToString() + Attributes.PrimaryNormals()->GetElement(N[I]).ToString() +
                    Attributes.PrimaryUV()->GetElement(T[I]).ToString();
            Out.Add(MoveTemp(Text));
        }
        return Out;
    }

    /** Asks what the renderer asks: is the first surface that a card meets at this point the surface itself? */
    bool IsOnCard(const FDynamicMesh3& Mesh, const FMeshCardsBuildData& Data, const FVector& Point, const FVector& Normal)
    {
        for (const auto& Card : Data.CardBuildData)
        {
            const FVector3f Towards = Card.OBB.AxisZ;
            if (Towards.Dot(FVector3f(Normal)) < .5f) continue;
            const FVector3f At = Card.OBB.TransformLocalToCard(FVector3f(Point));
            const FVector3f Room = Card.OBB.Extent - At.GetAbs();
            if (Room.X < -.1f || Room.Y < -.1f || Room.Z < 0.f) continue;
            const FVector Start(Card.OBB.TransformCardToLocal(FVector3f(At.X, At.Y, Card.OBB.Extent.Z)));
            double Nearest = UE_DOUBLE_BIG_NUMBER;
            for (const int32 Triangle : Mesh.TriangleIndicesItr())
            {
                FVector A, B, C, Hit, HitNormal;
                Mesh.GetTriVertices(Triangle, A, B, C);
                if (Mesh.GetTriNormal(Triangle).Dot(FVector(Towards)) <= 0.) continue;
                if (FMath::SegmentTriangleIntersection(Start, Start - FVector(Towards) * (2. * Card.OBB.Extent.Z), A, B, C, Hit, HitNormal))
                    Nearest = FMath::Min(Nearest, FVector::Dist(Start, Hit));
            }
            if (Nearest > FVector::Dist(Start, Point) - 40.) return true;
        }
        return false;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLumenShellTest, "FrontRooms.Lumen.Shell",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLumenShellTest::RunTest(const FString&)
{
    auto* Solid = UMaterial::GetDefaultMaterial(MD_Surface);
    auto* Glass = NewObject<UMaterial>();
    Glass->BlendMode = BLEND_Translucent;
    const TArray<UMaterialInterface*> Materials{Solid, Glass};

    const FDynamicMesh3 Shell = Rooms(9, 4);
    TArray<FString> Before = Describe(Shell), After;
    auto Pieces = FrontRoomsLumenShell::Cut(Shell, Materials);
    int32 Uncached = 0, Points = 0, Dark = 0;
    double Area = 0., Unseen = 0.;
    for (const auto& Piece : Pieces)
    {
        After.Append(Describe(Piece.Mesh));
        if (!Piece.Cards)
        {
            ++Uncached;
            TestEqual(TEXT("Only the pane stays off the cards"), Piece.Mesh.TriangleCount(), 12);
            continue;
        }
        Area += Piece.Area;
        Unseen += Piece.Unseen;
        const auto& Cards = Piece.Cards->CardBuildData;
        TestTrue(TEXT("Lumen looks at no more than 32 cards"), Cards.Num() > 0 && Cards.Num() <= 32);
        const FVector Size(Piece.Mesh.GetBounds().Diagonal());
        TestTrue(TEXT("A piece is small enough for sharp cards"), Size.X < 3000. && Size.Y < 3000.);
        for (const int32 Triangle : Piece.Mesh.TriangleIndicesItr())
        {
            const FVector Normal = Piece.Mesh.GetTriNormal(Triangle);
            FVector A, B, C;
            Piece.Mesh.GetTriVertices(Triangle, A, B, C);
            // One point for every square metre, spread evenly: the same place on every wall would always be the one behind the column.
            for (int32 Left = FMath::RoundToInt32(Piece.Mesh.GetTriArea(Triangle) / 10000.); Left > 0; --Left)
            {
                ++Points;
                double U = FMath::Frac(Points * .7548776662), V = FMath::Frac(Points * .5698402910);
                if (U + V > 1.) { U = 1. - U; V = 1. - V; }
                Dark += !IsOnCard(Piece.Mesh, *Piece.Cards, A + (B - A) * U + (C - A) * V, Normal);
            }
        }
    }
    Before.Sort();
    After.Sort();
    TestTrue(TEXT("The pieces hold every triangle of the shell once, with the same corners, normals, UVs and material"), Before == After);
    TestEqual(TEXT("Glass follows as one last piece"), Uncached, 1);
    TestTrue(TEXT("The glass piece comes last"), Pieces.Num() > 1 && !Pieces.Last().Cards);
    TestTrue(TEXT("Hardly any surface hides from its card"), Area > 0. && Unseen < .01 * Area);
    TestTrue(*FString::Printf(TEXT("A ray finds the light of the wall it hits (%d of %d missed)"), Dark, Points), Points > 100 && Dark * 100 <= Points);

    const auto Again = FrontRoomsLumenShell::Cut(Shell, Materials);
    bool bSame = Again.Num() == Pieces.Num();
    for (int32 I = 0; bSame && I < Pieces.Num(); ++I)
        bSame = Describe(Again[I].Mesh) == Describe(Pieces[I].Mesh) &&
            (!Pieces[I].Cards || Again[I].Cards->CardBuildData.Num() == Pieces[I].Cards->CardBuildData.Num());
    TestTrue(TEXT("The same shell is always cut the same way"), bSame);

    auto* Component = NewObject<UFrontRoomsShellComponent>();
    FrontRoomsLumenShell::FillWhole(*Component, MoveTemp(Pieces[0].Mesh), Materials);
    TestTrue(TEXT("A part draws from cached commands and keeps its shadow pages"),
        Component->GetMeshDrawPath() == EDynamicMeshDrawPath::StaticDraw &&
        Component->ShadowCacheInvalidationBehavior == EShadowCacheInvalidationBehavior::Rigid);
    TestTrue(TEXT("A part that stays whole has no more than 32 cards"),
        Component->Cards && Component->Cards->CardBuildData.Num() > 0 && Component->Cards->CardBuildData.Num() <= 32);

    // The pane once more, now as the wire of a cage: rays pass it, and only it.
    auto* Wire = NewObject<UMaterial>(GetTransientPackage(), TEXT("M_LumenShellTest_WireMesh"));
    Wire->BlendMode = BLEND_Masked;
    const TArray<UMaterialInterface*> Caged{Solid, Wire};
    const auto Cage = FrontRoomsLumenShell::Cut(Shell, Caged);
    int32 Wires = 0;
    for (const auto& Piece : Cage) Wires += Piece.bWire;
    TestTrue(TEXT("Wire mesh is a piece of its own that rays do not take for a board"),
        Wires == 1 && Cage.Last().bWire && !Cage.Last().Cards && Cage.Last().Mesh.TriangleCount() == 12);
    auto* Stencil = NewObject<UMaterial>(GetTransientPackage(), TEXT("M_LumenShellTest_Stencil"));
    Stencil->BlendMode = BLEND_Masked;
    TestTrue(TEXT("Only wire mesh is let through, not every finish with a cut-out"),
        FrontRoomsLumenShell::IsWire(Wire) && !FrontRoomsLumenShell::IsWire(Stencil) && !FrontRoomsLumenShell::IsWire(Solid) &&
        !FrontRoomsLumenShell::IsWire(Glass) && !FrontRoomsLumenShell::IsWire(nullptr));
    return true;
}

#endif
