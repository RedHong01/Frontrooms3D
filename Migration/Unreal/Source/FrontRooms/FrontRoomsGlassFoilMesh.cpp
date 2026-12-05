#include "FrontRoomsGlassFoilMesh.h"

namespace
{
    constexpr float Width = .009525f;
    constexpr float Margin = .0254f;
    constexpr float SlabCentre = 1.175f;
    constexpr float HalfBlockLength = .016f;

    struct FTapeRect
    {
        float Left, Bottom, Right, Top;
    };

    using FPolygon = TArray<FFrontRoomsGlassVertex, TInlineAllocator<8>>;

    FFrontRoomsGlassVertex AtFraction(const FFrontRoomsGlassVertex& A, const FFrontRoomsGlassVertex& B, float T)
    {
        FFrontRoomsGlassVertex V = A;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            V.Position[Axis] = FMath::Lerp(A.Position[Axis], B.Position[Axis], T);
            V.Normal[Axis] = FMath::Lerp(A.Normal[Axis], B.Normal[Axis], T);
        }
        for (int32 Axis = 0; Axis < 2; ++Axis)
            V.RestUV[Axis] = FMath::Lerp(A.RestUV[Axis], B.RestUV[Axis], T);
        return V;
    }

    void Clip(FPolygon& Polygon, int32 Axis, float Edge, bool bKeepHigh)
    {
        FPolygon Out;
        if (Polygon.IsEmpty()) return;
        const auto Distance = [Axis, Edge, bKeepHigh](const FFrontRoomsGlassVertex& V)
        {
            return bKeepHigh ? V.RestUV[Axis] - Edge : Edge - V.RestUV[Axis];
        };
        auto Prev = Polygon.Last();
        float S0 = Distance(Prev);
        for (const auto& P : Polygon)
        {
            const float S1 = Distance(P);
            const bool bIn0 = S0 >= 0.f, bIn1 = S1 >= 0.f;
            if (bIn0 != bIn1) Out.Add(AtFraction(Prev, P, S0 / (S0 - S1)));
            if (bIn1) Out.Add(P);
            Prev = P;
            S0 = S1;
        }
        Polygon = MoveTemp(Out);
    }

    void MakeLites(TArray<FTapeRect, TInlineAllocator<12>>& Rects, float HalfWidth, float Bottom, float Head,
        float BlockSide, float Contact)
    {
        const float Outer = HalfWidth - Margin;
        const float Hi = Head - Margin - SlabCentre;
        const float Lo = Bottom + Margin - SlabCentre;
        const float BlockY = Contact - SlabCentre;
        Rects.Add({-Outer + Width, Lo, Outer - Width, Lo + Width});
        Rects.Add({-Outer + Width, Hi - Width, Outer - Width, Hi});
        for (const float Side : {-1.f, 1.f})
        {
            const float X0 = Side > 0.f ? Outer - Width : -Outer;
            const float X1 = X0 + Width;
            if (Side != BlockSide)
            {
                Rects.Add({X0, Lo, X1, Hi});
                continue;
            }
            Rects.Add({X0, Lo, X1, BlockY - HalfBlockLength});
            Rects.Add({X0, BlockY + HalfBlockLength, X1, Hi});
        }
    }

    void Emit(FFrontRoomsGlassMeshData& Mesh, FPolygon& Polygon)
    {
        if (Polygon.Num() < 3 || Mesh.Vertices.Num() + Polygon.Num() > MAX_uint16) return;
        float AreaTwice = 0.f;
        for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
            AreaTwice += Polygon[J].RestUV[0] * Polygon[I].RestUV[1] - Polygon[I].RestUV[0] * Polygon[J].RestUV[1];
        if (FMath::Abs(AreaTwice) < 1.e-10f) return;
        const uint16 Start = Mesh.Vertices.Num();
        for (auto& P : Polygon)
        {
            for (int32 Axis = 0; Axis < 3; ++Axis) P.Position[Axis] += P.Normal[Axis] * .00008f;
            P.GlassKey[3] = 4.f;
            Mesh.Vertices.Add(P);
        }
        for (uint16 I = 1; I + 1 < Polygon.Num(); ++I)
        {
            Mesh.Indices.Add(Start);
            Mesh.Indices.Add(Start + I);
            Mesh.Indices.Add(Start + I + 1);
        }
    }
}

void AddFrontRoomsGlassFoil(FFrontRoomsGlassMeshData& Mesh, const FFrontRoomsGlassFoilLayout& Layout)
{
    TArray<FTapeRect, TInlineAllocator<12>> Tape;
    if (Layout.bTwoLites)
    {
        MakeLites(Tape, .6385f, .4365f, 1.160f, Layout.BlockSide, 1.088f);
        MakeLites(Tape, .6385f, 1.1955f, 1.9385f, Layout.BlockSide, 1.262f);
    }
    else MakeLites(Tape, .6835f, .3665f, 1.9835f, Layout.BlockSide, 1.125f);
    const int32 FromPane = Mesh.Indices.Num();
    for (int32 I = 0; I + 2 < FromPane; I += 3)
    {
        const auto A = Mesh.Vertices[Mesh.Indices[I]];
        if (A.GlassKey[3] != 0.f || A.Normal[2] * Layout.PaneFace < .85f) continue;
        const auto B = Mesh.Vertices[Mesh.Indices[I + 1]];
        const auto C = Mesh.Vertices[Mesh.Indices[I + 2]];
        const float X0 = FMath::Min3(A.RestUV[0], B.RestUV[0], C.RestUV[0]);
        const float X1 = FMath::Max3(A.RestUV[0], B.RestUV[0], C.RestUV[0]);
        const float Y0 = FMath::Min3(A.RestUV[1], B.RestUV[1], C.RestUV[1]);
        const float Y1 = FMath::Max3(A.RestUV[1], B.RestUV[1], C.RestUV[1]);
        for (const auto& Rect : Tape)
        {
            if (Rect.Left > X1 || Rect.Right < X0 || Rect.Bottom > Y1 || Rect.Top < Y0) continue;
            FPolygon Polygon{A, B, C};
            Clip(Polygon, 0, Rect.Left, true);
            Clip(Polygon, 0, Rect.Right, false);
            Clip(Polygon, 1, Rect.Bottom, true);
            Clip(Polygon, 1, Rect.Top, false);
            Emit(Mesh, Polygon);
        }
    }
}
