#include "FrontRoomsOfficeWallBase.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "../../../UnrealCore/FrontRoomsMapHash.hpp"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTransitionProfile.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UDynamicMesh.h"

namespace FrontRoomsOfficeWallBase
{
    namespace
    {
        constexpr double Cell = frontrooms::migration::MapConstants::CellSizeMeters;
        constexpr double WallHalf = .08;
        constexpr double PortalHalfDepth = .10;
        constexpr double CasingReturn = .0488;
        constexpr double BaseStopGap = .005;
        constexpr double CoveHeight = .10;
        constexpr double CoveProud = .006;
        constexpr int32 Quadrants[4][2] = {{0, 2}, {1, 3}, {0, 1}, {2, 3}};

        const FVector Directions[] = {
            -FVector::RightVector, FVector::RightVector, -FVector::ForwardVector, FVector::ForwardVector
        };

        using FrontRoomsTransitionProfile::FProfile;
        using FrontRoomsTransitionProfile::FStrip;

        FProfile MakeProfile(bool bReduced)
        {
            const FVector2D Desktop[] = {
                {0., CoveHeight}, {.0032, CoveHeight - .0035}, {.0032, .0015}, {CoveProud, .0015}, {CoveProud, 0.}
            };
            const FVector2D Reduced[] = {{0., CoveHeight}, {.0032, CoveHeight}, {.0032, .0015}, {CoveProud, 0.}};
            const double DesktopRadii[] = {0., .001, .0026, 0., 0.};
            const double ReducedRadii[] = {0., 0., 0., 0.};
            const FVector2D Hidden[] = {{0., 0.}};
            auto Profile = bReduced
                ? FrontRoomsTransitionProfile::Rounded(Reduced, ReducedRadii, false, 1)
                : FrontRoomsTransitionProfile::Rounded(Desktop, DesktopRadii, false, 2);
            Profile.BuildCap(Hidden);
            return Profile;
        }

        float RenovationShare(float ProfileShare)
        {
            static const bool bFrameOnly = FParse::Param(FCommandLine::Get(), TEXT("transitionFrameOnly"));
            static const float Override = []
            {
                float Value = -1.f;
                FParse::Value(FCommandLine::Get(), TEXT("renoShare="), Value);
                return Value;
            }();
            return bFrameOnly ? 0.f : FMath::Clamp(Override >= 0.f ? Override : ProfileShare, 0.f, 1.f);
        }
    }

    struct FBuilder::FCorner
    {
        EdgeKind Arms[4];
        ZoneTheme Themes[4];
        bool bSpecial = false;

        bool Has(int32 Direction) const { return Arms[Direction] != EdgeKind::Open; }
        bool Border(int32 Direction) const
        {
            return Themes[Quadrants[Direction][0]] != Themes[Quadrants[Direction][1]];
        }
        bool BorderOpen(int32 Direction) const { return !Has(Direction) && Border(Direction); }
    };

    bool IsRenovatedBorder(int32 Seed, GridCoord A, GridCoord B, EdgeKind RawKind,
        const FTopology& Topology, float ProfileShare)
    {
        using frontrooms::migration::MapHash;
        if (FMath::Abs(A.x - B.x) + FMath::Abs(A.y - B.y) != 1 || RawKind == EdgeKind::Wall
            || Topology.Theme(A) == Topology.Theme(B) || Topology.Special(A) || Topology.Special(B))
            return false;
        if (B.x < A.x || B.y < A.y) Swap(A, B);
        return MapHash::Unit(MapHash::Hash(Seed, A.x * 2 + (B.x > A.x ? 1 : 0), A.y, 977))
            < RenovationShare(ProfileShare);
    }

    FBuilder::FCorner FBuilder::AtCorner(GridCoord Point, const FTopology& Topology)
    {
        const GridCoord Cells[] = {{Point.x - 1, Point.y - 1}, {Point.x, Point.y - 1}, {Point.x - 1, Point.y}, Point};
        FCorner Result;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Result.Themes[Index] = Topology.Theme(Cells[Index]);
            Result.Arms[Index] = Topology.Edge(Cells[Quadrants[Index][0]], Cells[Quadrants[Index][1]]);
            Result.bSpecial |= Topology.Special(Cells[Index]);
        }
        return Result;
    }

    void FBuilder::FaceEnd(const FCorner& Corner, int32 Perpendicular, int32 Continuation, double& Inset, EEnd& End)
    {
        Inset = 0.;
        End = EEnd::Flat;
        if (Corner.bSpecial) return;
        if (Corner.Has(Perpendicular)) Inset = WallHalf;
        else if (Corner.BorderOpen(Perpendicular)) Inset = PortalHalfDepth;
        else if (!Corner.Has(Continuation))
        {
            Inset = -WallHalf;
            if (!Corner.BorderOpen(Continuation)) End = EEnd::Convex;
        }
    }

    FVector FBuilder::LocalPoint(GridCoord Point) const
    {
        return {(Point.y - ChunkOrigin.y) * Cell, (Point.x - ChunkOrigin.x) * Cell, 0.};
    }

    void FBuilder::AddEdge(GridCoord A, bool bNorth, EdgeKind Kind, float CentreMetres,
        float WidthMetres, bool bRenovated, const FTopology& Topology)
    {
        const GridCoord B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
        if (Kind == EdgeKind::Open || Topology.Special(A) || Topology.Special(B)) return;
        const bool Office[] = {Topology.Theme(A) == ZoneTheme::Office, Topology.Theme(B) == ZoneTheme::Office};
        if (!Office[0] && !Office[1]) return;

        const GridCoord First = B;
        const GridCoord Last{A.x + 1, A.y + 1};
        const FCorner Corners[] = {AtCorner(First, Topology), AtCorner(Last, Topology)};
        const int32 AlongPositive = bNorth ? 1 : 3;
        const int32 AcrossNegative = bNorth ? 2 : 0;
        const FVector Start = LocalPoint(First);
        const FVector Along = Directions[AlongPositive];
        const double Left = double(CentreMetres) - WidthMetres * .5;
        const double Right = double(CentreMetres) + WidthMetres * .5;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            if (!Office[Side]) continue;
            const int32 Perpendicular = AcrossNegative + Side;
            double Inset0, Inset1;
            EEnd End0, End1;
            FaceEnd(Corners[0], Perpendicular, AlongPositive ^ 1, Inset0, End0);
            FaceEnd(Corners[1], Perpendicular, AlongPositive, Inset1, End1);
            const FVector Outward = Directions[Perpendicular];
            const auto Point = [&](double U) { return Start + U * Along + WallHalf * Outward; };
            if (Kind == EdgeKind::Door)
            {
                const double Gap = CasingReturn + BaseStopGap;
                Run(Point(Inset0), Point(Left - Gap), Outward, End0, EEnd::Cap);
                Run(Point(Right + Gap), Point(Cell - Inset1), Outward, EEnd::Cap, End1);
            }
            else if (Kind == EdgeKind::Arch)
            {
                const EEnd Jamb = bRenovated && bCapAtRenovatedArch ? EEnd::Cap : EEnd::Convex;
                Run(Point(Inset0), Point(Left), Outward, End0, Jamb);
                Run(Point(Right), Point(Cell - Inset1), Outward, Jamb, End1);
                const bool bOtherOffice = Office[1 - Side];
                if ((!bOtherOffice || Side == 1) && !bRenovated)
                {
                    const EEnd Far = bOtherOffice ? EEnd::Convex : EEnd::Cap;
                    const FVector Across = -Outward * (2. * WallHalf);
                    Run(Point(Left), Point(Left) + Across, Along, EEnd::Convex, Far);
                    Run(Point(Right), Point(Right) + Across, -Along, EEnd::Convex, Far);
                }
            }
            else
            {
                Run(Point(Inset0), Point(Cell - Inset1), Outward, End0, End1);
            }
        }
    }

    FOpenCorner FBuilder::DescribeOpenCorner(GridCoord Point, const FTopology& Topology)
    {
        const FCorner Corner = AtCorner(Point, Topology);
        const bool bJamb = Corner.bSpecial || Corner.Has(0) || Corner.Has(1) || Corner.Has(2) || Corner.Has(3);
        const bool bOpenX = Corner.BorderOpen(0) || Corner.BorderOpen(1);
        const bool bOpenZ = Corner.BorderOpen(2) || Corner.BorderOpen(3);
        return {bJamb, !bJamb && (bOpenX || bOpenZ), bOpenX ? .12 : .10, bOpenZ ? .12 : .10};
    }

    void FBuilder::AddPortalPilaster(GridCoord A, bool bNorth, double Back, double Face, double IntoOpening)
    {
        const FVector Start = LocalPoint({A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)});
        const FVector Along = Directions[bNorth ? 1 : 3];
        const FVector Across = Directions[bNorth ? 3 : 1];
        const auto Point = [&](double U, double W) { return Start + U * Along + W * Across; };
        Run(Point(Back, PortalHalfDepth), Point(Face, PortalHalfDepth), Across, EEnd::Flat, EEnd::Convex);
        Run(Point(Face, PortalHalfDepth), Point(Face, -PortalHalfDepth), Along * IntoOpening, EEnd::Convex, EEnd::Convex);
        Run(Point(Face, -PortalHalfDepth), Point(Back, -PortalHalfDepth), -Across, EEnd::Convex, EEnd::Flat);
    }

    void FBuilder::AddCorner(GridCoord Point, const FTopology& Topology, bool bHasFreePost)
    {
        const FCorner Corner = AtCorner(Point, Topology);
        if (Corner.bSpecial) return;
        int32 Count = 0;
        int32 Arm = 0;
        for (int32 Direction = 0; Direction < 4; ++Direction)
        {
            if (!Corner.Has(Direction)) continue;
            ++Count;
            Arm = Direction;
        }
        const FVector At = LocalPoint(Point);
        if (Count == 1 && Corner.Border(Arm) && !Corner.BorderOpen(Arm ^ 1))
        {
            const FVector Ad = Directions[Arm];
            const FVector Aa = Directions[Arm < 2 ? 3 : 1];
            const int32 Plus = ((Ad + Aa).Y > 0. ? 1 : 0) + ((Ad + Aa).X > 0. ? 2 : 0);
            const double Sign = Corner.Themes[Plus] == ZoneTheme::Office ? 1. : -1.;
            const FVector Plane = At - Ad * WallHalf;
            Run(Plane + Aa * (Sign * WallHalf), Plane - Aa * (Sign * WallHalf), -Ad, EEnd::Convex, EEnd::Cap);
        }
        else if (Count == 0 && bHasFreePost && (Corner.BorderOpen(0) || Corner.BorderOpen(1)
            || Corner.BorderOpen(2) || Corner.BorderOpen(3)))
        {
            const double HalfX = Corner.BorderOpen(0) || Corner.BorderOpen(1) ? .12 : .10;
            const double HalfZ = Corner.BorderOpen(2) || Corner.BorderOpen(3) ? .12 : .10;
            const FVector Post[] = {At + FVector(-HalfZ, HalfX, 0.), At + FVector(HalfZ, HalfX, 0.),
                At + FVector(HalfZ, -HalfX, 0.), At + FVector(-HalfZ, -HalfX, 0.)};
            const int32 Outward[] = {1, 3, 0, 2};
            for (int32 Index = 0; Index < 4; ++Index)
                Run(Post[Index], Post[(Index + 1) % 4], Directions[Outward[Index]], EEnd::Convex, EEnd::Convex);
        }
    }

    int32 FBuilder::Vertex(FVector PositionMetres, FVector Normal, FVector2f SourceUV)
    {
        return Vertices.Add({PositionMetres, Normal, SourceUV});
    }

    void FBuilder::Triangle(int32 A, int32 B, int32 C)
    {
        const FVector Face = FVector::CrossProduct(Vertices[B].PositionMetres - Vertices[A].PositionMetres,
            Vertices[C].PositionMetres - Vertices[A].PositionMetres);
        if (Face.SizeSquared() < 1.e-16) return;
        const FVector Normal = Vertices[A].Normal + Vertices[B].Normal + Vertices[C].Normal;
        // Unity's source winding faces the mathematical cross. The Unreal raster uses the opposite order.
        if ((Face | Normal) >= 0.) Swap(B, C);
        Triangles.Emplace(A, B, C);
    }

    void FBuilder::Run(FVector Start, FVector End, FVector Outward, EEnd StartEnd, EEnd FinishEnd)
    {
        const FVector Offset = End - Start;
        const double Length = Offset.Size();
        if (Length < .002) return;
        const FVector Direction = Offset / Length;
        Runs.Add({Start * 100., End * 100., Outward, StartEnd == EEnd::Convex, FinishEnd == EEnd::Convex});
        const FVector Up = FVector::UpVector;
        static const FProfile Desktop = MakeProfile(false);
        static const FProfile Reduced = MakeProfile(true);
        const FProfile& Profile = bReduced ? Reduced : Desktop;
        const double Miter0 = StartEnd == EEnd::Convex ? 1. : 0.;
        const double Miter1 = FinishEnd == EEnd::Convex ? 1. : 0.;
        for (const FStrip& Strip : Profile.Strips)
        {
            double V = 0.;
            for (int32 Index = 0; Index < Strip.Num(); ++Index)
            {
                const auto& P = Strip[Index];
                if (Index > 0) V += (P.Position - Strip[Index - 1].Position).Size();
                const FVector Section = P.Position.X * Outward + P.Position.Y * Up;
                const FVector Normal = P.Normal.X * Outward + P.Normal.Y * Up;
                const FVector A = Start + Section - Miter0 * P.Position.X * Direction;
                const FVector B = End + Section + Miter1 * P.Position.X * Direction;
                const int32 IA = Vertex(A, Normal, FVector2f((A - Start) | Direction, V));
                const int32 IB = Vertex(B, Normal, FVector2f((B - Start) | Direction, V));
                if (Index == 0) continue;
                Triangle(IA - 2, IB - 2, IB);
                Triangle(IA - 2, IB, IA);
            }
        }
        const auto Cap = [&](FVector At, FVector Normal)
        {
            const int32 First = Vertices.Num();
            for (FVector2D P : Profile.Outline)
            {
                const FVector Position = At + P.X * Outward + P.Y * Up;
                Vertex(Position, Normal, FVector2f(Position | Outward, Position | Up));
            }
            for (const FIntVector& T : Profile.CapTriangles)
                Triangle(First + T.X, First + T.Y, First + T.Z);
        };
        if (StartEnd == EEnd::Cap) Cap(Start, -Direction);
        if (FinishEnd == EEnd::Cap) Cap(End, Direction);
    }

    UDynamicMeshComponent* FBuilder::CreateComponent(AActor& Owner, USceneComponent& ChunkRoot,
        UMaterialInterface* Surface) const
    {
        if (Triangles.IsEmpty()) return nullptr;
        if (!Surface)
            Surface = LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_Cove_Base.M_Cove_Base"));
        Surface = FrontRoomsSurfaceBinding::PrepareForDraw(Surface);
        if (!Surface) return nullptr;

        UE::Geometry::FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto* Normals = Mesh.Attributes()->PrimaryNormals();
        auto* UV0 = Mesh.Attributes()->PrimaryUV();
        for (const FVertex& V : Vertices)
        {
            Mesh.AppendVertex(V.PositionMetres * 100.);
            Normals->AppendElement(FVector3f(V.Normal));
            UV0->AppendElement({V.SourceUV.X, 1.f - V.SourceUV.Y});
        }
        for (const FIntVector& Indices : Triangles)
        {
            const UE::Geometry::FIndex3i T(Indices.X, Indices.Y, Indices.Z);
            const int32 ID = Mesh.AppendTriangle(T);
            if (ID < 0) continue;
            Normals->SetTriangle(ID, T);
            UV0->SetTriangle(ID, T);
        }

        auto* Component = NewObject<UDynamicMeshComponent>(&Owner);
        Owner.AddInstanceComponent(Component);
        Component->ComponentTags.Add(TEXT("FrontRooms.OfficeWallBase"));
        Component->SetupAttachment(&ChunkRoot);
        Component->SetMaterial(0, Surface);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCanEverAffectNavigation(false);
        Component->SetCastShadow(false);
        Component->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
        Component->SetVisibleInRayTracing(false);  // a strip this thin has no light of its own to give: rays go on to the wall
        Component->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        Component->GetDynamicMesh()->SetMesh(MoveTemp(Mesh));
        Component->RegisterComponent();
        return Component;
    }
}
