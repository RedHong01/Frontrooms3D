#include "FrontRoomsOfficePortal.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTransitionProfile.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UDynamicMesh.h"

namespace FrontRoomsOfficePortal
{
    using FrontRoomsOfficeWallBase::FOpenCorner;
    using FrontRoomsTransitionProfile::FProfile;
    using FrontRoomsTransitionProfile::FStrip;
    using FrontRoomsTransitionProfile::Rounded;
    using frontrooms::migration::ZoneTheme;

    namespace
    {
        constexpr double Cell = frontrooms::migration::MapConstants::CellSizeMeters;
        constexpr double WallHalf = .08;
        constexpr double PortalJamb = .12;
        constexpr double HalfDepth = .10;
        constexpr double HeaderDrop = .35;
        constexpr double Bead = .006;
        constexpr double GalvFlange = .030;
        constexpr double GalvProud = .0035;
        constexpr double SpotOff = .0016;

        FProfile Lining(double Half, double Depth)
        {
            FProfile Section;
            if (Depth > Bead) Section.Line({Depth, -Half}, {Bead, -Half}, {0., -1.});
            Section.Arc({Bead, -Half + Bead}, Bead, {0., -1.}, {-1., 0.}, 8);
            Section.Line({0., -Half + Bead}, {0., Half - Bead}, {-1., 0.});
            Section.Arc({Bead, Half - Bead}, Bead, {-1., 0.}, {0., 1.}, 8);
            if (Depth > Bead) Section.Line({Bead, Half}, {Depth, Half}, {0., 1.});
            return Section;
        }

        FProfile WallAngle()
        {
            constexpr double Size = .022, Gauge = .0015;
            const FVector2D Points[] = {
                {Size, 0.}, {Size, -Gauge}, {Gauge, -Gauge}, {Gauge, -Size}, {0., -Size}
            };
            const double Radii[] = {0., .0004, 0., .0004, 0.};
            const FVector2D Hidden[] = {{0., 0.}};
            auto Section = Rounded(Points, Radii, false, 2);
            Section.BuildCap(Hidden);
            return Section;
        }

        FProfile BinderBar()
        {
            constexpr double Half = .035 * .5;
            const FVector2D Points[] = {{0., Half}, {.0022, Half - .0012}, {.005, Half - .0065},
                {.005, -Half + .0065}, {.0022, -Half + .0012}, {0., -Half}};
            const double Radii[] = {0., .0015, .003, .003, .0015, 0.};
            auto Section = Rounded(Points, Radii, false, 4);
            Section.BuildCap();
            return Section;
        }

        FProfile GalvanisedBead()
        {
            TArray<FVector2D, TInlineAllocator<13>> Points{{-GalvFlange, 0.}, {-GalvFlange, GalvProud}, {-.008, GalvProud}};
            for (int32 I = 0; I <= 6; ++I)
            {
                const double T = UE_HALF_PI * I / 6.;
                Points.Emplace(GalvProud * FMath::Sin(T), GalvProud * FMath::Cos(T));
            }
            Points.Append({{GalvProud, -.008}, {GalvProud, -GalvFlange}, {0., -GalvFlange}});
            double Radii[13]{};
            auto Section = Rounded(Points, Radii, false, 2);
            Section.BuildCap();
            return Section;
        }

        UMaterialInterface* SourceSurface(const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
            return LoadObject<UMaterialInterface>(nullptr, *Path);
        }
    }

    int32 FBuilder::FBatch::Add(FVector Position, FVector Normal, FVector2f UV)
    {
        return Vertices.Add({Position, Normal, UV});
    }

    void FBuilder::FBatch::Triangle(int32 A, int32 B, int32 C)
    {
        const FVector Face = FVector::CrossProduct(Vertices[B].Position - Vertices[A].Position,
            Vertices[C].Position - Vertices[A].Position);
        if (Face.SizeSquared() < 1.e-16) return;
        const FVector Normal = Vertices[A].Normal + Vertices[B].Normal + Vertices[C].Normal;
        if ((Face | Normal) >= 0.) Swap(B, C);
        Triangles.Emplace(A, B, C);
    }

    void FBuilder::FBatch::Quad(FVector A, FVector B, FVector C, FVector D, FVector Normal)
    {
        const FVector Tangent = (B - A).GetSafeNormal(1.e-16);
        const FVector Bitangent = FVector::CrossProduct(Normal, Tangent);
        const auto UV = [&](FVector P) { return FVector2f(P | Tangent, P | Bitangent); };
        const int32 I = Add(A, Normal, UV(A));
        Add(B, Normal, UV(B));
        Add(C, Normal, UV(C));
        Add(D, Normal, UV(D));
        Triangle(I, I + 1, I + 2);
        Triangle(I, I + 2, I + 3);
    }

    void FBuilder::Sweep(FBatch& Batch, TConstArrayView<FVector> Path, FVector Axis, FVector Outward,
        const FProfile& Profile, bool bCap)
    {
        struct FSpan { FVector Direction, Out; double Length; };
        TArray<FSpan, TInlineAllocator<4>> Spans;
        for (int32 I = 0; I + 1 < Path.Num(); ++I)
        {
            const FVector Offset = Path[I + 1] - Path[I];
            const double Length = Offset.Size();
            Spans.Add({Offset / FMath::Max(1.e-6, Length), FVector::ZeroVector, Length});
        }
        const double Side = (FVector::CrossProduct(Axis, Spans[0].Direction) | Outward) < 0. ? -1. : 1.;
        for (auto& Span : Spans)
            Span.Out = (FVector::CrossProduct(Axis, Span.Direction) * Side).GetSafeNormal();

        const auto SectionOffset = [&](int32 Index, bool bStart, double S)
        {
            const int32 Other = Index + (bStart ? -1 : 1);
            const FVector Current = Spans[Index].Out;
            if (!Spans.IsValidIndex(Other)) return Current * S;
            const FVector Mitre = (Current + Spans[Other].Out).GetSafeNormal();
            return Mitre * (S / FMath::Max(.2, Mitre | Current));
        };

        double RunU = 0.;
        for (int32 I = 0; I < Spans.Num(); ++I)
        {
            const auto& Span = Spans[I];
            for (const FStrip& Strip : Profile.Strips)
            {
                double V = 0.;
                for (int32 J = 0; J < Strip.Num(); ++J)
                {
                    const auto& Sample = Strip[J];
                    if (J > 0) V += (Sample.Position - Strip[J - 1].Position).Size();
                    const FVector Normal = Span.Out * Sample.Normal.X + Axis * Sample.Normal.Y;
                    const FVector Across = Axis * Sample.Position.Y;
                    const FVector P = Path[I] + SectionOffset(I, true, Sample.Position.X) + Across;
                    const FVector Q = Path[I + 1] + SectionOffset(I, false, Sample.Position.X) + Across;
                    const int32 A = Batch.Add(P, Normal, FVector2f(RunU + ((P - Path[I]) | Span.Direction), V));
                    const int32 B = Batch.Add(Q, Normal, FVector2f(RunU + ((Q - Path[I]) | Span.Direction), V));
                    if (J == 0) continue;
                    Batch.Triangle(A - 2, B - 2, B);
                    Batch.Triangle(A - 2, B, A);
                }
            }
            RunU += Span.Length;
        }
        if (!bCap) return;
        const auto Cap = [&](FVector At, FVector Across, FVector Normal)
        {
            const int32 First = Batch.Vertices.Num();
            for (FVector2D P : Profile.Outline)
            {
                const FVector Position = At + Across * P.X + Axis * P.Y;
                Batch.Add(Position, Normal, FVector2f(Position | Across, Position | Axis));
            }
            for (const auto& T : Profile.CapTriangles)
                Batch.Triangle(First + T.X, First + T.Y, First + T.Z);
        };
        Cap(Path[0], Spans[0].Out, -Spans[0].Direction);
        Cap(Path.Last(), Spans.Last().Out, Spans.Last().Direction);
    }

    FVector FBuilder::Local(GridCoord Point) const
    {
        return {(Point.y - ChunkOrigin.y) * Cell, (Point.x - ChunkOrigin.x) * Cell, 0.};
    }

    void FBuilder::AddEdge(GridCoord A, bool bNorth, float HeightMetres, bool bRenovated, const FTopology& Topology,
        FrontRoomsOfficeWallBase::FBuilder& WallBase)
    {
        const GridCoord B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
        if (Topology.Special(A) || Topology.Special(B) || Topology.Theme(A) == Topology.Theme(B)
            || (Topology.Theme(A) != ZoneTheme::Office && Topology.Theme(B) != ZoneTheme::Office)) return;
        static const bool bBareRenovated = FParse::Param(FCommandLine::Get(), TEXT("transitionBareOpen"));
        if (bRenovated && bBareRenovated) return;

        const GridCoord Last{A.x + 1, A.y + 1};
        const FOpenCorner Left = WallBase.DescribeOpenCorner(B, Topology);
        const FOpenCorner Right = WallBase.DescribeOpenCorner(Last, Topology);
        const auto Back = [bNorth](const FOpenCorner& Corner)
        {
            return Corner.bJamb ? WallHalf : (bNorth ? Corner.HalfX : Corner.HalfZ);
        };
        const double StartU = Back(Left);
        const double EndU = Cell - Back(Right);
        const double LeftFace = StartU + (Left.bJamb ? PortalJamb : 0.);
        const double RightFace = EndU - (Right.bJamb ? PortalJamb : 0.);
        const double Top = HeightMetres;
        const double Soffit = Top - HeaderDrop;
        const FVector At = Local(B);
        const FVector Along = bNorth ? FVector::RightVector : FVector::ForwardVector;
        const FVector Across = bNorth ? FVector::ForwardVector : FVector::RightVector;
        const auto P = [&](double U, double Z, double W)
        {
            return At + Along * U + Across * W + FVector::UpVector * Z;
        };

        FBatch& Wall = Batch(bRenovated ? ESurface::Primer : ESurface::OfficeWall);
        TArray<FVector, TInlineAllocator<4>> Reveal;
        if (Left.bJamb) Reveal.Add(P(LeftFace, 0., 0.));
        Reveal.Add(P(LeftFace, Soffit, 0.));
        Reveal.Add(P(RightFace, Soffit, 0.));
        if (Right.bJamb) Reveal.Add(P(RightFace, 0., 0.));
        // The source Lining projects with its upper normal facing down when the initial segment is vertical.
        static const FProfile LiningSection = Lining(HalfDepth, 0.);
        Sweep(Wall, Reveal, Across, Left.bJamb ? -Along : FVector::UpVector, LiningSection);

        for (const double Sign : {-1., 1.})
        {
            const FVector Normal = Across * Sign;
            const double W = HalfDepth * Sign;
            const double HeadLeft = Left.bJamb ? LeftFace - Bead : StartU;
            const double HeadRight = Right.bJamb ? RightFace + Bead : EndU;
            if (Left.bJamb)
                Wall.Quad(P(StartU, 0., W), P(HeadLeft, 0., W), P(HeadLeft, Top, W), P(StartU, Top, W), Normal);
            Wall.Quad(P(HeadLeft, Soffit + Bead, W), P(HeadRight, Soffit + Bead, W),
                P(HeadRight, Top, W), P(HeadLeft, Top, W), Normal);
            if (!Left.bJamb)
                Wall.Quad(P(StartU, Soffit, W), P(StartU + .0001, Soffit, W),
                    P(StartU + .0001, Soffit + Bead, W), P(StartU, Soffit + Bead, W), Normal);
            if (Right.bJamb)
                Wall.Quad(P(HeadRight, 0., W), P(EndU, 0., W), P(EndU, Top, W), P(HeadRight, Top, W), Normal);
        }
        if (Left.bJamb)
            Wall.Quad(P(StartU, 0., -HalfDepth), P(StartU, 0., HalfDepth), P(StartU, Top, HalfDepth), P(StartU, Top, -HalfDepth), -Along);
        if (Right.bJamb)
            Wall.Quad(P(EndU, 0., -HalfDepth), P(EndU, 0., HalfDepth), P(EndU, Top, HalfDepth), P(EndU, Top, -HalfDepth), Along);

        static const FProfile AngleSection = WallAngle();
        for (const double Sign : {-1., 1.})
        {
            const FVector Path[] = {P(StartU, Top, Sign * HalfDepth), P(EndU, Top, Sign * HalfDepth)};
            Sweep(Batch(ESurface::SteelAngle), Path, FVector::UpVector, Across * Sign, AngleSection, true);
        }
        if (!bRenovated)
        {
            static const FProfile BarSection = BinderBar();
            const FVector Path[] = {P(LeftFace, 0., 0.), P(RightFace, 0., 0.)};
            Sweep(Batch(ESurface::AluminiumSatin), Path, Across, FVector::UpVector, BarSection, true);
            if (Left.bJamb) WallBase.AddPortalPilaster(A, bNorth, StartU, LeftFace, 1.);
            if (Right.bJamb) WallBase.AddPortalPilaster(A, bNorth, EndU, RightFace, -1.);
            return;
        }

        static const FProfile GalvanisedSection = GalvanisedBead();
        FBatch& Galv = Batch(ESurface::Galvanised);
        FBatch& Mud = Batch(ESurface::Compound);
        for (const double Sign : {-1., 1.})
        {
            const FVector N = Across * Sign;
            const double W = HalfDepth * Sign;
            if (Left.bJamb)
            {
                const FVector LeftPath[] = {P(LeftFace, 0., W), P(LeftFace, Soffit, W)};
                Sweep(Galv, LeftPath, N, Along, GalvanisedSection, true);
            }
            if (Right.bJamb)
            {
                const FVector RightPath[] = {P(RightFace, 0., W), P(RightFace, Soffit, W)};
                Sweep(Galv, RightPath, N, -Along, GalvanisedSection, true);
            }
            const FVector HeaderPath[] = {P(LeftFace, Soffit, W), P(RightFace, Soffit, W)};
            Sweep(Galv, HeaderPath, N, FVector::DownVector, GalvanisedSection, true);
            const auto Spot = [&](double U, double Z)
            {
                constexpr double S = .02;
                const double Plane = Sign * (HalfDepth + SpotOff);
                Mud.Quad(P(U - S, Z - S, Plane), P(U + S, Z - S, Plane), P(U + S, Z + S, Plane), P(U - S, Z + S, Plane), N);
            };
            for (float Z = .30f; Z < HeightMetres - .05f; Z += .40f)
            {
                if (Left.bJamb) Spot((StartU + LeftFace) * .5, Z);
                if (Right.bJamb) Spot((RightFace + EndU) * .5, Z);
            }
            for (float U = float(LeftFace) + .20f; U < float(RightFace) - .10f; U += .40f)
                Spot(U, (Soffit + Top) * .5);
        }
    }

    bool FBuilder::AddCasedArch(GridCoord A, bool bNorth, float LeftMetres, float RightMetres,
        float HeadMetres, bool bRenovated, const FTopology& Topology)
    {
        const GridCoord B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
        const ZoneTheme ATheme = Topology.Theme(A);
        const ZoneTheme BTheme = Topology.Theme(B);
        if (bRenovated || ATheme == BTheme || Topology.Special(A) || Topology.Special(B) ||
            (ATheme != ZoneTheme::Office && BTheme != ZoneTheme::Office) || LeftMetres >= RightMetres || HeadMetres <= 0.f)
            return false;

        const FVector At = Local(B);
        const FVector Along = bNorth ? FVector::RightVector : FVector::ForwardVector;
        const FVector Across = bNorth ? FVector::ForwardVector : FVector::RightVector;
        const FVector Left = At + Along * LeftMetres;
        const FVector Right = At + Along * RightMetres;
        const FVector Raise = FVector::UpVector * HeadMetres;
        const FVector Reveal[] = {Left, Left + Raise, Right + Raise, Right};
        static const FProfile LiningSection = Lining(WallHalf, CasedArchBackingInsetCm * .01);
        Sweep(Batch(ESurface::OfficeWall), Reveal, Across, -Along, LiningSection);

        const FVector Threshold[] = {Left, Right};
        static const FProfile BarSection = BinderBar();
        Sweep(Batch(ESurface::AluminiumSatin), Threshold, Across, FVector::UpVector, BarSection, true);
        return true;
    }

    void FBuilder::AddCorner(GridCoord Point, const FTopology& Topology, TFunctionRef<float(GridCoord)> CeilingMetres,
        FrontRoomsOfficeWallBase::FBuilder& WallBase, bool bExistingSolidColumn)
    {
        const FOpenCorner Corner = WallBase.DescribeOpenCorner(Point, Topology);
        WallBase.AddCorner(Point, Topology, Corner.bHasFreePost);
        if (!Corner.bHasFreePost) return;

        const GridCoord Cells[] = {{Point.x - 1, Point.y - 1}, {Point.x, Point.y - 1}, {Point.x - 1, Point.y}, Point};
        double Height = 0.;
        for (GridCoord C : Cells)
            Height = FMath::Max(Height, double(CeilingMetres(C)));
        const double X = Corner.HalfX;
        const double Z = Corner.HalfZ;
        const FVector2D Section[] = {{X, Z}, {X, -Z}, {-X, -Z}, {-X, Z}};
        const double Radii[] = {Bead, Bead, Bead, Bead};
        const FVector At = Local(Point);
        if (!bExistingSolidColumn)
            FreePostCollision.Add({At + FVector(0., 0., Height * .5), FVector(Z, X, Height * .5)});
        const FVector Path[] = {At, At + FVector::UpVector * Height};
        Sweep(Batch(ESurface::OfficeWall), Path, FVector::ForwardVector, FVector::RightVector,
            Rounded(Section, Radii, true, 8));
    }

    TArray<UDynamicMeshComponent*> FBuilder::CreateComponents(AActor& Owner, USceneComponent& ChunkRoot,
        FVector RelativeOffset, UMaterialInterface* OfficeWall) const
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsOfficePortal_CreateComponents);
        constexpr const TCHAR* Names[] = {
            TEXT("Office_Wall"), TEXT("Wall_Primer"), TEXT("Prop_PlasticWhite"), TEXT("Trans_AluminiumSatin"),
            TEXT("Prop_Aluminium"), TEXT("Wall_Compound")
        };
        TArray<UDynamicMeshComponent*> Result;
        for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
        {
            const FBatch& Geometry = Batches[I];
            if (Geometry.Triangles.IsEmpty()) continue;
            UMaterialInterface* Material = I == 0 && OfficeWall ? OfficeWall : SourceSurface(Names[I]);
            if (!Material && I == static_cast<int32>(ESurface::AluminiumSatin))
                Material = SourceSurface(TEXT("Prop_Aluminium"));
            if (!Material && (I == static_cast<int32>(ESurface::Primer) || I == static_cast<int32>(ESurface::Compound)))
                Material = SourceSurface(TEXT("Prop_PlasticWhite"));
            Material = FrontRoomsSurfaceBinding::PrepareForDraw(Material);
            if (!Material) continue;

            // The headers and posts are pieces of wall: they cast shadows and light their surroundings. The thin metal does neither.
            const bool bWall = I <= static_cast<int32>(ESurface::Primer);
            for (const FBatch& Piece : bWall ? Geometry.Islands() : TArray<FBatch>{Geometry})
            {
                UE::Geometry::FDynamicMesh3 Mesh;
                Mesh.EnableAttributes();
                auto* Normals = Mesh.Attributes()->PrimaryNormals();
                auto* UV = Mesh.Attributes()->PrimaryUV();
                for (const auto& V : Piece.Vertices)
                {
                    Mesh.AppendVertex(V.Position * 100.);
                    Normals->AppendElement(FVector3f(V.Normal));
                    UV->AppendElement({V.UV.X, 1.f - V.UV.Y});
                }
                for (const auto& Indices : Piece.Triangles)
                {
                    const UE::Geometry::FIndex3i T(Indices.X, Indices.Y, Indices.Z);
                    const int32 Index = Mesh.AppendTriangle(T);
                    if (Index < 0) continue;
                    Normals->SetTriangle(Index, T);
                    UV->SetTriangle(Index, T);
                }
                auto* Component = NewObject<UDynamicMeshComponent>(&Owner);
                Owner.AddInstanceComponent(Component);
                Component->ComponentTags.Add(TEXT("FrontRooms.OfficePortal"));
                Component->SetupAttachment(&ChunkRoot);
                Component->SetRelativeLocation(RelativeOffset);
                Component->SetMaterial(0, Material);
                Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Component->SetGenerateOverlapEvents(false);
                Component->SetCanEverAffectNavigation(false);
                Component->SetCastShadow(bWall);
                Component->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
                Component->SetVisibleInRayTracing(bWall);
                Component->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
                Component->GetDynamicMesh()->SetMesh(MoveTemp(Mesh));
                Component->RegisterComponent();
                Result.Add(Component);
            }
        }
        return Result;
    }

    /** The parts of a batch that do not touch. A run-time mesh gets its surface cards from its bounds, so far-apart parts must not share one. */
    TArray<FBuilder::FBatch> FBuilder::FBatch::Islands() const
    {
        struct FIsland { FBox Bounds; TArray<FIntVector> Triangles; };
        TArray<FIsland> Found;
        for (const FIntVector& T : Triangles)
        {
            FIsland Island{FBox({Vertices[T.X].Position, Vertices[T.Y].Position, Vertices[T.Z].Position}).ExpandBy(.01), {}};
            for (int32 I = Found.Num() - 1; I >= 0; --I)
            {
                if (!Found[I].Bounds.Intersect(Island.Bounds)) continue;
                Island.Bounds += Found[I].Bounds;
                Swap(Island.Triangles, Found[I].Triangles);
                Island.Triangles.Append(Found[I].Triangles);
                Found.RemoveAt(I);
            }
            Island.Triangles.Add(T);
            Found.Add(MoveTemp(Island));
        }
        if (Found.Num() == 1) return {*this};
        TArray<FBatch> Result;
        for (const FIsland& Island : Found)
        {
            FBatch& Part = Result.AddDefaulted_GetRef();
            TArray<int32> Moved;
            Moved.Init(INDEX_NONE, Vertices.Num());
            for (const FIntVector& T : Island.Triangles) Moved[T.X] = Moved[T.Y] = Moved[T.Z] = 0;
            for (int32 I = 0; I < Moved.Num(); ++I)
                if (Moved[I] == 0) Moved[I] = Part.Vertices.Add(Vertices[I]);
            for (const FIntVector& T : Island.Triangles) Part.Triangles.Emplace(Moved[T.X], Moved[T.Y], Moved[T.Z]);
        }
        return Result;
    }

    TArray<UBoxComponent*> FBuilder::CreateFreePostCollision(AActor& Owner, USceneComponent& ChunkRoot,
        FVector RelativeOffset) const
    {
        TArray<UBoxComponent*> Result;
        Result.Reserve(FreePostCollision.Num());
        for (const FPostCollision& Post : FreePostCollision)
        {
            auto* Box = NewObject<UBoxComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Box);
            Box->ComponentTags.Add(TEXT("FrontRooms.OfficePortal.FreePostCollision"));
            Box->SetupAttachment(&ChunkRoot);
            Box->SetRelativeLocation(RelativeOffset + Post.Centre * 100.);
            Box->SetBoxExtent(Post.Extents * 100., false);
            Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Box->SetGenerateOverlapEvents(false);
            Box->SetCanEverAffectNavigation(false);
            Box->RegisterComponent();
            Result.Add(Box);
        }
        return Result;
    }

}
