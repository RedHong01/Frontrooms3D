#include "FrontRoomsRenovation.h"
#include "FrontRoomsPropForms.h"

#include "Async/ParallelFor.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsMapHash.hpp"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsWallCorners.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UObject/StrongObjectPtr.h"

namespace FrontRoomsRenovation
{
    namespace
    {
        using frontrooms::migration::MapConstants;
        using frontrooms::migration::MapHash;
        using frontrooms::migration::ZoneTheme;
        using FVec = FVector3f;

        constexpr float Cell = MapConstants::CellSizeMeters;
        constexpr float Drop = .75f;  // one width of wallpaper
        constexpr float WallHalf = .08f, WallThick = .16f, FloorSlab = .2f, CeilingSlab = .16f;
        constexpr float StripDepth = .6f, SlabDrop = .007f, CutIn = .05f;
        constexpr float DoorWidth = 1.f, WindowWidth = 1.4f, DoorClearDepth = 1.2f, SweepRadius = .98f, SweepPad = .05f;
        constexpr float CasingReturn = .0488f, TrimFace = .07f;
        constexpr float Tile = .6f, TallCeiling = 5.4f;
        // How far each layer lies in front of the wall: the finish of a drop, torn base paper, a coat run over, print, tape.
        constexpr float SkinOff = .0005f, LipOff = .0010f, CoatOff = .0016f, PrintOff = .0022f, TapeOff = .0026f;

        const FVec Up(0.f, 1.f, 0.f), East(1.f, 0.f, 0.f), North(0.f, 0.f, 1.f);

        enum class EStage : uint8 { Paper, Stripped, Primer, Fresh };

        // The first four are the stages.
        enum class EFinish : uint8
        {
            Paper, Stripped, Primer, Fresh, CutIn, Compound, Backing, Carpet, Chalk, Tape, Metal,
            Scrap, Peel, CarpetTile, CeilingTile, Cable, TBar, Plenum, Count
        };

        constexpr const TCHAR* FinishNames[] = {
            nullptr, TEXT("Wall_Stripped"), TEXT("Wall_Primer"), TEXT("Office_Wall_Fresh"), TEXT("Office_Wall_CutIn"),
            TEXT("Wall_Compound"), TEXT("Paper_Backing"), nullptr, TEXT("Chalk_Blue"), TEXT("Prop_TapeBeige"),
            TEXT("Prop_Aluminium"), TEXT("Paper_Scrap"), TEXT("Paper_Peel"), TEXT("Office_CarpetTile_Loose"),
            TEXT("L0_CeilingTile_Loose"), TEXT("Prop_PlasticGrey"), TEXT("Painted_Metal"), TEXT("Plenum_Dark")
        };
        static_assert(UE_ARRAY_COUNT(FinishNames) == int32(EFinish::Count));

        // Kept once loaded. Borders come and go with their chunks, and a load in the middle of a walk is a hitch.
        UMaterialInterface* LoadFinish(const TCHAR* Name)
        {
            static TMap<FName, TStrongObjectPtr<UMaterialInterface>> Known;
            if (const auto* Found = Known.Find(Name)) return Found->Get();
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
            UMaterialInterface* Finish = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn));
            Known.Emplace(Name, Finish);
            return Finish;
        }

        UStaticMesh* LoadKit(const TCHAR* Name)
        {
            static TMap<FName, TStrongObjectPtr<UStaticMesh>> Known;
            if (const auto* Found = Known.Find(Name)) return Found->Get();
            const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Object, *Object);
            UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
            if (Mesh) Mesh = FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh);
            Known.Emplace(Name, Mesh);
            return Mesh;
        }

        struct FKit
        {
            const TCHAR* Name;
            float Width, Depth, Height;  // the footprint and height in the kit's sidecar
            float Gap;                   // from the wall
            float Aside = 0.f, Ahead = 0.f;  // how far the mesh reaches past the footprint along the wall and into the room: flaps, a handle, the spread cloth
        };
        constexpr FKit PaintTray{TEXT("Kit_TransPaintTray"), .44f, .29f, .2019f, .05f, .09f};
        constexpr FKit DropCloth{TEXT("Kit_TransDropCloth"), .47f, .35f, .1147f, .03f, 0.f, .27f};  // turned by 7 degrees its corner needs that gap
        constexpr FKit Bucket{TEXT("Kit_TransBucket"), .32f, .32f, .3967f, .05f};
        constexpr FKit TileBox{TEXT("Kit_TransTileBox"), .625f, .625f, .5122f, .05f, .18f, .28f};
        constexpr FKit StepStool{TEXT("Kit_StepStool"), .45f, .5f, 1.f, .06f};
        constexpr const FKit* Kits[] = {&PaintTray, &DropCloth, &Bucket, &TileBox, &StepStool};

        // The axes only change places in a circle, so cross products mean the same on both sides.
        template <typename T>
        UE::Math::TVector<T> Axes(const UE::Math::TVector<T>& P) { return {P.Z, P.X, P.Y}; }

        FVec Mix(const FVec& A, const FVec& B, float T) { return A + (B - A) * T; }

        // ---------- dice ----------

        /** Unity's kit has a four-part hash of its own, without the revision round of the map hash. */
        uint32 Hash(int32 A, int32 B, int32 C, int32 D)
        {
            uint32 H = MapHash::Mix(uint32(A) ^ 0x9e3779b9u);
            H = MapHash::Mix(H ^ uint32(B) * 0x85ebca6bu);
            H = MapHash::Mix(H ^ uint32(C) * 0xc2b2ae35u);
            return MapHash::Mix(H ^ uint32(D) * 0x27d4eb2fu);
        }

        struct FDice
        {
            uint32 State;
            explicit FDice(uint32 Seed) : State(Seed | 1u) {}

            float Next()
            {
                State = MapHash::Mix(State + 0x6d2b79f5u);
                return MapHash::Unit(State);
            }
            float Range(float A, float B) { return A + (B - A) * Next(); }
            int32 Int(int32 A, int32 End) { return FMath::Min(End - 1, A + int32(Next() * (End - A))); }
        };

        /** Smooth value noise in [-1, 1]. */
        float Noise(uint32 Seed, float X)
        {
            const int32 I = FMath::FloorToInt32(X);
            const float F = X - I;
            const float A = MapHash::Unit(Hash(int32(Seed), I, 0, 5)) * 2.f - 1.f;
            const float B = MapHash::Unit(Hash(int32(Seed), I + 1, 0, 5)) * 2.f - 1.f;
            return A + (B - A) * F * F * (3.f - 2.f * F);
        }

        /** The white base paper beside a tear, thin where the vinyl tore together with it. */
        float LipWidth(uint32 Seed, float S)
        {
            return FMath::Lerp(.0025f, .008f, .5f + .5f * Noise(Seed, S / .03f)) * (Noise(Seed + 5, S / .09f) < -.55f ? .3f : 1.f);
        }

        // ---------- meshes ----------

        struct FMesh
        {
            struct FVertex
            {
                FVec At, Normal;
                FVector2f Metres = FVector2f::ZeroVector;
                FVec Along = FVec::ZeroVector, Down = FVec::ZeroVector;
            };
            struct FTriangle
            {
                int32 Corners[3];
                EFinish Finish;
            };
            TArray<FVertex> Vertices;
            TArray<FTriangle> Triangles;

            int32 Vertex(const FVec& At, const FVec& Normal) { return Vertices.Add({At, Normal}); }

            void Triangle(EFinish Finish, int32 A, int32 B, int32 C)
            {
                const FVec Face = (Vertices[B].At - Vertices[A].At) ^ (Vertices[C].At - Vertices[A].At);
                if (!(Face.SizeSquared() >= 1.e-16f)) return;
                // Unity draws the side its cross product points to, Unreal the other one.
                if ((Face | (Vertices[A].Normal + Vertices[B].Normal + Vertices[C].Normal)) > 0.f) Swap(B, C);
                Triangles.Add({{A, B, C}, Finish});
            }

            void Quad(EFinish Finish, const FVec& A, const FVec& B, const FVec& C, const FVec& D, const FVec& Normal,
                FVector2f UvA = {0.f, 0.f}, FVector2f UvB = {1.f, 0.f}, FVector2f UvC = {1.f, 1.f}, FVector2f UvD = {0.f, 1.f})
            {
                const FVec Side = B - A, Rise = D - A;
                const FVector2f UvSide = UvB - UvA, UvRise = UvD - UvA;
                const float Area = UvSide.X * UvRise.Y - UvRise.X * UvSide.Y;
                const float Scale = FMath::Abs(Area) > 1.e-12f ? 1.f / Area : 0.f;
                const FVec Along = ((Side * UvRise.Y - Rise * UvSide.Y) * Scale).GetSafeNormal(1.e-12f);
                const FVec Down = ((Side * UvRise.X - Rise * UvSide.X) * Scale).GetSafeNormal(1.e-12f);
                const int32 First = Vertices.Add({A, Normal, UvA, Along, Down});
                Vertices.Add({B, Normal, UvB, Along, Down});
                Vertices.Add({C, Normal, UvC, Along, Down});
                Vertices.Add({D, Normal, UvD, Along, Down});
                Triangle(Finish, First, First + 1, First + 2);
                Triangle(Finish, First, First + 2, First + 3);
            }

            void Box(EFinish Finish, const FVec& Centre, const FVec& Size)
            {
                const FVec Half = Size * .5f;
                const auto Face = [&](const FVec& Normal, const FVec& U, const FVec& V)
                {
                    const FVec Middle = Centre + Normal * Half, Across = U * Half, Rise = V * Half;
                    const FVec Turned = Normal ^ U;
                    const auto Uv = [&](const FVec& P) { return FVector2f(P | U, P | Turned); };
                    const FVec A = Middle - Across - Rise, B = Middle + Across - Rise, C = Middle + Across + Rise, D = Middle - Across + Rise;
                    Quad(Finish, A, B, C, D, Normal, Uv(A), Uv(B), Uv(C), Uv(D));
                };
                for (const float Side : {1.f, -1.f})
                {
                    Face(East * Side, North, Up);
                    Face(Up * Side, East, North);
                    Face(North * Side, East, Up);
                }
            }

            /**
             * Lumen lays its cards round a mesh's bounds and misses a sheet that is their far side. A scrap inside the wall gives it
             * depth. It lies right behind a part of the sheet, so it cannot show in an opening beside it.
             */
            void Back()
            {
                const FTriangle First = Triangles[0];
                const FVec Middle = (Vertices[First.Corners[0]].At + Vertices[First.Corners[1]].At + Vertices[First.Corners[2]].At) / 3.f;
                int32 Scrap[3];
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    FVertex Copy = Vertices[First.Corners[Corner]];
                    Copy.At = Middle + (Copy.At - Middle) * .1f - Copy.Normal * .01f;
                    Scrap[Corner] = Vertices.Add(Copy);
                }
                Triangles.Add({{Scrap[0], Scrap[1], Scrap[2]}, First.Finish});
            }

            UE::Geometry::FDynamicMesh3 Build(bool bTangents, TArray<EFinish>& Slots) const
            {
                using namespace UE::Geometry;
                FDynamicMesh3 Mesh;
                Mesh.EnableAttributes();
                FDynamicMeshAttributeSet& Attributes = *Mesh.Attributes();
                if (bTangents) Attributes.EnableTangents();
                Attributes.EnableMaterialID();
                for (const FVertex& V : Vertices)
                {
                    const FVec Normal = Axes(V.Normal);
                    Mesh.AppendVertex(FVector(Axes(V.At)) * 100.);
                    Attributes.PrimaryNormals()->AppendElement(Normal);
                    // The imported surfaces read V as one minus the metres up the face.
                    Attributes.PrimaryUV()->AppendElement(FVector2f(V.Metres.X, 1.f - V.Metres.Y));
                    if (!bTangents) continue;
                    FVec Along = Axes(V.Along), Down = Axes(V.Down);
                    if (Along.IsNearlyZero() || Down.IsNearlyZero()) Normal.FindBestAxisVectors(Along, Down);
                    Attributes.PrimaryTangents()->AppendElement(Along);
                    Attributes.PrimaryBiTangents()->AppendElement(Down);
                }
                int32 SlotOf[int32(EFinish::Count)];
                for (int32& Slot : SlotOf) Slot = INDEX_NONE;
                for (const FTriangle& T : Triangles)
                {
                    const FIndex3i Corners(T.Corners[0], T.Corners[1], T.Corners[2]);
                    const int32 Index = Mesh.AppendTriangle(Corners);
                    if (Index < 0) continue;
                    int32& Slot = SlotOf[int32(T.Finish)];
                    if (Slot == INDEX_NONE) Slot = Slots.Add(T.Finish);
                    Attributes.GetMaterialID()->SetValue(Index, Slot);
                    Attributes.PrimaryUV()->SetTriangle(Index, Corners);
                    for (int32 Layer = 0; Layer < Attributes.NumNormalLayers(); ++Layer)
                        Attributes.GetNormalLayer(Layer)->SetTriangle(Index, Corners);
                }
                return Mesh;
            }
        };

        /** A band drawn pair by pair. Neighbouring pieces share their corners, because these edges have hundreds of them. */
        struct FRibbon
        {
            FMesh& Mesh;
            EFinish Finish;
            int32 Last = INDEX_NONE;

            void Add(const FVec& A, const FVec& B, const FVec& Normal)
            {
                const int32 First = Mesh.Vertex(A, Normal);
                Mesh.Vertex(B, Normal);
                if (Last != INDEX_NONE)
                {
                    Mesh.Triangle(Finish, Last, Last + 1, First + 1);
                    Mesh.Triangle(Finish, Last, First + 1, First);
                }
                Last = First;
            }
        };

        /** What stands at one cell. Small groups let the renderer skip the ones out of sight. */
        struct FParts
        {
            FMesh Flat;   // lies on a wall or floor: no shadow, rays go through it
            FMesh Trim;   // the same with mesh UVs
            FMesh Loose;  // hangs, leans or lies there
        };

        // ---------- plan of one wall face ----------

        struct FFace
        {
            GridCoord Room, Other;
            bool bLevel0 = false;
            bool bBand = false;
            bool bContinues[2] = {false, false};  // the run goes on straight past the post
            bool bCorner[2] = {false, false};     // a wall comes out of the post on this side
            bool bOverPost[2] = {false, false};   // the finish goes on over the post and round its end
            bool bCapped[2] = {false, false};     // but a plate in the office's paint closes that end
            uint32 Hash = 0;
            TArray<FSpan, TInlineAllocator<4>> KeepOut;  // openings along the run
            // Drops -1 to 4: the state of the work and how many drops away the opening is.
            EStage Stages[6] = {};
            int32 Distances[6] = {99, 99, 99, 99, 99, 99};

            EStage At(int32 K) const { return Stages[FMath::Clamp(K + 1, 0, 5)]; }
            int32 DistanceOf(int32 K) const { return Distances[FMath::Clamp(K + 1, 0, 5)]; }
        };

        struct FEdge
        {
            GridCoord A, B;
            bool bNorth;
            EdgeKind Kind;
            float Lo, Hi, Top, Sill, Height;
            FVec Start, Along, Across;
        };

        /** The bottom of a line on a wall face, from which something reaches sideways. */
        struct FSeam
        {
            FVec Foot, Into, Normal;
            FVec At(float U, float Y, float Off) const { return Foot + Into * U + Up * Y + Normal * Off; }
        };

        struct FArea
        {
            float X0, Z0, X1, Z1;
            int32 Kind = 0;

            FArea Grown(float By) const { return {X0 - By, Z0 - By, X1 + By, Z1 + By, Kind}; }
            float MidX() const { return (X0 + X1) * .5f; }
            float MidZ() const { return (Z0 + Z1) * .5f; }
            FVec Middle(float Y) const { return FVec(MidX(), Y, MidZ()); }
            FVec Size(float Y) const { return FVec(X1 - X0, Y, Z1 - Z0); }
            bool Touches(const FArea& Other, float Slack = 0.f) const
            {
                return X0 < Other.X1 - Slack && Other.X0 < X1 - Slack && Z0 < Other.Z1 - Slack && Other.Z0 < Z1 - Slack;
            }
        };

        struct FCrossing
        {
            int32 Side;  // south, north, west, east
            EdgeKind Kind;
            float Lo, Hi;
            GridCoord Other;
        };

        struct FTool
        {
            const TCHAR* Kit;
            FVec At;
            float Yaw;
        };

        /** A torn piece of paper on the floor, one half curling up, either side out. */
        struct FScrap
        {
            static constexpr int32 Columns = 12, Rows = 4;

            GridCoord Room;
            FVec At, Ax, Az;
            FVec Foot, Along;  // of the wall it came off
            float Width, Length, Radius;
            bool bFlip;
            FVector2f Print;

            /** The waves only lift it. Where they went below the carpet, the carpet showed through the paper. */
            FVec Point(int32 I, int32 J) const
            {
                const float S = Width * I / Columns, Bend = Width * .55f, Angle = FMath::Max(0.f, S - Bend) / Radius;
                const float X = S <= Bend ? S : Bend + Radius * FMath::Sin(Angle), Y = S <= Bend ? 0.f : Radius * (1.f - FMath::Cos(Angle));
                return At + Ax * (X - Width * .4f) + Az * (Length * J / Rows - Length * .5f) + Up * (.0008f + Y + .0016f * (1.f + FMath::Sin(13.6f * I / Columns + 3.f * J / Rows)));
            }

            /** Pushes it along Way until all of it is clear of a wall's surface and of the carpet that rises along it. */
            void KeepOff(const FVec& Surface, const FVec& Way)
            {
                float Near = MAX_flt;
                for (int32 I = 0; I <= Columns; ++I)
                    for (int32 J = 0; J <= Rows; ++J) Near = FMath::Min(Near, (Point(I, J) - Surface) | Way);
                At += Way * FMath::Max(0.f, .045f - Near);
            }

            void KeepInCell()
            {
                KeepOff(Foot + Along * WallHalf, Along);
                KeepOff(Foot + Along * (Cell - WallHalf), -Along);
            }

            FArea Space() const
            {
                FArea Box{MAX_flt, MAX_flt, -MAX_flt, -MAX_flt};
                for (int32 I = 0; I <= Columns; ++I)
                    for (int32 J = 0; J <= Rows; ++J)
                    {
                        const FVec P = Point(I, J);
                        Box = {FMath::Min(Box.X0, P.X), FMath::Min(Box.Z0, P.Z), FMath::Max(Box.X1, P.X), FMath::Max(Box.Z1, P.Z)};
                    }
                return Box;
            }
        };

        bool Passable(EdgeKind Kind) { return Kind == EdgeKind::Open || Kind == EdgeKind::Arch; }

        /** From the opening outwards: 60 % of the crossings are painted, 25 % only stripped, 15 % just begun. */
        EStage StageOf(int32 Pattern, int32 Distance)
        {
            if (Pattern == 0 && Distance < 3) return Distance == 0 ? EStage::Fresh : Distance == 1 ? EStage::Primer : EStage::Stripped;
            return (Pattern == 1 && Distance < 2) || (Pattern == 2 && Distance < 1) ? EStage::Stripped : EStage::Paper;
        }

        int32 DropDistance(int32 K, const FSpan& Opening)
        {
            if (FMath::Abs(Opening.To - Opening.From) < 1.e-4f)
            {
                const int32 M = FMath::RoundToInt32(Opening.From / Drop);
                return K < M ? M - 1 - K : K - M;
            }
            const int32 Left = FMath::FloorToInt32((Opening.From - 1.e-4f) / Drop);
            const int32 Right = FMath::FloorToInt32((Opening.To + 1.e-4f) / Drop);
            return K <= Left ? Left - K : K >= Right ? K - Right : 0;
        }

        FIntPoint EdgeKey(GridCoord P, GridCoord Q)
        {
            if (Q.x < P.x || Q.y < P.y) Swap(P, Q);
            return {P.x * 2 + (Q.x > P.x ? 1 : 0), P.y};
        }

        /** Lays the layers over the base, the last one on top, and returns the result as few rectangles. */
        TArray<FArea> Paint(const FArea& Base, TConstArrayView<FArea> Layers)
        {
            TArray<float> Xs{Base.X0, Base.X1}, Zs{Base.Z0, Base.Z1};
            for (const FArea& L : Layers)
            {
                for (const float X : {L.X0, L.X1}) if (X > Base.X0 && X < Base.X1) Xs.Add(X);
                for (const float Z : {L.Z0, L.Z1}) if (Z > Base.Z0 && Z < Base.Z1) Zs.Add(Z);
            }
            Xs.Sort();
            Zs.Sort();
            const auto KindAt = [&](int32 I, int32 J)
            {
                const float X = (Xs[I] + Xs[I + 1]) * .5f, Z = (Zs[J] + Zs[J + 1]) * .5f;
                int32 Kind = Base.Kind;
                for (const FArea& L : Layers) if (X > L.X0 && X < L.X1 && Z > L.Z0 && Z < L.Z1) Kind = L.Kind;
                return Kind;
            };
            constexpr float Slack = 1.e-5f;
            TArray<FArea> Result;
            for (int32 J = 0; J + 1 < Zs.Num(); ++J)
                for (int32 I = 0; I + 1 < Xs.Num();)
                {
                    const int32 Kind = KindAt(I, J);
                    int32 End = I + 1;
                    while (End + 1 < Xs.Num() && KindAt(End, J) == Kind) ++End;
                    const FArea Row{Xs[I], Zs[J], Xs[End], Zs[J + 1], Kind};
                    I = End;
                    if (Row.X1 - Row.X0 <= Slack || Row.Z1 - Row.Z0 <= Slack) continue;
                    FArea* Below = Result.FindByPredicate([&](const FArea& A)
                    {
                        return A.Kind == Kind && FMath::Abs(A.X0 - Row.X0) < Slack && FMath::Abs(A.X1 - Row.X1) < Slack &&
                            FMath::Abs(A.Z1 - Row.Z0) < Slack;
                    });
                    if (Below) Below->Z1 = Row.Z1;
                    else Result.Add(Row);
                }
            return Result;
        }
    }

    struct FBuilder::FWork
    {
        FMap Map;
        bool bReduced;
        FBuilder& Out;
        GridCoord Origin = MapGenerator::Cell(Map.Chunk.coord, 0, 0);
        int32 MapSeed = Map.Generator.Seed();
        TMap<FIntPoint, TUniquePtr<FParts>> Parts;
        TArray<FMesh> Skins;
        TArray<FTransform> Slabs[int32(ESlab::Count)];
        TArray<FTool> Tools;
        TArray<FScrap> Scraps;
        TArray<FArea> Taken;  // floor with something on it
        TArray<FBox2D> Uncarpeted;  // for BareFloor

        /** One mesh part on its way to a component. */
        struct FJob
        {
            const FMesh* Source;
            const TCHAR* Tag;
            bool bSolid;        // casts shadows
            bool bInRays;       // is met by rays
            bool bTangents;
            UE::Geometry::FDynamicMesh3 Mesh;
            TArray<EFinish> Slots;
        };
        TArray<FJob> Jobs;
        UMaterialInterface* Finishes[int32(EFinish::Count)] = {};  // the caller's own, null for those with a name

        FWork(const FMap& InMap, bool bInReduced, FBuilder& InOut) : Map(InMap), bReduced(bInReduced), Out(InOut) {}

        EdgeKind EdgeOf(GridCoord P, GridCoord Q) const { return Map.Topology.Edge(P, Q); }
        bool IsOffice(GridCoord P) const { return Map.Topology.Theme(P) == ZoneTheme::Office; }
        bool IsLevel0(GridCoord P) const { return Map.Topology.Theme(P) == ZoneTheme::Level0; }
        bool Renovated(GridCoord P, GridCoord Q) const
        {
            return FrontRoomsOfficeWallBase::IsRenovatedBorder(MapSeed, P, Q, EdgeOf(P, Q), Map.Topology);
        }

        /** Rooms that get furniture keep their floor to themselves, and so does everything another owner builds. */
        bool Furnished(GridCoord P) const
        {
            if (MapGenerator::ChunkOf(P) != Map.Chunk.coord || Map.Topology.Special(P)) return true;
            const auto& Rooms = Map.Chunk.rooms;
            for (size_t Index = 0; Index < Rooms.size(); ++Index)
            {
                const auto& Room = Rooms[Index];
                if (!Room.Contains(P.x - Origin.x, P.y - Origin.y)) continue;
                if (Map.Generator.ModuleOf(Map.Chunk, Index)) return true;
                if (!Map.Chunk.RoomIntact(Index)) continue;
                const auto First = Map.Generator.ZoneOf({Origin.x + Room.x, Origin.y + Room.y});
                bool bFilled = true;
                for (int32 Y = Origin.y + Room.y; bFilled && Y < Origin.y + Room.y + Room.h; ++Y)
                    for (int32 X = Origin.x + Room.x; bFilled && X < Origin.x + Room.x + Room.w; ++X)
                    {
                        const auto Zone = Map.Generator.ZoneOf({X, Y});
                        bFilled = Zone.theme == First.theme && Zone.height == First.height && !Map.Reserved({X, Y});
                    }
                if (bFilled) return true;
            }
            return false;
        }

        FVec Corner(GridCoord P) const { return FVec((P.x - Origin.x) * Cell, 0.f, (P.y - Origin.y) * Cell); }
        float Step(float Metres) const { return bReduced ? FMath::Max(Metres, .012f) : Metres; }
        FParts& At(GridCoord P)
        {
            TUniquePtr<FParts>& Slot = Parts.FindOrAdd({P.x, P.y});
            if (!Slot) Slot = MakeUnique<FParts>();
            return *Slot;
        }

        // ---------- doors ----------

        /** Both ends of a map door's opening (chunk metres). The leaf may hang at either. */
        struct FDoor { FVector2f Ends[2]; };

        TArray<FDoor, TInlineAllocator<8>> DoorsNear(const FArea& Area) const
        {
            TArray<FDoor, TInlineAllocator<8>> Doors;
            const GridCoord Centre{FMath::FloorToInt32(Area.MidX() / Cell) + Origin.x, FMath::FloorToInt32(Area.MidZ() / Cell) + Origin.y};
            constexpr float ToHinge = (Cell - DoorWidth) * .5f;
            for (int32 Y = -2; Y <= 2; ++Y)
                for (int32 X = -2; X <= 2; ++X)
                {
                    const GridCoord P{Centre.x + X, Centre.y + Y};
                    const FVec C = Corner(P);
                    if (EdgeOf(P, {P.x + 1, P.y}) == EdgeKind::Door)
                        Doors.Add({{{C.X + Cell, C.Z + ToHinge}, {C.X + Cell, C.Z + ToHinge + DoorWidth}}});
                    if (EdgeOf(P, {P.x, P.y + 1}) == EdgeKind::Door)
                        Doors.Add({{{C.X + ToHinge, C.Z + Cell}, {C.X + ToHinge + DoorWidth, C.Z + Cell}}});
                }
            return Doors;
        }

        /** Door leaves swing to both sides. Nothing taller than a threshold may lie in their way. */
        bool InDoorSweep(const FArea& Area) const
        {
            static const float Reach = FMath::Cos(FMath::DegreesToRadians(100.f));
            for (const FDoor& Door : DoorsNear(Area))
                for (int32 End = 0; End < 2; ++End)
                {
                    const FVector2f Hinge = Door.Ends[End], Leaf = Door.Ends[1 - End] - Hinge;
                    constexpr int32 Samples = 6;
                    for (int32 I = 0; I <= Samples; ++I)
                        for (int32 J = 0; J <= Samples; ++J)
                        {
                            const FVector2f P = FVector2f(FMath::Lerp(Area.X0, Area.X1, I / float(Samples)),
                                FMath::Lerp(Area.Z0, Area.Z1, J / float(Samples))) - Hinge;
                            const float Distance = P.Size();
                            if (Distance > SweepRadius + SweepPad) continue;
                            if (Distance < .05f || (P | Leaf) / Distance >= Reach) return true;
                        }
                }
            return false;
        }

        bool NearDoor(const FVec& P, float Radius) const
        {
            return InDoorSweep({P.X - Radius, P.Z - Radius, P.X + Radius, P.Z + Radius});
        }

        /** The 1.2 m in front of a door that the map keeps free on either side. */
        bool InDoorClear(const FArea& Area) const
        {
            for (const FDoor& Door : DoorsNear(Area))
            {
                const bool bAlongX = Door.Ends[1].X > Door.Ends[0].X;
                constexpr float Depth = DoorClearDepth + WallHalf;
                const float Lo = (bAlongX ? Door.Ends[0].X : Door.Ends[0].Y) - CasingReturn;
                const float Hi = Lo + DoorWidth + 2.f * CasingReturn;
                const float Line = bAlongX ? Door.Ends[0].Y : Door.Ends[0].X;
                const FArea Strip = bAlongX ? FArea{Lo, Line - Depth, Hi, Line + Depth} : FArea{Line - Depth, Lo, Line + Depth, Hi};
                if (Strip.Touches(Area)) return true;
            }
            return false;
        }

        // ---------- which drop is in which state ----------

        /** Only: just what one end of the wall can tell, -1 or 1. The stage of the drop at that end depends on nothing else. */
        FFace Describe(GridCoord A, GridCoord B, bool bNorth, bool bSideB, int32 Only = 0) const
        {
            FFace Face;
            Face.Room = bSideB ? B : A;
            Face.Other = bSideB ? A : B;
            Face.bLevel0 = IsLevel0(Face.Room);
            if (!Face.bLevel0 || Map.Topology.Special(Face.Room) || Map.Topology.Special(Face.Other)) return Face;

            const auto Next = [bNorth](GridCoord P, int32 Way) { return bNorth ? GridCoord{P.x + Way, P.y} : GridCoord{P.x, P.y + Way}; };
            struct FEvent { FSpan Opening; uint32 Hash; int32 Pattern; };
            TArray<FEvent, TInlineAllocator<5>> Events;
            // Every face round one opening shows the same state of the work.
            const auto AddEvent = [&](const FSpan& Opening, GridCoord P, GridCoord Q)
            {
                if (!Renovated(P, Q)) return;
                const FIntPoint Key = EdgeKey(P, Q);
                const uint32 H = Hash(MapSeed, Key.X * 31 + Key.Y, 0, 811);
                const float U = MapHash::Unit(H);
                Events.Add({Opening, H, U < .60f ? 0 : U < .85f ? 1 : 2});
            };

            for (const int32 Way : {-1, 1})
            {
                if (Only && Way != Only) continue;
                const GridCoord Beside = Next(Face.Room, Way), Behind = Next(Face.Other, Way);
                const EdgeKind Across = EdgeOf(Face.Room, Beside);
                const bool bRunsOn = EdgeOf(Next(A, Way), Next(B, Way)) != EdgeKind::Open;
                Face.bCorner[Way > 0] = Across != EdgeKind::Open;
                Face.bContinues[Way > 0] = Passable(Across) && bRunsOn;
                // As FrontRoomsWallCorners closes the post: a free end wears the finish of each side, up to the office's plate if it
                // has one, and an outside corner that of the office, else that of the wall that runs east.
                if (!Face.bCorner[Way > 0] && !bRunsOn && !Map.Topology.Special(Beside) && !Map.Topology.Special(Behind))
                {
                    const bool bFreeEnd = EdgeOf(Face.Other, Behind) == EdgeKind::Open;
                    Face.bOverPost[Way > 0] = bFreeEnd || (bNorth && !IsOffice(Behind));
                    Face.bCapped[Way > 0] = bFreeEnd && IsOffice(Face.Other) && IsOffice(Beside) == IsOffice(Behind);
                }
                // The run itself crosses the border at this post.
                const float Post = Way < 0 ? 0.f : Cell;
                if (IsOffice(Beside) && Passable(Across)) AddEvent({Post, Post}, Face.Room, Beside);
            }
            const EdgeKind Kind = EdgeOf(A, B);
            if (IsOffice(Face.Other) && Kind == EdgeKind::Arch)
            {
                const FSpan Opening = Map.Arch(A, bNorth);
                AddEvent(Opening, A, B);
                Face.KeepOut.Add(Opening);
            }
            if (Kind == EdgeKind::Door) Face.KeepOut.Add({(Cell - DoorWidth) * .5f, (Cell + DoorWidth) * .5f});
            if (Kind == EdgeKind::Window) Face.KeepOut.Add({(Cell - WindowWidth) * .5f, (Cell + WindowWidth) * .5f});
            // An opening in the next edge of the same run.
            for (const int32 Way : {-1, 1})
            {
                if (Only && Way != Only) continue;
                const GridCoord Beside = Next(Face.Room, Way);
                if (!IsLevel0(Beside) || !IsOffice(Next(Face.Other, Way)) || !Passable(EdgeOf(Face.Room, Beside))) continue;
                const GridCoord An = Next(A, Way), Bn = Next(B, Way);
                const EdgeKind There = EdgeOf(An, Bn);
                if (!Passable(There)) continue;
                FSpan Opening = There == EdgeKind::Open ? FSpan{0.f, Cell} : Map.Arch(An, bNorth);
                Opening.From += Way * Cell;
                Opening.To += Way * Cell;
                AddEvent(Opening, An, Bn);
                Face.KeepOut.Add(Opening);
            }
            for (const FEvent& Event : Events)
                if (FMath::Abs(Event.Opening.To - Event.Opening.From) < 1.e-4f) Face.KeepOut.Add(Event.Opening);

            int32 Best = 99;
            for (int32 K = -1; K <= 4; ++K)
            {
                EStage& Stage = Face.Stages[K + 1];
                int32& Distance = Face.Distances[K + 1];
                for (const FEvent& Event : Events)
                {
                    const int32 Away = DropDistance(K, Event.Opening);
                    Stage = FMath::Max(Stage, StageOf(Event.Pattern, Away));
                    Distance = FMath::Min(Distance, Away);
                    if (Away >= Best) continue;
                    Best = Away;
                    Face.Hash = Event.Hash;
                }
                if (Stage != EStage::Paper && K >= 0 && K <= 3) Face.bBand = true;
            }
            return Face;
        }

        /** Width of the filler round a border door, window or arch past its trim, or none. */
        float HaloOf(const FEdge& E, const FFace& Face) const
        {
            if (E.Kind == EdgeKind::Wall || !Face.bLevel0 || !IsOffice(Face.Other) || !Renovated(E.A, E.B)) return 0.f;
            const FIntPoint Key = EdgeKey(E.A, E.B);
            const float R = MapHash::Unit(Hash(MapSeed, Key.X, Key.Y, 907));
            return E.Kind == EdgeKind::Arch ? .06f + .04f * R : .08f + .12f * R;
        }

        // ---------- walls ----------

        struct FPiece
        {
            float From, To, Bottom, Top;
            bool bAtStart, bAtEnd;                // at the edge's own posts
            bool bAfterOpening, bBeforeOpening;   // beside the opening, from the floor up
        };

        void DressWall(const FEdge& E, const FFace& Face, bool bSideB)
        {
            const float Halo = HaloOf(E, Face);
            if (!Face.bBand && Halo <= 0.f) return;
            FMesh Skin;
            const auto Short = [&](int32 End)
            {
                if (Face.bCorner[End]) return WallHalf;
                if (Face.bCapped[End]) return float(FrontRoomsWallCorners::CapCm) * .01f - WallHalf;
                return Face.bOverPost[End] ? -WallHalf - SkinOff : 0.f;
            };
            const float From = Short(0), To = Cell - Short(1);
            const auto Piece = [&](const FPiece& P)
            {
                if (P.To - P.From >= .02f && P.Top - P.Bottom >= .02f) DressPiece(E, Face, bSideB, P, Halo, Skin);
            };
            if (E.Kind == EdgeKind::Wall) Piece({From, To, 0.f, E.Height, true, true, false, false});
            else
            {
                Piece({From, E.Lo, 0.f, E.Height, true, false, false, true});
                Piece({E.Hi, To, 0.f, E.Height, false, true, true, false});
                Piece({E.Lo, E.Hi, E.Top, E.Height, false, false, false, false});
                Piece({E.Lo, E.Hi, 0.f, E.Sill, false, false, false, false});
            }
            if (Skin.Triangles.IsEmpty()) return;
            Skin.Back();
            Skins.Add(MoveTemp(Skin));
        }

        void DressPiece(const FEdge& E, const FFace& Face, bool bSideB, const FPiece& P, float HaloWidth, FMesh& Skin)
        {
            const float Side = bSideB ? 1.f : -1.f;
            const FVec Normal = E.Across * Side, Plane = E.Start + Normal * WallHalf;
            // Only the finish itself goes on over a post. Tears, islands and filler keep to the cell.
            const float F = FMath::Max(P.From, 0.f), T = FMath::Min(P.To, Cell), Bottom = P.Bottom, Top = P.Top;
            const float Ceiling = Map.Ceiling(Face.Room), Visible = FMath::Min(Top, Ceiling);
            const bool bHalo = HaloWidth > 0.f;
            FParts& Into = At(Face.Room);

            TArray<float, TInlineAllocator<8>> Cuts{P.From, P.To};
            for (int32 M = FMath::CeilToInt32(P.From / Drop); M * Drop < P.To; ++M) if (M * Drop > P.From + 1.e-4f) Cuts.Add(M * Drop);
            float HaloU0 = 0.f, HaloU1 = 0.f, HaloY0 = 0.f, HaloY1 = 0.f;
            if (bHalo)
            {
                const float Reach = HaloWidth + (E.Kind == EdgeKind::Arch ? 0.f : E.Kind == EdgeKind::Door ? CasingReturn : TrimFace);
                HaloU0 = E.Lo - Reach;
                HaloU1 = E.Hi + Reach;
                HaloY0 = E.Kind == EdgeKind::Window ? FMath::Max(0.f, E.Sill - Reach) : 0.f;
                HaloY1 = FMath::Min(E.Top + Reach, Ceiling - .03f);
                for (const float U : {HaloU0, HaloU1}) if (U > F + 1.e-4f && U < T - 1.e-4f) Cuts.Add(U);
            }
            Cuts.Sort();

            struct FPatch { float U0, U1, Y0, Y1; EFinish Finish; };
            TArray<FPatch, TInlineAllocator<16>> Patches;
            const auto Lay = [&](float U0, float U1, float Y0, float Y1, EFinish Finish)
            {
                Y1 = FMath::Min(Y1, Visible);
                if (Finish == EFinish::Paper || U1 - U0 < 1.e-4f || Y1 - Y0 < 1.e-4f) return;
                FPatch* Last = Patches.IsEmpty() ? nullptr : &Patches.Last();
                if (Last && Last->Finish == Finish && FMath::Abs(Last->Y0 - Y0) < 1.e-4f && FMath::Abs(Last->Y1 - Y1) < 1.e-4f &&
                    FMath::Abs(Last->U1 - U0) < 1.e-4f)
                    Last->U1 = U1;
                else Patches.Add({U0, U1, Y0, Y1, Finish});
            };
            const auto LayAround = [&](float U0, float U1, EFinish Outer, float Y0, float Y1, EFinish Inner)
            {
                Y0 = FMath::Clamp(Y0, Bottom, Top);
                Y1 = FMath::Clamp(Y1, Bottom, Top);
                Lay(U0, U1, Bottom, Y0, Outer);
                Lay(U0, U1, Y0, Y1, Inner);
                Lay(U0, U1, Y1, Top, Outer);
            };
            for (int32 I = 0; I + 1 < Cuts.Num(); ++I)
            {
                const float U0 = Cuts[I], U1 = Cuts[I + 1], Mid = (U0 + U1) * .5f;
                if (U1 - U0 < 1.e-4f) continue;
                const EStage Stage = Face.At(FMath::Clamp(FMath::FloorToInt32(Mid / Drop), 0, 3));
                const EFinish Finish = EFinish(Stage);
                // Filler shows on every state at arches, where the bead is not painted in yet, and under fresh paint nowhere else.
                if (bHalo && (E.Kind == EdgeKind::Arch || Stage != EStage::Fresh) && Mid > HaloU0 && Mid < HaloU1)
                {
                    LayAround(U0, U1, Finish, HaloY0, HaloY1, EFinish::Compound);
                }
                else if (Stage == EStage::Fresh)
                {
                    // The brushed line under the ceiling and beside corners and jambs.
                    const bool bCut0 = U0 <= P.From + 1.e-4f && ((P.bAtStart && Face.bCorner[0]) || P.bAfterOpening);
                    const bool bCut1 = U1 >= P.To - 1.e-4f && ((P.bAtEnd && Face.bCorner[1]) || P.bBeforeOpening);
                    const float A0 = bCut0 ? FMath::Min(U0 + CutIn, U1) : U0;
                    const float A1 = bCut1 ? FMath::Max(U1 - CutIn, A0) : U1;
                    if (bCut0) Lay(U0, A0, Bottom, Top, EFinish::CutIn);
                    if (A1 - A0 > 1.e-4f) LayAround(A0, A1, Finish, Visible - CutIn, Visible, EFinish::CutIn);
                    if (bCut1) Lay(A1, U1, Bottom, Top, EFinish::CutIn);
                }
                else Lay(U0, U1, Bottom, Top, Finish);
            }
            const FVec Face0 = Plane + Normal * SkinOff;
            for (const FPatch& Patch : Patches)
            {
                const FVec A = Face0 + E.Along * Patch.U0, B = Face0 + E.Along * Patch.U1;
                Skin.Quad(Patch.Finish, A + Up * Patch.Y0, B + Up * Patch.Y0, B + Up * Patch.Y1, A + Up * Patch.Y1, Normal);
                // Round the end of the wall, up to its middle.
                const FVec In = Normal * -(WallHalf + SkinOff);
                if (P.bAtStart && Face.bOverPost[0] && !Face.bCapped[0] && Patch.U0 < 0.f)
                    Skin.Quad(Patch.Finish, A + In + Up * Patch.Y0, A + Up * Patch.Y0, A + Up * Patch.Y1, A + In + Up * Patch.Y1, -E.Along);
                if (P.bAtEnd && Face.bOverPost[1] && !Face.bCapped[1] && Patch.U1 > Cell)
                    Skin.Quad(Patch.Finish, B + In + Up * Patch.Y0, B + Up * Patch.Y0, B + Up * Patch.Y1, B + In + Up * Patch.Y1, E.Along);
            }

            const FIntPoint Key = EdgeKey(Face.Room, Face.Other);
            const bool bToCeiling = Top >= Ceiling - 1.e-3f, bToFloor = Bottom <= 1.e-3f;
            const int32 FirstLine = FMath::CeilToInt32((F - 1.e-4f) / Drop);
            // Where paper meets a stripped drop it is torn, not cut.
            for (int32 M = FirstLine; M * Drop < T - 1.e-4f; ++M)
            {
                const float U = M * Drop;
                if (U < -1.e-4f || U > Cell - 1.e-4f) continue;
                if (U <= F + 1.e-4f && !(U <= 1.e-4f && F <= 1.e-4f && Face.bContinues[0])) continue;
                const bool bPaperBefore = Face.At(M - 1) == EStage::Paper;
                if (bPaperBefore == (Face.At(M) == EStage::Paper) || Visible - Bottom < .05f) continue;
                // Tongues stay clear of the next drop's roller edge and of the filler.
                float Room = (bPaperBefore ? FMath::Min(U + Drop, T) - U : U - FMath::Max(U - Drop, F)) - .10f;
                if (bHalo) Room = FMath::Min(Room, bPaperBefore ? HaloU0 - U - .02f : U - HaloU1 - .02f);
                const FSeam Seam{Plane + E.Along * U, bPaperBefore ? E.Along : -E.Along, Normal};
                Tear(Into, Seam, Bottom, Visible, Hash(MapSeed, Key.X * 8 + M, Key.Y, bSideB ? 61 : 67), bToCeiling, bToFloor, Room);
            }
            for (int32 M = FMath::FloorToInt32((F + 1.e-4f) / Drop); M * Drop < T - 1.e-4f && !bReduced; ++M)
            {
                if (Face.At(M) != EStage::Stripped) continue;
                const float Start = M * Drop, End = (M + 1) * Drop;
                const float D0 = FMath::Max(F, Start), D1 = FMath::Min(T, End);
                float Lo = FMath::Max(D0 + (Face.At(M - 1) == EStage::Paper && D0 <= Start + 1.e-4f ? .26f : .07f), Start + .07f);
                float Hi = FMath::Min(D1 - (Face.At(M + 1) == EStage::Paper && D1 >= End - 1.e-4f ? .26f : .07f), End - .07f);
                if (bHalo && HaloU0 < Hi && HaloU1 > Lo)
                {
                    if (HaloU0 - Lo > Hi - HaloU1) Hi = FMath::Min(Hi, HaloU0 - .05f);
                    else Lo = FMath::Max(Lo, HaloU1 + .05f);
                }
                Islands(Into, Plane, E.Along, Normal, Lo, Hi, Bottom + (bToFloor ? .95f : .10f), Visible - (bToCeiling ? .40f : .10f),
                    M, Key, Hash(MapSeed, Key.X * 8 + M, Key.Y, bSideB ? 131 : 137));
            }
            // The roller stopped short of the stripped drop: soft and uneven.
            for (int32 M = FirstLine; M * Drop < T - 1.e-4f; ++M)
            {
                const float U = M * Drop;
                if (U <= F + 1.e-4f || U > Cell - 1.e-4f || Visible - Bottom < .05f) continue;
                const EStage Before = Face.At(M - 1), After = Face.At(M);
                if (!((Before == EStage::Primer && After == EStage::Stripped) || (Before == EStage::Stripped && After == EStage::Primer))) continue;
                CoatOver(Into.Flat, EFinish::Primer, Plane + E.Along * U + Up * Bottom, Up, Before == EStage::Primer ? E.Along : -E.Along,
                    Normal, Visible - Bottom, Hash(MapSeed, Key.X * 8 + M, Key.Y, bSideB ? 83 : 89), .035f, .028f, .30f);
            }
            if (!bHalo) return;

            const uint32 Seed = Hash(MapSeed, Key.X, Key.Y, bSideB ? 71 : 73);
            const bool bLeft = HaloU0 > F + 1.e-4f && HaloU0 < T - 1.e-4f, bRight = HaloU1 > F + 1.e-4f && HaloU1 < T - 1.e-4f;
            const bool bHead = HaloY1 > Bottom + 1.e-3f && HaloY1 < Top - 1.e-3f;
            const float Y0 = FMath::Max(Bottom, HaloY0), Y1 = FMath::Min(Top, HaloY1);
            const float A = FMath::Max(F, HaloU0), B = FMath::Min(T, HaloU1);
            const FVec LeftFoot = Plane + E.Along * HaloU0 + Up * Y0, RightFoot = Plane + E.Along * HaloU1 + Up * Y0;
            const FVec HeadStart = Plane + E.Along * A + Up * HaloY1;
            if (E.Kind == EdgeKind::Arch)
            {
                if (bLeft && Y1 > Y0 + .01f) Feather(Into.Flat, LeftFoot, Up, -E.Along, Normal, Y1 - Y0, Seed);
                if (bRight && Y1 > Y0 + .01f) Feather(Into.Flat, RightFoot, Up, E.Along, Normal, Y1 - Y0, Seed + 1);
                if (bHead && B - A > .01f) Feather(Into.Flat, HeadStart, E.Along, Up, Normal, B - A, Seed + 2);
                return;
            }
            // Doors and windows: the old board was cut out for the new frame, so the paper ends in a ragged cut.
            const auto IsPaper = [&](float U) { return Face.At(FMath::FloorToInt32(U / Drop)) == EStage::Paper; };
            const bool bCutLeft = bLeft && IsPaper(HaloU0 - .01f), bCutRight = bRight && IsPaper(HaloU1 + .01f), bCutHead = IsPaper((A + B) * .5f);
            if (bCutLeft) CutLine(Into.Flat, LeftFoot, Up, E.Along, Normal, Y1 - Y0, Seed);
            if (bCutRight) CutLine(Into.Flat, RightFoot, Up, -E.Along, Normal, Y1 - Y0, Seed + 1);
            if (bHead && B - A > .01f && bCutHead) CutLine(Into.Flat, HeadStart, E.Along, -Up, Normal, B - A, Seed + 2);
            if (E.Kind == EdgeKind::Window && HaloY0 > Bottom + 1.e-3f && HaloY0 < Top - 1.e-3f && B - A > .01f && bCutHead)
                CutLine(Into.Flat, Plane + E.Along * A + Up * HaloY0, E.Along, Up, Normal, B - A, Seed + 3);
            // Filler wiped past the cut onto the paper.
            FDice Dice(Seed + 11);
            const auto Smears = [&](const FVec& P0, const FVec& Run, const FVec& Away, float Length)
            {
                if (Length < .15f) return;
                const int32 Count = 1 + Dice.Int(0, 3);
                for (int32 I = 0; I < Count; ++I)
                {
                    const float L = Dice.Range(.06f, FMath::Min(.30f, Length * .5f));
                    const float S = Dice.Range(0.f, Length - L);
                    const float Width = Dice.Range(.006f, .030f);
                    Smear(Into.Flat, P0 + Run * S, Run, Away, Normal, L, Width, Hash(int32(Seed), I, 5, 77));
                }
            };
            if (bCutLeft && Y1 - Y0 > .1f) Smears(LeftFoot, Up, -E.Along, Y1 - Y0);
            if (bCutRight && Y1 - Y0 > .1f) Smears(RightFoot, Up, E.Along, Y1 - Y0);
            if (bHead && B - A > .1f && bCutHead) Smears(HeadStart, E.Along, Up, B - A);
        }

        // ---------- torn paper ----------

        /**
         * The edge of the intact paper on a stripped drop: two or three tongues, white base paper beside the tear, the top
         * curling off the wall, and what the scraper has not reached at the floor and under the ceiling. The print is the
         * wall's own material, so its pattern runs on.
         */
        void Tear(FParts& Into, const FSeam& Seam, float Y0, float Y1, uint32 Seed, bool bToCeiling, bool bToFloor, float Room)
        {
            FDice Dice(Seed);
            const float Length = Y1 - Y0;
            Room = FMath::Max(.012f, Room);
            struct FTongue { float At, Width, Reach; };
            TArray<FTongue, TInlineAllocator<3>> Tongues;
            Tongues.SetNum(2 + Dice.Int(0, 2));
            for (FTongue& Tongue : Tongues)
            {
                Tongue.At = Dice.Range(.15f, FMath::Max(.2f, Length - .25f));
                Tongue.Width = Dice.Range(.03f, .08f);
                Tongue.Reach = Dice.Range(.04f, .15f);
            }
            const float Curl = bToCeiling ? Dice.Range(.015f, .025f) : 0.f;
            const auto Depth = [&](float S)
            {
                float D = .014f + .008f * Noise(Seed, S / .17f) + .004f * Noise(Seed + 11, S / .045f) + .0015f * Noise(Seed + 23, S / .011f);
                for (const FTongue& Tongue : Tongues)
                {
                    const float X = (S - Tongue.At) / Tongue.Width;
                    D += Tongue.Reach * FMath::Exp(-X * X * (X > 0.f ? 2.2f : .30f));
                }
                return FMath::Clamp(D, .005f, Room);
            };
            const auto Lift = [&](float S, float Across)
            {
                const float Q = (S - (Length - .10f)) / .10f;
                return Curl <= 0.f || Q <= 0.f ? 0.f : Curl * Q * Q * FMath::Clamp(Across / .03f, 0.f, 1.f);
            };
            const auto Facing = [&](float S, float Across)
            {
                const float Here = Lift(S, Across);
                if (Here <= 0.f) return Seam.Normal;
                constexpr float E = .002f;
                return (Seam.Normal - Up * ((Here - Lift(S - E, Across)) / E) - Seam.Into * ((Lift(S, Across + E) - Here) / E)).GetSafeNormal();
            };
            FRibbon Print{Into.Flat, EFinish::Paper}, Lip{Into.Flat, EFinish::Backing}, Back{Into.Flat, EFinish::Backing};
            const int32 Steps = FMath::Max(2, FMath::CeilToInt32(Length / Step(.0045f)));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float S = Length * I / Steps, Y = Y0 + S, D = Depth(S);
                const float Slope = (Depth(FMath::Min(Length, S + .003f)) - Depth(FMath::Max(0.f, S - .003f))) / .006f;
                const float NU = 1.f / FMath::Sqrt(1.f + Slope * Slope), NY = -Slope * NU;
                const FVec A = Seam.At(-.003f, Y, PrintOff + Lift(S, 0.f)), B = Seam.At(D, Y, PrintOff + Lift(S, D));
                const FVec Normal = Facing(S, D);
                Print.Add(A, B, Normal);
                if (!bReduced)
                {
                    const float Width = LipWidth(Seed + 37, S);
                    Lip.Add(Seam.At(D - .0015f * NU, Y - .0015f * NY, LipOff + Lift(S, D)),
                        Seam.At(D + Width * NU, Y + Width * NY, LipOff + Lift(S, D + Width)), Normal);
                }
                if (Curl > 0.f && S > Length - .115f) Back.Add(A, B, -Normal);
            }
            if (bToFloor && Room > .08f && Dice.Next() < .8f)
            {
                FRemnant Rest;
                Rest.Height = Dice.Range(.25f, FMath::Min(.85f, Length * .4f));
                Rest.Width = FMath::Min(Room, Dice.Range(.18f, .55f));
                Rest.Power = Dice.Range(.7f, 2.2f);
                Rest.Seed = Seed + 201;
                AddRemnant(Into.Flat, Seam, Rest, 1.f, Y0);
            }
            if (bToCeiling && Room > .08f && Dice.Next() < .65f)
            {
                // The paper trimmed into the ceiling line comes off last, often as one long strip.
                const bool bLong = Dice.Next() < .6f;
                FRemnant Rest;
                Rest.Width = FMath::Min(Room, bLong ? Dice.Range(.45f, .70f) : Dice.Range(.14f, .42f));
                Rest.Height = bLong ? Dice.Range(.06f, .22f) : Dice.Range(.07f, .30f);
                Rest.Power = bLong ? Dice.Range(2.2f, 4.f) : Dice.Range(.6f, 1.8f);
                Rest.Seed = Seed + 211;
                if (AddRemnant(Into.Flat, Seam, Rest, -1.f, Y1) && Rest.Width > .10f && Dice.Next() < .6f && !bReduced)
                {
                    const float Width = FMath::Min(Dice.Range(.05f, .10f), Rest.Width * .5f);
                    const float U = Dice.Range(.01f, Rest.Width * .55f - Width * .2f);
                    // It hangs from the patch along its whole width; where the patch is longer the strip lies on it.
                    float Patch = MAX_flt;
                    for (int32 I = 0; I <= 4; ++I) Patch = FMath::Min(Patch, Rest.At(U + Width * I / 4.f));
                    const float Y = Y1 - Patch + .006f;
                    if (Y < Y1 - .02f && !NearDoor(Seam.At(U + Width * .5f, Y, 0.f), .35f))
                    {
                        const float Hanging = Dice.Range(.10f, .30f);
                        Hang(Into.Loose, Seam, U, Y, Width, FMath::Min(Hanging, FMath::Max(.05f, Y - Y0 - .05f) * .8f), Dice);
                    }
                }
            }
        }

        /** A ragged patch along the floor or the ceiling, highest at the seam. */
        struct FRemnant
        {
            uint32 Seed = 0;
            float Height = 0.f, Width = 0.f, Power = 1.f;

            float At(float U) const
            {
                const float Shape = 1.f - FMath::Pow(FMath::Clamp(U / Width, 0.f, 1.f), Power);
                const float Rough = .03f * Noise(Seed, U / .11f) + .011f * Noise(Seed + 3, U / .03f) + .004f * Noise(Seed + 7, U / .008f);
                return FMath::Max(0.f, Height * Shape + Rough * FMath::Clamp(Shape * 4.f, 0.f, 1.f));
            }
        };

        bool AddRemnant(FMesh& Mesh, const FSeam& Seam, const FRemnant& Rest, float Way, float Base) const
        {
            if (Rest.Width < .03f || Rest.Height < .02f) return false;
            FRibbon Print{Mesh, EFinish::Paper}, Lip{Mesh, EFinish::Backing};
            const int32 Steps = FMath::Max(4, FMath::CeilToInt32((Rest.Width + .003f) / Step(.004f)));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float U = -.003f + (Rest.Width + .003f) * I / Steps, H = Rest.At(U), Y = Base + Way * H;
                const float Slope = (Rest.At(FMath::Min(Rest.Width, U + .003f)) - Rest.At(FMath::Max(0.f, U - .003f))) / .006f;
                const float Scale = 1.f / FMath::Sqrt(1.f + Slope * Slope), NU = -Slope * Scale, NY = Way * Scale;
                Print.Add(Seam.At(U, Base, PrintOff), Seam.At(U, Y, PrintOff), Seam.Normal);
                if (bReduced) continue;
                const float Width = LipWidth(Rest.Seed + 41, U) * FMath::Clamp(H / .01f, 0.f, 1.f);
                Lip.Add(Seam.At(U - .0015f * NU, Y - .0015f * NY, LipOff), Seam.At(U + Width * NU, Y + Width * NY, LipOff), Seam.Normal);
            }
            return true;
        }

        /** A strip peeled down from the ceiling and left hanging, its foot rolled so that the white back shows. */
        void Hang(FMesh& Mesh, const FSeam& Seam, float U0, float Y0, float Width, float Length, FDice& Dice) const
        {
            if (Length < .06f) return;
            const float Swing = Dice.Range(.26f, .70f);
            const float Radius = Dice.Range(.010f, .017f);
            const float Roll = Dice.Range(2.3f, 3.5f);
            const float Bow = Dice.Range(.002f, .008f);
            const float Twist = Dice.Range(-.35f, .35f);
            const float Total = Length + Radius * Roll;
            constexpr int32 Columns = 6;
            const int32 Rows = FMath::CeilToInt32(Total / .008f);
            struct FPoint { FVec At, Front; FVector2f Metres; };
            TArray<FPoint> Points;
            Points.SetNum((Columns + 1) * (Rows + 1));
            const auto Point = [&](int32 I, int32 J) -> FPoint& { return Points[I * (Rows + 1) + J]; };
            // The print keeps the place it had on the wall, in the same frame as the shader's world projection.
            const FVec Level(Seam.Normal.Z, 0.f, -Seam.Normal.X);
            const FVec World(Origin.x * Cell, 0.f, Origin.y * Cell);
            for (int32 I = 0; I <= Columns; ++I)
            {
                const float Q = I / float(Columns), K = Swing * (1.f + Twist * (Q - .5f)), Belly = 4.f * Q * (1.f - Q);
                const auto Angle = [&](float P) { return P <= Length ? K * FMath::Pow(P / Length, 1.6f) : K + (P - Length) / Radius; };
                FVec Offset = FVec::ZeroVector;
                float Before = 0.f;
                for (int32 J = 0; J <= Rows; ++J)
                {
                    const float P = Total * J / Rows;
                    const float Middle = Angle((P + Before) * .5f), Here = Angle(P);
                    Offset += (Seam.Normal * FMath::Sin(Middle) - Up * FMath::Cos(Middle)) * (P - Before);
                    Before = P;
                    FPoint& Into = Point(I, J);
                    Into.Front = Up * FMath::Sin(Here) + Seam.Normal * FMath::Cos(Here);
                    Into.At = Seam.At(U0 + Width * Q, Y0, PrintOff + .0004f) + Offset +
                        Into.Front * (Bow * Belly * FMath::Clamp(P / (Length * .5f), 0.f, 1.f));
                    const FVec Flat = Seam.At(U0 + Width * Q, Y0 - P, 0.f) + World;
                    Into.Metres = {Flat | Level, Flat.Y};
                }
            }
            for (int32 J = 0; J < Rows; ++J)
                for (int32 I = 0; I < Columns; ++I)
                {
                    const FPoint &A = Point(I, J), &B = Point(I + 1, J), &C = Point(I + 1, J + 1), &D = Point(I, J + 1);
                    const FVec Normal = (A.Front + B.Front + C.Front + D.Front).GetSafeNormal(), Skin = Normal * .0002f;
                    Mesh.Quad(EFinish::Peel, A.At + Skin, B.At + Skin, C.At + Skin, D.At + Skin, Normal, A.Metres, B.Metres, C.Metres, D.Metres);
                    Mesh.Quad(EFinish::Backing, A.At - Skin, B.At - Skin, C.At - Skin, D.At - Skin, -Normal, A.Metres, B.Metres, C.Metres, D.Metres);
                }
        }

        /** Paper still stuck in the middle of a stripped drop. */
        void Islands(FParts& Into, const FVec& Plane, const FVec& Along, const FVec& Normal, float Lo, float Hi, float Y0, float Y1,
            int32 Line, FIntPoint Key, uint32 Seed) const
        {
            if (Hi - Lo < .08f || Y1 - Y0 < .12f) return;
            FDice Dice(Seed);
            const int32 Wanted = 1 + Dice.Int(0, 3);
            struct FPlaced { float U, Y, Width, Height; };
            TArray<FPlaced, TInlineAllocator<3>> Placed;
            for (int32 Try = 0; Try < Wanted * 3 && Placed.Num() < Wanted; ++Try)
            {
                const float Rx = Dice.Range(.03f, FMath::Min(.13f, (Hi - Lo) * .5f));
                const float Ry = FMath::Min(Rx * Dice.Range(.7f, 2.2f), (Y1 - Y0) * .5f);
                const float U = Dice.Range(Lo + Rx, Hi - Rx);
                const float Y = Dice.Range(Y0 + Ry, Y1 - Ry);
                if (Hi - Lo < 2.f * Rx || Y1 - Y0 < 2.f * Ry) continue;
                if (Placed.ContainsByPredicate([&](const FPlaced& P)
                    { return FMath::Abs(P.U - U) < P.Width + Rx + .03f && FMath::Abs(P.Y - Y) < P.Height + Ry + .03f; })) continue;
                Placed.Add({U, Y, Rx * 1.25f, Ry * 1.25f});
                Island(Into.Flat, Plane + Along * U + Up * Y, Along, Normal, Rx, Ry, Hash(MapSeed, Line * 17 + Try, Key.X, Key.Y));
            }
        }

        static void Island(FMesh& Mesh, const FVec& Centre, const FVec& Along, const FVec& Normal, float Rx, float Ry, uint32 Seed)
        {
            FDice Dice(Seed);
            constexpr int32 Count = 56;
            struct FTongue { float Angle, Width, Reach; };
            TArray<FTongue, TInlineAllocator<2>> Tongues;
            Tongues.SetNum(1 + Dice.Int(0, 2));
            for (FTongue& Tongue : Tongues)
            {
                Tongue.Angle = Dice.Range(0.f, UE_TWO_PI);
                Tongue.Width = Dice.Range(.12f, .35f);
                Tongue.Reach = Dice.Range(.25f, .7f);
            }
            const int32 Hub = Mesh.Vertex(Centre + Normal * PrintOff, Normal);
            FRibbon Lip{Mesh, EFinish::Backing};
            for (int32 I = 0; I <= Count; ++I)
            {
                const int32 Turn = I % Count;
                const float Angle = UE_TWO_PI * Turn / Count;
                float K = 1.f + .22f * Noise(Seed, Angle * 2.2f) + .09f * Noise(Seed + 7, Angle * 7.f) + .035f * Noise(Seed + 13, Angle * 23.f);
                for (const FTongue& Tongue : Tongues)
                    K += Tongue.Reach * FMath::Exp(-FMath::Square(FMath::FindDeltaAngleRadians(Angle, Tongue.Angle) / Tongue.Width));
                const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
                const FVec Rim = Centre + (Along * (C * Rx) + Up * (S * Ry)) * FMath::Max(.35f, K);
                const FVec Outward = (Along * (C * Ry) + Up * (S * Rx)).GetSafeNormal();
                const int32 Corner = Mesh.Vertex(Rim + Normal * PrintOff, Normal);
                Lip.Last = I > 0 ? Lip.Last : INDEX_NONE;
                Lip.Add(Rim - Outward * .0015f + Normal * LipOff, Rim + Outward * LipWidth(Seed + 37, Turn * .013f) + Normal * LipOff, Normal);
                if (I > 0) Mesh.Triangle(EFinish::Paper, Hub, Corner - 3, Corner);
            }
        }

        /** Paper cut out round a new frame: ragged, a few longer nicks, white base paper beside it. */
        void CutLine(FMesh& Mesh, const FVec& P0, const FVec& Run, const FVec& Into, const FVec& Normal, float Length, uint32 Seed) const
        {
            if (Length < .02f) return;
            FDice Dice(Seed);
            struct FNick { float At, Width, Reach; };
            TArray<FNick, TInlineAllocator<4>> Nicks;
            Nicks.SetNum(2 + Dice.Int(0, 3));
            for (FNick& Nick : Nicks)
            {
                Nick.At = Dice.Range(0.f, Length);
                Nick.Width = Dice.Range(.02f, .08f);
                Nick.Reach = Dice.Range(.015f, .040f);
            }
            FRibbon Print{Mesh, EFinish::Paper}, Lip{Mesh, EFinish::Backing};
            const int32 Steps = FMath::Max(2, FMath::CeilToInt32(Length / Step(.0045f)));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float S = Length * I / Steps;
                float D = .010f + .007f * Noise(Seed, S / .12f) + .004f * Noise(Seed + 3, S / .035f) + .0015f * Noise(Seed + 9, S / .01f);
                for (const FNick& Nick : Nicks)
                {
                    const float X = (S - Nick.At) / Nick.Width;
                    D += Nick.Reach * FMath::Exp(-X * X * (X > 0.f ? 2.2f : .4f));
                }
                D = FMath::Clamp(D, .003f, .045f);
                const FVec P = P0 + Run * S;
                Print.Add(P - Into * .003f + Normal * PrintOff, P + Into * D + Normal * PrintOff, Normal);
                if (!bReduced)
                    Lip.Add(P + Into * (D - .001f) + Normal * LipOff, P + Into * (D + LipWidth(Seed + 37, S)) + Normal * LipOff, Normal);
            }
        }

        // ---------- paint and filler ----------

        static void CoatOver(FMesh& Mesh, EFinish Finish, const FVec& P0, const FVec& Run, const FVec& Into, const FVec& Normal,
            float Length, uint32 Seed, float Mean, float Swing, float Wave)
        {
            if (Length < .02f) return;
            FRibbon Coat{Mesh, Finish};
            const int32 Steps = FMath::Max(2, FMath::CeilToInt32(Length / .008f));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float S = Length * I / Steps;
                const float D = FMath::Clamp(Mean + Swing * Noise(Seed, S / Wave) + Swing * .35f * Noise(Seed + 3, S / (Wave * .2f)),
                    .004f, Mean + Swing * 1.4f);
                const FVec P = P0 + Run * S + Normal * CoatOff;
                Coat.Add(P - Into * .004f, P + Into * D, Normal);
            }
        }

        static void Smear(FMesh& Mesh, const FVec& P0, const FVec& Run, const FVec& Away, const FVec& Normal, float Length, float Width, uint32 Seed)
        {
            FRibbon Coat{Mesh, EFinish::Compound};
            const int32 Steps = FMath::Max(2, FMath::CeilToInt32(Length / .006f));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float S = Length * I / Steps;
                const float Shape = FMath::Clamp(FMath::Sin(UE_PI * FMath::Clamp(S / Length, 0.f, 1.f)), 0.f, 1.f);
                const float D = FMath::Max(.0005f, Width * FMath::Pow(Shape, .6f) * (1.f + .35f * Noise(Seed, S / .05f)));
                const FVec P = P0 + Run * S + Normal * (PrintOff + .0012f);
                Coat.Add(P - Away * .006f, P + Away * D, Normal);
            }
        }

        static void Feather(FMesh& Mesh, const FVec& P0, const FVec& Run, const FVec& Into, const FVec& Normal, float Length, uint32 Seed)
        {
            if (Length < .02f) return;
            FRibbon Coat{Mesh, EFinish::Compound};
            const int32 Steps = FMath::Max(2, FMath::CeilToInt32(Length / .008f));
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float S = Length * I / Steps;
                const float D = FMath::Clamp(.018f + .014f * Noise(Seed, S / .22f) + .006f * Noise(Seed + 3, S / .05f), .004f, .040f);
                const FVec P = P0 + Run * S + Normal * CoatOff;
                Coat.Add(P - Into * .004f, P + Into * D, Normal);
            }
        }

        // ---------- arches ----------

        /** A border arch still without its casing: primed board and bare metal beads on the Level 0 side. */
        void Reveal(const FEdge& E)
        {
            if (E.Kind != EdgeKind::Arch || IsOffice(E.A) == IsOffice(E.B) || !Renovated(E.A, E.B)) return;
            const bool bLevel0A = IsLevel0(E.A);
            FParts& Into = At(bLevel0A ? E.A : E.B);
            constexpr float Board = .003f;
            const FVec Through = E.Across * WallThick;
            const auto Liner = [&](const FVec& Centre, const FVec& Size) { Into.Flat.Box(EFinish::Primer, Centre, Size); };
            for (const float U : {E.Lo + Board * .5f, E.Hi - Board * .5f})
                Liner(E.Start + E.Along * U + Up * (E.Top * .5f), E.Along * Board + Through + Up * E.Top);
            Liner(E.Start + E.Along * ((E.Lo + E.Hi) * .5f) + Up * (E.Top - Board * .5f), E.Along * (E.Hi - E.Lo) + Through + Up * Board);

            const float Lo = E.Lo + Board, Hi = E.Hi - Board, Top = E.Top - Board;
            const FVec Normal = E.Across * (bLevel0A ? -1.f : 1.f), Face = E.Start + Normal * WallHalf;
            Bead(Into.Trim, Face + E.Along * Lo, Up, -E.Along, Normal, Top);
            Bead(Into.Trim, Face + E.Along * Hi, Up, E.Along, Normal, Top);
            Bead(Into.Trim, Face + E.Along * Lo + Up * Top, E.Along, Up, Normal, Hi - Lo);
        }

        /** A galvanised corner bead: 30 mm flanges on both faces and a round nose over the corner. */
        static void Bead(FMesh& Mesh, const FVec& Corner, const FVec& Run, const FVec& Away, const FVec& Normal, float Length)
        {
            constexpr float Proud = .0035f;
            TArray<FVector2f, TInlineAllocator<13>> Section{{.030f, 0.f}, {.030f, Proud}, {.008f, Proud}};
            for (int32 I = 0; I <= 6; ++I)
            {
                const float Angle = UE_HALF_PI * (1.f + I / 6.f);
                Section.Add({Proud * FMath::Cos(Angle), Proud * FMath::Sin(Angle)});
            }
            Section.Append({{-Proud, -.008f}, {-Proud, -.030f}, {0.f, -.030f}});
            float Metres = 0.f;
            for (int32 I = 0; I + 1 < Section.Num(); ++I)
            {
                const FVector2f A = Section[I], B = Section[I + 1];
                const float Size = (B - A).Size();
                const FVector2f Along = (B - A) / Size;
                FVec Facing = (Away * Along.Y - Normal * Along.X).GetSafeNormal();
                if ((Facing | (Away * (A.X - .002f) + Normal * (A.Y + .002f))) < 0.f) Facing = -Facing;
                const FVec P = Corner + Away * A.X + Normal * A.Y, Q = Corner + Away * B.X + Normal * B.Y;
                Mesh.Quad(EFinish::Metal, P, Q, Q + Run * Length, P + Run * Length, Facing,
                    {Metres, 0.f}, {Metres + Size, 0.f}, {Metres + Size, Length}, {Metres, Length});
                Metres += Size;
            }
        }

        // ---------- the foot of a run: tools, scraps, tape ----------

        static const FKit& Pick(EStage Stage, FDice& Dice, const FKit* Not)
        {
            for (int32 Try = 0; Try < 3; ++Try)
            {
                const float R = Dice.Next();
                const FKit& Kit = Stage == EStage::Fresh ? (R < .55f ? PaintTray : DropCloth)
                    : Stage == EStage::Primer ? (R < .40f ? PaintTray : R < .65f ? Bucket : R < .80f ? DropCloth : R < .90f ? TileBox : StepStool)
                    : (R < .50f ? StepStool : R < .80f ? Bucket : TileBox);
                if (&Kit != Not) return Kit;
            }
            return Bucket;
        }

        void DressFoot(const FEdge& E, const FFace& Face, bool bSideB)
        {
            if (!Face.bLevel0 || !Face.bBand) return;
            const FVec Normal = E.Across * (bSideB ? 1.f : -1.f), Plane = E.Start + Normal * WallHalf;
            FDice Dice(Face.Hash ^ Hash(E.A.x, E.A.y, E.bNorth ? 1 : 0, bSideB ? 3 : 5));
            const float Ceiling = Map.Ceiling(Face.Room);
            FParts& Into = At(Face.Room);
            const auto OnWall = [&](float U0, float U1)
            {
                if (U0 < WallHalf + .05f || U1 > Cell - WallHalf - .05f) return false;
                return E.Kind == EdgeKind::Wall || U1 <= E.Lo - .02f || U0 >= E.Hi + .02f;
            };
            const auto Clear = [&](float U0, float U1)
            {
                return !Face.KeepOut.ContainsByPredicate([&](const FSpan& K) { return U1 > K.From - 1.f && U0 < K.To + 1.f; });
            };

            int32 Wanted = 0;
            if (Face.DistanceOf(0) <= 2 || Face.DistanceOf(3) <= 2) Wanted = Dice.Next() < .45f ? 2 : 1;
            const bool bFloorFree = !bReduced && !Furnished(Face.Room);
            if (!bFloorFree) Wanted = 0;
            const FKit* First = nullptr;
            for (int32 Tool = 0; Tool < Wanted; ++Tool)
                for (int32 Try = 0; Try < 10; ++Try)
                {
                    // The gear fits the state of the drop it stands at.
                    const int32 K = Dice.Int(0, 4);
                    if (Face.DistanceOf(K) > 2) continue;
                    const FKit& Kit = Pick(Face.At(K), Dice, First);
                    const float Half = Kit.Width * .5f, Reach = Half + Kit.Aside;
                    float U = K * Drop + Dice.Range(Half + .02f, Drop - Half - .02f);
                    if (!OnWall(U - Reach, U + Reach) || !Clear(U - Half, U + Half))
                    {
                        // Slide it to the nearest spot on this wall that is a metre clear of every opening.
                        TArray<float, TInlineAllocator<12>> Spots{WallHalf + .06f + Reach, Cell - WallHalf - .06f - Reach};
                        for (const FSpan& Opening : Face.KeepOut)
                        {
                            Spots.Add(Opening.From - 1.01f - Half);
                            Spots.Add(Opening.To + 1.01f + Half);
                        }
                        float Nearest = MAX_flt, Found = U;
                        for (const float Spot : Spots)
                        {
                            const int32 At = FMath::FloorToInt32(Spot / Drop);
                            if (At < 0 || At > 3 || Face.DistanceOf(At) > 2 || !OnWall(Spot - Reach, Spot + Reach) ||
                                !Clear(Spot - Half, Spot + Half) || FMath::Abs(Spot - U) >= Nearest) continue;
                            Nearest = FMath::Abs(Spot - U);
                            Found = Spot;
                        }
                        if (Nearest == MAX_flt) continue;
                        U = Found;
                    }
                    if (Kit.Height > Ceiling - .1f) continue;
                    const FVec P = Plane + E.Along * U + Normal * (Kit.Gap + Kit.Depth * .5f);
                    const float HalfX = (E.bNorth ? Kit.Width : Kit.Depth) * .5f + .04f, HalfZ = (E.bNorth ? Kit.Depth : Kit.Width) * .5f + .04f;
                    const FArea Space{P.X - HalfX, P.Z - HalfZ, P.X + HalfX, P.Z + HalfZ};
                    const float AsideX = E.bNorth ? Kit.Aside : 0.f, AsideZ = E.bNorth ? 0.f : Kit.Aside;
                    const FVec Ahead = Normal * Kit.Ahead;
                    const FArea Whole{Space.X0 - AsideX + FMath::Min(0.f, Ahead.X), Space.Z0 - AsideZ + FMath::Min(0.f, Ahead.Z),
                        Space.X1 + AsideX + FMath::Max(0.f, Ahead.X), Space.Z1 + AsideZ + FMath::Max(0.f, Ahead.Z)};
                    if (Taken.ContainsByPredicate([&](const FArea& T) { return T.Touches(Whole); }) || InDoorSweep(Space)) continue;
                    Taken.Add(Whole);
                    Tools.Add({Kit.Name, P, FMath::RadiansToDegrees(FMath::Atan2(Normal.X, Normal.Z)) + Dice.Range(-7.f, 7.f)});
                    Out.ToolSpace.push_back({Space.X0, Space.Z0, Space.X1, Space.Z1, 0.f, Kit.Height + .02f});
                    First = &Kit;
                    break;
                }

            // Scraps under the stripped drops.
            for (int32 K = 0; K <= 3 && bFloorFree; ++K)
            {
                if (Face.At(K) != EStage::Stripped) continue;
                const int32 Count = 1 + Dice.Int(0, 3);
                for (int32 I = 0; I < Count; ++I)
                {
                    const float U = K * Drop + Dice.Range(.08f, Drop - .08f);
                    if (!OnWall(U - .05f, U + .05f) && E.Kind != EdgeKind::Wall) continue;
                    // The bare slab beside a crossing lies lower than the carpet.
                    if (Face.KeepOut.ContainsByPredicate([&](const FSpan& O) { return FMath::Abs(O.To - O.From) < 1.e-4f && FMath::Abs(U - O.From) < .75f; })) continue;
                    const FVec P = Plane + E.Along * U + Normal * Dice.Range(.04f, .45f);
                    if (NearDoor(P, .12f)) continue;
                    FScrap Scrap = Torn(P, Dice);
                    Scrap.Room = Face.Room;
                    Scrap.Foot = Plane;
                    Scrap.Along = E.Along;
                    Scrap.KeepOff(Plane, Normal);
                    Scraps.Add(Scrap);
                }
            }

            // Masking tape between fresh paint and primer.
            for (int32 M = 1; M <= 3 && !bReduced; ++M)
            {
                const EStage Before = Face.At(M - 1), After = Face.At(M);
                if (!((Before == EStage::Fresh && After == EStage::Primer) || (After == EStage::Fresh && Before == EStage::Primer))) continue;
                const float U = M * Drop;
                if (!OnWall(U - .03f, U + .03f)) continue;
                const float FreshSide = Before == EStage::Fresh ? -1.f : 1.f;
                const int32 Pieces = 2 + Dice.Int(0, 2);
                for (int32 I = 0; I < Pieces; ++I)
                {
                    const float Y = Dice.Range(.25f, Ceiling - .5f);
                    const float Length = Dice.Range(.12f, .38f);
                    const float Lean = FMath::DegreesToRadians(Dice.Range(-2.f, 2.f));
                    constexpr float Width = .048f;
                    const FVec Centre = Plane + E.Along * (U - FreshSide * .012f) + Up * (Y + Length * .5f) + Normal * (TapeOff + .0003f * I);
                    const FVec Run = (Up * FMath::Cos(Lean) + E.Along * FMath::Sin(Lean)) * (Length * .5f), Across = E.Along * (Width * .5f);
                    Into.Trim.Quad(EFinish::Tape, Centre - Run - Across, Centre - Run + Across, Centre + Run + Across, Centre + Run - Across,
                        Normal, {0.f, 0.f}, {Width, 0.f}, {Width, Length}, {0.f, Length});
                }
            }
        }

        static FScrap Torn(const FVec& P, FDice& Dice)
        {
            FScrap Scrap;
            Scrap.At = P;
            Scrap.Width = Dice.Range(.06f, .20f);
            Scrap.Length = Dice.Range(.05f, .16f);
            const float Yaw = Dice.Range(0.f, UE_TWO_PI);
            Scrap.Ax = FVec(FMath::Cos(Yaw), 0.f, FMath::Sin(Yaw));
            Scrap.Az = FVec(-Scrap.Ax.Z, 0.f, Scrap.Ax.X);
            Scrap.Radius = Dice.Range(.025f, .08f);
            Scrap.bFlip = Dice.Next() < .5f;
            const float PrintU = Dice.Range(0.f, 3.f);
            Scrap.Print = FVector2f(PrintU, Dice.Range(.2f, 2.2f));
            return Scrap;
        }

        /** Once everything else stands there: a scrap lies beside it and beside the other scraps, not through them. */
        void LayScraps()
        {
            for (FScrap& Scrap : Scraps)
            {
                const FVec Found = Scrap.At;
                for (const float Slide : {0.f, .1f, -.1f, .2f, -.2f, .3f, -.3f})
                {
                    Scrap.At = Found + Scrap.Along * Slide;
                    Scrap.KeepInCell();
                    const FArea Space = Scrap.Space();
                    const FBox2D Below(FVector2D(Space.Z0, Space.X0) * 100., FVector2D(Space.Z1, Space.X1) * 100.);
                    if (Taken.ContainsByPredicate([&](const FArea& Other) { return Other.Touches(Space); }) ||
                        Uncarpeted.ContainsByPredicate([&](const FBox2D& Bare) { return Bare.Intersect(Below); }) || InDoorSweep(Space)) continue;
                    Taken.Add(Space);
                    Lay(At(Scrap.Room).Loose, Scrap);
                    break;
                }
            }
            Scraps.Reset();
        }

        static void Lay(FMesh& Mesh, const FScrap& Scrap)
        {
            constexpr int32 Columns = FScrap::Columns, Rows = FScrap::Rows;
            // Each corner has one normal for all the cells round it; flat cells showed as a chequered sheet. It turns over with the curl, or
            // the two sides of the paper would change places at the crest.
            for (const bool bUnder : {false, true})
            {
                const int32 First = Mesh.Vertices.Num();
                for (int32 I = 0; I <= Columns; ++I)
                    for (int32 J = 0; J <= Rows; ++J)
                    {
                        const FVec Side = Scrap.Point(FMath::Min(I + 1, Columns), J) - Scrap.Point(FMath::Max(I - 1, 0), J);
                        const FVec Rise = Scrap.Point(I, FMath::Min(J + 1, Rows)) - Scrap.Point(I, FMath::Max(J - 1, 0));
                        const FVec Normal = (Rise ^ Side).GetSafeNormal(1.e-12f);
                        Mesh.Vertices.Add({Scrap.Point(I, J) - Normal * (bUnder ? .0003f : 0.f), bUnder ? -Normal : Normal,
                            Scrap.Print + FVector2f(Scrap.Width * I / Columns, Scrap.Length * J / Rows), Side.GetSafeNormal(1.e-12f), -Scrap.Az});
                    }
                const EFinish Finish = Scrap.bFlip != bUnder ? EFinish::Backing : EFinish::Scrap;
                const auto Corner = [First](int32 I, int32 J) { return First + I * (Rows + 1) + J; };
                for (int32 I = 0; I < Columns; ++I)
                    for (int32 J = 0; J < Rows; ++J)
                    {
                        Mesh.Triangle(Finish, Corner(I, J), Corner(I + 1, J), Corner(I + 1, J + 1));
                        Mesh.Triangle(Finish, Corner(I, J), Corner(I + 1, J + 1), Corner(I, J + 1));
                    }
            }
        }

        // ---------- floor and ceiling of a crossing cell ----------

        TArray<FCrossing, TInlineAllocator<4>> CrossingsOf(GridCoord P) const
        {
            TArray<FCrossing, TInlineAllocator<4>> Result;
            if (!IsLevel0(P) || Map.Topology.Special(P)) return Result;
            const GridCoord Around[] = {{P.x, P.y - 1}, {P.x, P.y + 1}, {P.x - 1, P.y}, {P.x + 1, P.y}};
            for (int32 Side = 0; Side < 4; ++Side)
            {
                const GridCoord Other = Around[Side];
                if (!IsOffice(Other) || Map.Topology.Special(Other)) continue;
                const EdgeKind Kind = EdgeOf(P, Other);
                if ((!Passable(Kind) && Kind != EdgeKind::Door) || !Renovated(P, Other)) continue;
                FSpan Opening{0.f, Cell};
                if (Kind == EdgeKind::Arch) Opening = Map.Arch(Side == 0 || Side == 2 ? Other : P, Side <= 1);
                else if (Kind == EdgeKind::Door) Opening = {(Cell - DoorWidth) * .5f, (Cell + DoorWidth) * .5f};
                Result.Add({Side, Kind, Opening.From, Opening.To, Other});
            }
            return Result;
        }

        void AddSlab(ESlab Kind, const FVec& Centre, const FVec& Size)
        {
            Slabs[int32(Kind)].Emplace(FQuat::Identity, FVector(Axes(Centre)) * 100., FVector(Axes(Size)));
        }

        /** Where the carpet is cut back at each of the crossings, in metres from the cell's corner. */
        TArray<FArea, TInlineAllocator<4>> BareStrips(GridCoord P, TConstArrayView<FCrossing> Crossings) const
        {
            TArray<FArea, TInlineAllocator<4>> Bare;
            for (const FCrossing& X : Crossings)
            {
                const bool bAlongX = X.Side <= 1;
                float A0 = X.Lo, A1 = X.Hi;
                if (X.Kind == EdgeKind::Open)
                {
                    // Across the whole corridor, up to its side walls.
                    const auto Walled = [&](int32 Way)
                    {
                        const auto Beside = [&](GridCoord Q) { return bAlongX ? GridCoord{Q.x + Way, Q.y} : GridCoord{Q.x, Q.y + Way}; };
                        return EdgeOf(P, Beside(P)) != EdgeKind::Open || EdgeOf(X.Other, Beside(X.Other)) != EdgeKind::Open;
                    };
                    if (Walled(-1)) A0 = WallHalf;
                    if (Walled(1)) A1 = Cell - WallHalf;
                }
                const float D0 = X.Side == 0 || X.Side == 2 ? 0.f : Cell - StripDepth;
                Bare.Add(bAlongX ? FArea{A0, D0, A1, D0 + StripDepth, 1} : FArea{D0, A0, D0 + StripDepth, A1, 1});
            }
            return Bare;
        }

        void NoteBare(GridCoord P, const FArea& Strip)
        {
            const FVec Local = Corner(P);
            Uncarpeted.Emplace(FVector2D(Local.Z + Strip.Z0, Local.X + Strip.X0) * 100., FVector2D(Local.Z + Strip.Z1, Local.X + Strip.X1) * 100.);
        }

        /** The far side of a wall on the rim belongs to the next chunk, which lays its floor without telling this one. */
        void NoteBareBeyond(const FEdge& E, const FFace& Face)
        {
            if (!Face.bLevel0 || MapGenerator::ChunkOf(Face.Room) == Map.Chunk.coord) return;
            for (const int32 Way : {-1, 1})
            {
                const GridCoord Beside{Face.Room.x + (E.bNorth ? Way : 0), Face.Room.y + (E.bNorth ? 0 : Way)};
                if (!IsOffice(Beside) || Map.Topology.Special(Beside) || EdgeOf(Face.Room, Beside) != EdgeKind::Open ||
                    !Renovated(Face.Room, Beside)) continue;
                const float From = Way < 0 ? 0.f : Cell - StripDepth, Reach = .3f;     // as far as anything that lies along the wall
                NoteBare(Face.Room, E.bNorth ? FArea{From, 0.f, From + StripDepth, Reach, 1} : FArea{0.f, From, Reach, From + StripDepth, 1});
            }
        }

        bool DressCell(GridCoord P, float Ceiling)
        {
            const auto Crossings = CrossingsOf(P);
            if (Crossings.IsEmpty()) return false;
            const FVec Local = Corner(P);
            FParts& Into = At(P);
            FDice Dice(Hash(MapSeed, P.x, P.y, 1117));

            const auto Bare = BareStrips(P, Crossings);
            for (const FArea& Strip : Bare) NoteBare(P, Strip);
            const TArray<FArea> Floor = Paint({0.f, 0.f, Cell, Cell, 0}, Bare);
            for (const FArea& A : Floor)
            {
                const float Top = A.Kind == 1 ? -SlabDrop : 0.f;
                AddSlab(A.Kind == 1 ? ESlab::Bare : ESlab::Carpet, Local + A.Middle((Top - FloorSlab) * .5f), A.Size(FloorSlab + Top));
            }
            for (const FArea& S : Floor)
            {
                if (S.Kind != 1 || bReduced) continue;
                for (const FArea& C : Floor)
                {
                    if (C.Kind != 0) continue;
                    const bool bWest = FMath::Abs(C.X1 - S.X0) < 1.e-4f, bEast = FMath::Abs(C.X0 - S.X1) < 1.e-4f;
                    if (bWest || bEast)
                    {
                        const float Z0 = FMath::Max(C.Z0, S.Z0), Z1 = FMath::Min(C.Z1, S.Z1);
                        if (Z1 - Z0 > .02f) Fray(Into.Flat, Local + FVec(bWest ? S.X0 : S.X1, 0.f, Z0), North, bWest ? East : -East, Z1 - Z0, Dice);
                    }
                    const bool bSouth = FMath::Abs(C.Z1 - S.Z0) < 1.e-4f, bNorthSide = FMath::Abs(C.Z0 - S.Z1) < 1.e-4f;
                    if (bSouth || bNorthSide)
                    {
                        const float X0 = FMath::Max(C.X0, S.X0), X1 = FMath::Min(C.X1, S.X1);
                        if (X1 - X0 > .02f) Fray(Into.Flat, Local + FVec(X0, 0.f, bSouth ? S.Z0 : S.Z1), East, bSouth ? North : -North, X1 - X0, Dice);
                    }
                }
            }

            // A chalk line for the new tiles, one of them loose on the strip, the rest in a stack beside it.
            TArray<FArea, TInlineAllocator<4>> Stacks;
            for (int32 Index = 0; Index < Crossings.Num(); ++Index)
            {
                const FCrossing& X = Crossings[Index];
                const FArea& Strip = Bare[Index];
                const bool bAlongX = X.Side <= 1, bFar = X.Side == 1 || X.Side == 3;
                const FVec Run = bAlongX ? East : North, In = (bAlongX ? North : East) * (bFar ? -1.f : 1.f);
                const FVec LineLocal = bFar ? (bAlongX ? North : East) * Cell : FVec::ZeroVector, Line = Local + LineLocal;
                const float S0 = bAlongX ? Strip.X0 : Strip.Z0, S1 = bAlongX ? Strip.X1 : Strip.Z1;
                const float Turn = bAlongX ? 0.f : 90.f;
                const float ChalkIn = Dice.Range(.14f, .28f);
                ChalkLine(Into.Flat, Line + Run * S0 + In * ChalkIn - Up * SlabDrop, Run, S1 - S0, Dice);
                const int32 OnStrip = X.Kind == EdgeKind::Door ? 0 : Dice.Next() < .45f ? 1 : 0;
                const int32 Stack = FMath::Min(2 + Dice.Int(0, 3), 4 - OnStrip);
                if (OnStrip > 0)
                {
                    const float Along = S1 - S0 < .9f ? (S0 + S1) * .5f : FMath::Lerp(S0 + .4f, S1 - .4f, Dice.Range(.2f, .8f));
                    // Half on the cut carpet, half over the slab, its near edge dipping onto it.
                    const FVec Centre = Line + Run * Along + In * Dice.Range(.56f, .64f);
                    const float Size = Dice.Range(2.f, 12.f);
                    const float Yaw = Size * (Dice.Next() < .5f ? -1.f : 1.f);
                    constexpr float Around = .36f;
                    const FArea InChunk{Centre.X - Around, Centre.Z - Around, Centre.X + Around, Centre.Z + Around};
                    const FArea InCell{InChunk.X0 - Local.X, InChunk.Z0 - Local.Z, InChunk.X1 - Local.X, InChunk.Z1 - Local.Z};
                    if (!NearDoor(Centre, .43f) && !Stacks.ContainsByPredicate([&](const FArea& Other) { return Other.Touches(InCell); }) &&
                        !Taken.ContainsByPredicate([&](const FArea& Other) { return Other.Touches(InChunk); }))
                    {
                        CarpetTile(Into.Loose, Centre - Up * .0012f, Yaw + Turn, Up ^ In, -1.1f);
                        Stacks.Add(InCell);
                        Taken.Add(InChunk);
                    }
                }
                if (Stack <= 0 || Furnished(P)) continue;
                TArray<FVector2f, TInlineAllocator<2>> Spots;  // along the line, into the cell
                if (X.Kind == EdgeKind::Open)
                {
                    if (S0 > .01f) Spots.Add({S0 + .35f, StripDepth + .36f});
                    if (S1 < Cell - .01f) Spots.Add({S1 - .35f, StripDepth + .36f});
                }
                else
                {
                    const float Gap = X.Kind == EdgeKind::Door ? .60f : .36f;
                    Spots.Add({S0 - Gap, WallHalf + .345f});
                    Spots.Add({S1 + Gap, WallHalf + .345f});
                }
                if (Dice.Next() < .5f && Spots.Num() == 2) Swap(Spots[0], Spots[1]);
                for (const FVector2f& Spot : Spots)
                {
                    const FVec Centre = LineLocal + Run * Spot.X + In * Spot.Y;
                    constexpr float Half = .335f, Inside = WallHalf + .01f;
                    const FArea Space{Centre.X - Half, Centre.Z - Half, Centre.X + Half, Centre.Z + Half};
                    if (Space.X0 < Inside || Space.Z0 < Inside || Space.X1 > Cell - Inside || Space.Z1 > Cell - Inside) continue;
                    const auto Hits = [&](const FArea& Other) { return Other.Touches(Space); };
                    if (Bare.ContainsByPredicate(Hits) || Stacks.ContainsByPredicate(Hits)) continue;
                    const FArea InChunk{Local.X + Space.X0, Local.Z + Space.Z0, Local.X + Space.X1, Local.Z + Space.Z1};
                    if (Taken.ContainsByPredicate([&](const FArea& Other) { return Other.Touches(InChunk); }) ||
                        InDoorSweep(InChunk) || InDoorClear(InChunk)) continue;
                    Taken.Add(InChunk);
                    Stacks.Add(Space);
                    for (int32 K = 0; K < Stack; ++K)
                        CarpetTile(Into.Loose, Local + Centre + Up * (.0072f * K + .0004f), Dice.Range(-5.f, 5.f) + Turn, East, 0.f);
                    break;
                }
            }

            FCrossing Primary = Crossings[0];
            for (const FCrossing& X : Crossings)
                if (X.Kind < Primary.Kind || (X.Kind == Primary.Kind && X.Side == 1)) Primary = X;
            DressCeiling(Into, Local, Ceiling, Primary.Side, Dice);
            return true;
        }

        /** Loops standing out of the cut carpet, drooping to the slab. */
        void Fray(FMesh& Mesh, const FVec& P0, const FVec& Run, const FVec& Outward, float Length, FDice& Dice) const
        {
            // Unity draws one number every 4 mm. Keep to that, so that everything after it lands where Unity puts it.
            const int32 Draws = FMath::Max(2, FMath::CeilToInt32(Length / .004f));
            TBitArray<TInlineAllocator<32>> Long(false, Draws + 1);
            for (int32 I = 0; I <= Draws; ++I) Long[I] = Dice.Next() < .08f;
            const uint32 Seed = uint32(P0.X * 1000.f + P0.Z * 37.f);
            const int32 Steps = FMath::Max(2, FMath::CeilToInt32(Length / Step(.004f)));
            FRibbon Edge{Mesh, EFinish::Carpet};
            for (int32 I = 0; I <= Steps; ++I)
            {
                const float S = Length * I / Steps;
                const float D = .0015f + .0035f * FMath::Abs(Noise(Seed, S / .006f)) + (Long[FMath::RoundToInt32(I * float(Draws) / Steps)] ? .003f : 0.f);
                const float Droop = SlabDrop * .55f * FMath::Clamp(D / .005f, 0.f, 1.f);
                const FVec P = P0 + Run * S;
                Edge.Add(P - Outward * .002f - Up * .0004f, P + Outward * D - Up * Droop, (Up * (D + .002f) + Outward * (Droop - .0004f)).GetSafeNormal());
            }
        }

        static void ChalkLine(FMesh& Mesh, const FVec& P0, const FVec& Run, float Length, FDice& Dice)
        {
            const FVec Side = Up ^ Run;
            for (float S = .02f; S < Length - .02f;)
            {
                const float Dash = FMath::Min(Dice.Range(.15f, .6f), Length - .02f - S);
                const float Width = Dice.Range(.003f, .006f);
                const float Off = Dice.Range(-.0008f, .0008f);
                const FVec A = P0 + Run * S + Side * (Off - Width * .5f) + Up * .0003f, B = A + Run * Dash;
                Mesh.Quad(EFinish::Chalk, A, B, B + Side * Width, A + Side * Width, Up);
                S += Dash;
                S += Dice.Range(.005f, .05f);
            }
        }

        /** One loose 0.6 m Office carpet tile, turned about the vertical and then tipped about Hinge. */
        static void CarpetTile(FMesh& Mesh, const FVec& Bottom, float Yaw, const FVec& Hinge, float Tip)
        {
            constexpr float Half = Tile * .5f, Height = .007f;
            const auto Turned = [&](const FVec& V) { return V.RotateAngleAxis(Yaw, Up).RotateAngleAxis(Tip, Hinge); };
            const FVec X = Turned(East), Y = Turned(Up), Z = Turned(North);
            const FVec Lid = Bottom + Y * Height;
            Mesh.Quad(EFinish::CarpetTile, Lid - X * Half - Z * Half, Lid + X * Half - Z * Half, Lid + X * Half + Z * Half, Lid - X * Half + Z * Half,
                Y, {0.f, 0.f}, {Tile, 0.f}, {Tile, Tile}, {0.f, Tile});
            for (const FVec& Normal : {X, -X, Z, -Z})
            {
                const FVec Along = (Normal ^ Y) * Half, Middle = Bottom + Normal * Half;
                Mesh.Quad(EFinish::CarpetTile, Middle - Along, Middle + Along, Middle + Along + Y * Height, Middle - Along + Y * Height,
                    Normal, {0.f, 0.f}, {Tile, 0.f}, {Tile, Height}, {0.f, Height});
            }
        }

        /** Along the line one tile is out, one or two are new; one of the next rows lies askew in its frame. */
        void DressCeiling(FParts& Into, const FVec& Local, float Height, int32 Side, FDice& Dice)
        {
            constexpr int32 Tiles = 5;
            constexpr float Slack = 1.e-4f;
            TArray<FArea, TInlineAllocator<25>> Slots;
            for (int32 I = 0; I < Tiles; ++I)
                for (int32 J = 0; J < Tiles; ++J)
                    Slots.Add({I * Tile, J * Tile, I * Tile + Tile, J * Tile + Tile});
            // The cell's lamp: two square ones on tiles (2, 1) and (2, 3), or a long one over the middle of them.
            const FArea Lamp = Height < TallCeiling - .01f ? FArea{1.2f, .6f, 1.8f, 2.4f} : FArea{1.2f, 1.2f, 1.8f, 2.4f};
            const bool bAlongX = Side <= 1, bFar = Side == 1 || Side == 3;
            const auto Row = [&](float D0, float D1)
            {
                if (bFar) Swap(D0 = Cell - D0, D1 = Cell - D1);
                return bAlongX ? FArea{0.f, D0, Cell, D1} : FArea{D0, 0.f, D1, Cell};
            };
            const FArea Band = Row(0.f, Tile), Next = Row(Tile, 3.f * Tile);
            const auto InnerX = [](const FArea& S) { return S.X0 > .3f && S.X1 < Cell - .3f; };
            const auto InnerZ = [](const FArea& S) { return S.Z0 > .3f && S.Z1 < Cell - .3f; };
            const auto Free = [&](const FArea& S, const FArea& Within) { return S.Touches(Within, Slack) && !S.Touches(Lamp, Slack); };

            const auto Line = Slots.FilterByPredicate([&](const FArea& S) { return Free(S, Band) && (bAlongX ? InnerX(S) : InnerZ(S)); });
            if (Line.IsEmpty()) return;
            for (const FArea& Rows : {Band, Next})
                Out.CeilingRows.push_back({Local.X + Rows.X0, Local.Z + Rows.Z0, Local.X + Rows.X1, Local.Z + Rows.Z1});
            const FArea Missing = Line[Dice.Int(0, Line.Num())];

            TArray<FArea, TInlineAllocator<2>> New;
            const auto NewLine = Slots.FilterByPredicate([&](const FArea& S)
            {
                return Free(S, Band) && !S.Touches(Missing, Slack) &&
                    FMath::Abs(S.MidX() - Missing.MidX()) + FMath::Abs(S.MidZ() - Missing.MidZ()) > .95f;
            });
            if (!NewLine.IsEmpty())
            {
                const FArea First = NewLine[Dice.Int(0, NewLine.Num())];
                New.Add(First);
                const auto IsNext = [](float A, float B) { return FMath::Abs(A - B) > Tile - .01f && FMath::Abs(A - B) < Tile + .01f; };
                if (const FArea* Pair = NewLine.FindByPredicate([&](const FArea& S)
                    {
                        return (FMath::Abs(S.Z0 - First.Z0) < 1.e-3f && IsNext(S.X0, First.X0)) ||
                            (FMath::Abs(S.X0 - First.X0) < 1.e-3f && IsNext(S.Z0, First.Z0));
                    }))
                    New.Add(*Pair);
            }
            const auto AskewLine = Slots.FilterByPredicate([&](const FArea& S)
            {
                return Free(S, Next) && !S.Touches(Missing, Slack) && InnerX(S) && InnerZ(S) && !S.Grown(.3f).Touches(Missing, Slack) &&
                    !New.ContainsByPredicate([&](const FArea& N) { return N.Touches(S, Slack); });
            });
            TOptional<FArea> Askew;
            if (!AskewLine.IsEmpty()) Askew = AskewLine[Dice.Int(0, AskewLine.Num())];

            const auto Hole = [](const FArea& S)
            {
                const auto Inset = [](float V) { return V <= 1.e-4f || V >= Cell - 1.e-4f ? WallHalf + .022f : .012f; };
                return FArea{S.X0 + Inset(S.X0), S.Z0 + Inset(S.Z0), S.X1 - Inset(S.X1), S.Z1 - Inset(S.Z1), 3};
            };
            TArray<FArea, TInlineAllocator<2>> Holes{Hole(Missing)}, Rings;
            if (Askew) Holes.Add(Hole(*Askew));
            for (const FArea& H : Holes)
            {
                constexpr float Lo = WallHalf + .002f, Hi = Cell - WallHalf - .002f;
                const FArea G = H.Grown(.25f);
                Rings.Add({FMath::Max(Lo, G.X0), FMath::Max(Lo, G.Z0), FMath::Min(Hi, G.X1), FMath::Min(Hi, G.Z1), 2});
            }
            if (Rings.Num() == 2 && Rings[0].Touches(Rings[1], Slack))
            {
                const FArea &A = Rings[0], &B = Rings[1];
                Rings[0] = {FMath::Min(A.X0, B.X0), FMath::Min(A.Z0, B.Z0), FMath::Max(A.X1, B.X1), FMath::Max(A.Z1, B.Z1), 2};
                Rings.Pop();
            }
            TArray<FArea, TInlineAllocator<6>> Layers;
            for (const FArea& N : New) Layers.Add({N.X0, N.Z0, N.X1, N.Z1, 1});
            Layers.Append(Rings);
            for (const FArea& N : New)
                for (const FArea& Ring : Rings)
                    if (N.Touches(Ring, Slack))
                        Layers.Add({FMath::Max(N.X0, Ring.X0), FMath::Max(N.Z0, Ring.Z0), FMath::Min(N.X1, Ring.X1), FMath::Min(N.Z1, Ring.Z1), 4});
            Layers.Append(Holes);
            constexpr float Board = .016f;
            for (const FArea& A : Paint({0.f, 0.f, Cell, Cell, 0}, Layers))
            {
                if (A.Kind == 3) continue;
                const float Thick = A.Kind == 2 || A.Kind == 4 ? Board : CeilingSlab;
                AddSlab(A.Kind == 1 || A.Kind == 4 ? ESlab::NewCeiling : ESlab::Ceiling, Local + A.Middle(Height + Thick * .5f), A.Size(Thick));
            }

            // A dark space above the thin tiles round each hole.
            for (const FArea& Ring : Rings)
            {
                const float X0 = Ring.X0 + .001f, X1 = Ring.X1 - .001f, Z0 = Ring.Z0 + .001f, Z1 = Ring.Z1 - .001f, Y0 = Height + Board, Y1 = Y0 + .25f;
                const auto At = [&](float X, float Y, float Z) { return Local + FVec(X, Y, Z); };
                Into.Loose.Quad(EFinish::Plenum, At(X0, Y1, Z0), At(X1, Y1, Z0), At(X1, Y1, Z1), At(X0, Y1, Z1), -Up);
                Into.Loose.Quad(EFinish::Plenum, At(X0, Y0, Z0), At(X1, Y0, Z0), At(X1, Y1, Z0), At(X0, Y1, Z0), North);
                Into.Loose.Quad(EFinish::Plenum, At(X0, Y0, Z1), At(X1, Y0, Z1), At(X1, Y1, Z1), At(X0, Y1, Z1), -North);
                Into.Loose.Quad(EFinish::Plenum, At(X0, Y0, Z0), At(X0, Y0, Z1), At(X0, Y1, Z1), At(X0, Y1, Z0), East);
                Into.Loose.Quad(EFinish::Plenum, At(X1, Y0, Z0), At(X1, Y0, Z1), At(X1, Y1, Z1), At(X1, Y1, Z0), -East);
            }
            // The webs of the ceiling grid.
            for (const FArea& H : Holes)
            {
                constexpr float Edge = WallHalf + .03f, Web = .004f, Rise = .038f;
                const float Y = Height + .001f + Rise * .5f, Width = H.X1 - H.X0 + .024f, Depth = H.Z1 - H.Z0 + .024f;
                if (H.X0 > Edge) Into.Loose.Box(EFinish::TBar, Local + FVec(H.X0 - .012f, Y, H.MidZ()), FVec(Web, Rise, Depth));
                if (H.X1 < Cell - Edge) Into.Loose.Box(EFinish::TBar, Local + FVec(H.X1 + .012f, Y, H.MidZ()), FVec(Web, Rise, Depth));
                if (H.Z0 > Edge) Into.Loose.Box(EFinish::TBar, Local + FVec(H.MidX(), Y, H.Z0 - .012f), FVec(Width, Rise, Web));
                if (H.Z1 < Cell - Edge) Into.Loose.Box(EFinish::TBar, Local + FVec(H.MidX(), Y, H.Z1 + .012f), FVec(Width, Rise, Web));
            }
            // A duct across the hole and a cable looping out of it.
            const FArea &Gap = Holes[0], &Space = Rings[0];
            constexpr float DuctHeight = .18f;
            const float DuctY = Height + Board + .03f + DuctHeight * .5f;
            const bool bDuctAlongX = !(Gap.X1 - Gap.X0 > Gap.Z1 - Gap.Z0);
            if (bDuctAlongX)
                Into.Loose.Box(EFinish::Metal, Local + FVec(Space.MidX(), DuctY, FMath::Lerp(Gap.Z0, Gap.Z1, Dice.Range(.15f, .35f))),
                    FVec(Space.X1 - Space.X0 - .01f, DuctHeight, .30f));
            else
                Into.Loose.Box(EFinish::Metal, Local + FVec(FMath::Lerp(Gap.X0, Gap.X1, Dice.Range(.65f, .85f)), DuctY, Space.MidZ()),
                    FVec(.2f, DuctHeight, Space.Z1 - Space.Z0 - .01f));
            // Beside the duct. Both ends run on above the thin tiles, high enough to clear the webs.
            constexpr float Past = .10f, Above = .245f;
            const FVec CableA = Local + (bDuctAlongX ? FVec(Gap.X0 - Past, Height + Above, FMath::Lerp(Gap.Z0, Gap.Z1, .92f)) :
                FVec(Gap.X0 + .05f, Height + Above, Gap.Z0 - Past));
            const FVec CableB = Local + (bDuctAlongX ? FVec(Gap.X1 + Past, Height + Above, FMath::Lerp(Gap.Z0, Gap.Z1, .72f)) :
                FVec(Gap.X0 + .20f, Height + Above, Gap.Z1 + Past));
            Cable(Into.Loose, CableA, CableB, .17f + .9f * Dice.Range(.10f, .22f), .0045f, bReduced ? 10 : 28, bReduced ? 4 : 8);
            if (!Askew) return;
            const float Lift = Dice.Range(.03f, .07f);
            const bool bHingeLow = Dice.Next() < .5f;
            AskewTile(Into.Loose, Local, *Askew, Height, Lift, bHingeLow, Dice.Range(-.012f, .012f));
        }

        static void Cable(FMesh& Mesh, const FVec& From, const FVec& To, float Sag, float Radius, int32 Pieces, int32 Sides)
        {
            const auto Path = [&](float T) { return Mix(From, To, T) - Up * (Sag * 4.f * T * (1.f - T)); };
            int32 Last = INDEX_NONE;
            for (int32 I = 0; I <= Pieces; ++I)
            {
                const float T = I / float(Pieces);
                const FVec Along = (Path(FMath::Min(1.f, T + .01f)) - Path(FMath::Max(0.f, T - .01f))).GetSafeNormal();
                const FVec Side = (Along ^ (FMath::Abs(Along.Y) > .9f ? East : Up)).GetSafeNormal(), Round = Side ^ Along;
                const int32 First = Mesh.Vertices.Num();
                for (int32 K = 0; K <= Sides; ++K)
                {
                    const float Angle = UE_TWO_PI * K / Sides;
                    const FVec Normal = Side * FMath::Cos(Angle) + Round * FMath::Sin(Angle);
                    const FVec Across = Round * FMath::Cos(Angle) - Side * FMath::Sin(Angle);
                    Mesh.Vertices.Add({Path(T) + Normal * Radius, Normal, FVector2f(K, I), Across, -Along});
                    if (Last == INDEX_NONE || K == 0) continue;
                    Mesh.Triangle(EFinish::Cable, Last + K - 1, Last + K, First + K);
                    Mesh.Triangle(EFinish::Cable, Last + K - 1, First + K, First + K - 1);
                }
                Last = First;
            }
        }

        /** Resting on one side of its frame, the other side pushed up. */
        static void AskewTile(FMesh& Mesh, const FVec& Local, const FArea& Slot, float Height, float Lift, bool bHingeLow, float Slide)
        {
            constexpr float Rim = .012f, Thick = .016f;
            const float Width = Slot.X1 - Slot.X0 - 2.f * Rim, Length = Slot.Z1 - Slot.Z0 - 2.f * Rim, Way = bHingeLow ? 1.f : -1.f;
            const float Angle = FMath::Asin(FMath::Clamp(Lift / Width, 0.f, .5f));
            const FVec Across(Way * FMath::Cos(Angle), FMath::Sin(Angle), 0.f), Above(-Way * FMath::Sin(Angle), FMath::Cos(Angle), 0.f);
            const FVec Foot = Local + FVec(bHingeLow ? Slot.X0 + Rim : Slot.X1 - Rim, Height, Slot.Z0 + Rim + Slide);
            const auto P = [&](float A, float Y, float Z) { return Foot + Across * A + Above * Y + North * Z; };
            constexpr EFinish Finish = EFinish::CeilingTile;
            const float W = Width, L = Length, T = Thick;
            Mesh.Quad(Finish, P(0, 0, 0), P(W, 0, 0), P(W, 0, L), P(0, 0, L), -Above, {Rim, Rim}, {Rim + W, Rim}, {Rim + W, Rim + L}, {Rim, Rim + L});
            Mesh.Quad(Finish, P(0, T, 0), P(W, T, 0), P(W, T, L), P(0, T, L), Above);
            Mesh.Quad(Finish, P(W, 0, 0), P(W, 0, L), P(W, T, L), P(W, T, 0), Across, {0, 0}, {L, 0}, {L, T}, {0, T});
            Mesh.Quad(Finish, P(0, 0, 0), P(0, 0, L), P(0, T, L), P(0, T, 0), -Across, {0, 0}, {L, 0}, {L, T}, {0, T});
            Mesh.Quad(Finish, P(0, 0, 0), P(W, 0, 0), P(W, T, 0), P(0, T, 0), -North, {0, 0}, {W, 0}, {W, T}, {0, T});
            Mesh.Quad(Finish, P(0, 0, L), P(W, 0, L), P(W, T, L), P(0, T, L), North, {0, 0}, {W, 0}, {W, T}, {0, T});
        }
    };

    FBuilder::FBuilder(const FMap& Map, bool bReduced) : Work(MakeUnique<FWork>(Map, bReduced, *this)) {}

    FBuilder::~FBuilder() = default;

    void FBuilder::AddWall(const FWall& Wall)
    {
        FWork& W = *Work;
        const GridCoord A = Wall.A, B{A.x + (Wall.bNorth ? 0 : 1), A.y + (Wall.bNorth ? 1 : 0)};
        if (Wall.Kind == EdgeKind::Open || W.Map.Topology.Special(A) || W.Map.Topology.Special(B)) return;
        const FEdge Edge{A, B, Wall.bNorth, Wall.Kind, Wall.Opening.From, Wall.Opening.To, Wall.Top, Wall.Sill, Wall.Height,
            W.Corner(B), Wall.bNorth ? East : North, Wall.bNorth ? North : East};
        W.Reveal(Edge);
        for (const bool bSideB : {false, true})
        {
            const FFace Face = W.Describe(A, B, Wall.bNorth, bSideB);
            W.NoteBareBeyond(Edge, Face);
            W.DressFoot(Edge, Face, bSideB);
            W.DressWall(Edge, Face, bSideB);
        }
    }

    bool FBuilder::AddCell(GridCoord P, float CeilingMetres) { return Work->DressCell(P, CeilingMetres); }

    const TArray<FBox2D>& FBuilder::BareFloor() const { return Work->Uncarpeted; }

    bool FBuilder::CoversWall(GridCoord A, bool bNorth) const
    {
        const GridCoord B{A.x + (bNorth ? 0 : 1), A.y + (bNorth ? 1 : 0)};
        if (Work->Map.Topology.Special(A) || Work->Map.Topology.Special(B)) return false;     // as AddWall
        return Work->Describe(A, B, bNorth, false).bBand || Work->Describe(A, B, bNorth, true).bBand;
    }

    bool FBuilder::CoversPost(GridCoord Post) const
    {
        // The four walls that meet there, each with the drop at that end of its two faces.
        for (const bool bNorth : {false, true})
            for (const int32 Back : {0, 1})
            {
                const GridCoord B{Post.x - (bNorth ? Back : 0), Post.y - (bNorth ? 0 : Back)}, A{B.x - (bNorth ? 0 : 1), B.y - (bNorth ? 1 : 0)};
                if (Work->EdgeOf(A, B) == EdgeKind::Open) continue;
                for (const bool bSideB : {false, true})
                    if (Work->Describe(A, B, bNorth, bSideB, Back ? 1 : -1).At(Back ? 3 : 0) != EStage::Paper) return true;
            }
        return false;
    }

    const TArray<FTransform>& FBuilder::Slabs(ESlab Kind) const { return Work->Slabs[int32(Kind)]; }

    UMaterialInterface* SlabSurface(ESlab Kind)
    {
        return Kind == ESlab::Bare ? LoadFinish(TEXT("Slab_Adhesive")) : Kind == ESlab::NewCeiling ? LoadFinish(TEXT("Office_Ceiling_New")) : nullptr;
    }

    void LoadArt()
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsRenovation_LoadArt);
        for (const TCHAR* Name : FinishNames) if (Name) LoadFinish(Name);
        for (const ESlab Kind : {ESlab::Bare, ESlab::NewCeiling}) SlabSurface(Kind);
        for (const FKit* Kit : Kits) FrontRoomsPropForms::Warm(LoadKit(Kit->Name));
    }

    int32 FBuilder::BuildParts(UMaterialInterface* Paper, UMaterialInterface* Carpet)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsRenovation_BuildParts);
        Work->LayScraps();
        TArray<FWork::FJob>& Jobs = Work->Jobs;
        // A wall's new finish has to light the room like a wall.
        for (const FMesh& Skin : Work->Skins) Jobs.Add({&Skin, TEXT("FrontRooms.Renovation.Wall"), false, true, false});
        for (const auto& Pair : Work->Parts)
        {
            Jobs.Add({&Pair.Value->Flat, TEXT("FrontRooms.Renovation.Paper"), false, false, false});
            Jobs.Add({&Pair.Value->Trim, TEXT("FrontRooms.Renovation.Trim"), false, false, true});
            Jobs.Add({&Pair.Value->Loose, TEXT("FrontRooms.Renovation.Loose"), true, true, true});
        }
        Jobs.RemoveAll([](const FWork::FJob& Job) { return Job.Source->Triangles.IsEmpty(); });
        ParallelFor(Jobs.Num(), [&Jobs](int32 I) { Jobs[I].Mesh = Jobs[I].Source->Build(Jobs[I].bTangents, Jobs[I].Slots); });
        Work->Finishes[0] = Paper;
        Work->Finishes[int32(EFinish::Carpet)] = Carpet;
        return Jobs.Num() + Work->Tools.Num();
    }

    UPrimitiveComponent* FBuilder::CreatePart(int32 Index, AActor& Owner, USceneComponent& ChunkRoot, FVector RelativeOffset)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsRenovation_CreatePart);
        const auto FinishOf = [this](EFinish Finish)
        {
            UMaterialInterface* Surface = Work->Finishes[int32(Finish)];
            const TCHAR* Name = FinishNames[int32(Finish)];
            return Surface || !Name ? Surface : LoadFinish(Name);
        };
        const auto Place = [&](UPrimitiveComponent* Part, const TCHAR* Tag)
        {
            Owner.AddInstanceComponent(Part);
            Part->ComponentTags.Add(Tag);
            Part->SetupAttachment(&ChunkRoot);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
        };
        if (Index < Work->Jobs.Num())
        {
            FWork::FJob& Job = Work->Jobs[Index];
            auto* Part = NewObject<UDynamicMeshComponent>(&Owner, NAME_None, RF_Transient);
            Place(Part, Job.Tag);
            Part->SetRelativeLocation(RelativeOffset);
            for (int32 Slot = 0; Slot < Job.Slots.Num(); ++Slot) Part->SetMaterial(Slot, FinishOf(Job.Slots[Slot]));
            Part->SetMesh(MoveTemp(Job.Mesh));
            // Only this path gives a run-time mesh its surface cards.
            Part->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
            Part->SetCastShadow(Job.bSolid);
            Part->SetVisibleInRayTracing(Job.bInRays);
            Part->RegisterComponent();
            return Part;
        }
        const FTool& Tool = Work->Tools[Index - Work->Jobs.Num()];
        UStaticMesh* Mesh = LoadKit(Tool.Kit);
        if (!Mesh) return nullptr;
        auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Place(Part, TEXT("FrontRooms.Renovation.Tool"));
        const FVector At = RelativeOffset + FVector(Axes(Tool.At)) * 100.;
        Part->SetStaticMesh(FrontRoomsPropForms::At(Mesh, FrontRoomsPropForms::InMap(ChunkRoot, At)));
        Part->SetRelativeLocationAndRotation(At, FRotator(0., Tool.Yaw, 0.));
        Part->RegisterComponent();
        return Part;
    }

    TArray<UPrimitiveComponent*> FBuilder::CreateComponents(AActor& Owner, USceneComponent& ChunkRoot, FVector RelativeOffset,
        UMaterialInterface* Paper, UMaterialInterface* Carpet)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsRenovation_CreateComponents);
        TArray<UPrimitiveComponent*> Result;
        for (int32 Index = 0, Count = BuildParts(Paper, Carpet); Index < Count; ++Index)
            if (UPrimitiveComponent* Part = CreatePart(Index, Owner, ChunkRoot, RelativeOffset)) Result.Add(Part);
        return Result;
    }
}
