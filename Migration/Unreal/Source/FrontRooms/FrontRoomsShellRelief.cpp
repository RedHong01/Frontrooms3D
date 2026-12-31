#include "FrontRoomsShellRelief.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsRuntimeMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

namespace FrontRoomsShellRelief
{
    namespace
    {
        constexpr double Cell = 300., Tile = 60., WallHalf = 8.;
        constexpr int32 Tiles = 5;
        // The bar that the ceiling surface paints is 23.8 mm wide (gen_surfaces.py, ceiling).
        constexpr double BarHalf = 1.19, BarDepth = .6, BarChamfer = .15;
        // Below this a bar covers less than a third of a pixel at 1080 lines.
        constexpr int32 GridCullCm = 1400;
        constexpr double RoundLeg = 3.;

        double RadiusCm()
        {
            float Millimetres = 3.f;
            FParse::Value(FCommandLine::Get(), TEXT("shellReliefRadius="), Millimetres);
            return FMath::Clamp(Millimetres, 1.f, 20.f) * .1;
        }

        bool IsSmooth() { return FParse::Param(FCommandLine::Get(), TEXT("shellReliefSmooth")); }

        /** The light over a hanging lamp and the dirt round a recessed one are pictures that lie flat under the ceiling. */
        bool IsCard(const FBox& Mesh) { return Mesh.GetSize().Z < 1.; }

        class FMeshWriter
        {
        public:
            FMeshWriter() : Attributes(Description)
            {
                Attributes.Register();
                Group = Description.CreatePolygonGroup();
                Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Surface");
            }

            /** Corners go round the face. Normals may differ per corner. */
            void Quad(const FVector (&Corners)[4], const FVector (&Normals)[4])
            {
                FVertexInstanceID Ids[4];
                for (int32 I = 0; I < 4; ++I)
                {
                    const FVertexID Vertex = Description.CreateVertex();
                    Attributes.GetVertexPositions()[Vertex] = FVector3f(Corners[I]);
                    Ids[I] = Description.CreateVertexInstance(Vertex);
                    const FVector3f Normal(Normals[I]);
                    const FVector3f Axis = FMath::Abs(Normal.Z) > .9f ? FVector3f::XAxisVector : FVector3f::ZAxisVector;
                    Attributes.GetVertexInstanceNormals()[Ids[I]] = Normal;
                    Attributes.GetVertexInstanceTangents()[Ids[I]] = FVector3f::CrossProduct(Axis, Normal).GetSafeNormal();
                    Attributes.GetVertexInstanceBinormalSigns()[Ids[I]] = 1.f;
                    Attributes.GetVertexInstanceUVs().Set(Ids[I], 0, FVector2f(float(I == 1 || I == 2), float(I > 1)));
                }
                // Unreal's front is where (C - A) x (B - A) points.
                const FVector Front = FVector::CrossProduct(Corners[2] - Corners[0], Corners[1] - Corners[0]);
                const bool bTurned = (Front | (Normals[0] + Normals[1] + Normals[2] + Normals[3])) < 0.;
                for (const FIntVector T : {FIntVector(0, 1, 2), FIntVector(0, 2, 3)})
                {
                    const FVertexInstanceID Triangle[] = {Ids[T.X], Ids[bTurned ? T.Z : T.Y], Ids[bTurned ? T.Y : T.Z]};
                    Description.CreateTriangle(Group, Triangle);
                }
            }

            void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Normal)
            {
                Quad({A, B, C, D}, {Normal, Normal, Normal, Normal});
            }

            UStaticMesh* Build()
            {
                auto* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
                Mesh->GetStaticMaterials().Emplace(nullptr, TEXT("Surface"), TEXT("Surface"));
                FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
                UStaticMesh::FBuildMeshDescriptionsParams Params;
                Params.bFastBuild = true;
                Params.bCommitMeshDescription = false;
                Params.bMarkPackageDirty = false;
                if (!Mesh->BuildFromMeshDescriptions({&Description}, Params)) return nullptr;
                if (UBodySetup* Body = Mesh->GetBodySetup()) Body->bNeverNeedsCookedCollisionData = true;
                return Mesh;
            }

        private:
            FMeshDescription Description;
            FStaticMeshAttributes Attributes;
            FPolygonGroupID Group;
        };

        /** The segments of the grid inside a cell: four lines each way, five segments each. */
        uint64 SegmentBit(bool bAlongEast, int32 Line, int32 Segment)
        {
            return uint64(1) << ((bAlongEast ? 20 : 0) + Line * Tiles + Segment);
        }

        /** From the cell's centre: X is north, Y is east. The north bars run through and the east bars stop at them. */
        struct FSegment { FVector2D From, To; };
        FSegment SegmentAt(bool bAlongEast, int32 Line, int32 Segment)
        {
            const double Across = (Line + 1) * Tile - Cell * .5, From = Segment * Tile - Cell * .5;
            return bAlongEast ? FSegment{{Across, From}, {Across, From + Tile}} : FSegment{{From, Across}, {From + Tile, Across}};
        }

        /** One bar or, at the cell's border, the half of it that belongs to this cell: -1 the lower side, 1 the upper. */
        void AddBar(FMeshWriter& Mesh, bool bAlongEast, double Across, double From, double To, int32 Side, bool bCapFrom, bool bCapTo)
        {
            const auto Point = [&](double Along, double Off, double Down)
            {
                return bAlongEast ? FVector(Across + Off, Along, -Down) : FVector(Along, Across + Off, -Down);
            };
            const auto Direction = [&](double Off, double Down) { return Point(0., Off, Down) - Point(0., 0., 0.); };
            const double Lower = Side > 0 ? 0. : BarHalf, Upper = Side < 0 ? 0. : BarHalf;
            const double FlatLower = Side > 0 ? 0. : BarHalf - BarChamfer, FlatUpper = Side < 0 ? 0. : BarHalf - BarChamfer;
            Mesh.Quad(Point(From, -FlatLower, BarDepth), Point(To, -FlatLower, BarDepth),
                Point(To, FlatUpper, BarDepth), Point(From, FlatUpper, BarDepth), FVector::DownVector);
            for (const int32 Sign : {-1, 1})
            {
                if (Side == -Sign) continue;
                const double Face = Sign * BarHalf, Flat = Sign * (BarHalf - BarChamfer);
                Mesh.Quad(Point(From, Face, 0.), Point(To, Face, 0.), Point(To, Face, BarDepth - BarChamfer),
                    Point(From, Face, BarDepth - BarChamfer), Direction(Sign, 0.));
                Mesh.Quad(Point(From, Face, BarDepth - BarChamfer), Point(To, Face, BarDepth - BarChamfer),
                    Point(To, Flat, BarDepth), Point(From, Flat, BarDepth), Direction(Sign, 1.).GetSafeNormal());
            }
            const FVector Along = bAlongEast ? FVector::RightVector : FVector::ForwardVector;
            if (bCapFrom) Mesh.Quad(Point(From, -Lower, 0.), Point(From, Upper, 0.), Point(From, Upper, BarDepth), Point(From, -Lower, BarDepth), -Along);
            if (bCapTo) Mesh.Quad(Point(To, -Lower, 0.), Point(To, Upper, 0.), Point(To, Upper, BarDepth), Point(To, -Lower, BarDepth), Along);
        }

        UStaticMesh* GridMesh(uint64 Open)
        {
            // The components of the loaded chunks keep a mesh alive.
            static TMap<uint64, TWeakObjectPtr<UStaticMesh>> Meshes;
            if (UStaticMesh* Known = Meshes.FindRef(Open).Get()) return Known;

            FMeshWriter Writer;
            const auto IsOpen = [Open](bool bAlongEast, int32 Line, int32 Segment)
            {
                return Segment >= 0 && Segment < Tiles && (Open & SegmentBit(bAlongEast, Line, Segment)) != 0;
            };
            // An east bar ends free where a lamp has taken the north bar away that it would meet.
            const auto EndsFree = [&](int32 NorthLine, int32 Joint)
            {
                return NorthLine >= 0 && NorthLine < Tiles - 1 && (IsOpen(false, NorthLine, Joint) || IsOpen(false, NorthLine, Joint + 1));
            };
            for (int32 Line = 0; Line < Tiles - 1; ++Line)
            {
                const double Across = (Line + 1) * Tile - Cell * .5;
                for (int32 First = 0; First < Tiles;)
                {
                    if (IsOpen(false, Line, First)) { ++First; continue; }
                    int32 End = First;
                    while (End < Tiles && !IsOpen(false, Line, End)) ++End;
                    AddBar(Writer, false, Across, First * Tile - Cell * .5, End * Tile - Cell * .5, 0, First > 0, End < Tiles);
                    First = End;
                }
                for (int32 Segment = 0; Segment < Tiles; ++Segment)
                    if (!IsOpen(true, Line, Segment))
                        AddBar(Writer, true, Across, Segment * Tile - Cell * .5 + BarHalf, (Segment + 1) * Tile - Cell * .5 - BarHalf, 0,
                            EndsFree(Segment - 1, Line), EndsFree(Segment, Line));
            }
            for (const int32 Side : {-1, 1})
            {
                const double Border = -Side * Cell * .5;
                AddBar(Writer, false, Border, -Cell * .5, Cell * .5, Side, false, false);
                for (int32 Segment = 0; Segment < Tiles; ++Segment)
                    AddBar(Writer, true, Border, Segment * Tile - Cell * .5 + BarHalf, (Segment + 1) * Tile - Cell * .5 - BarHalf, Side, false, false);
            }
            UStaticMesh* Mesh = Writer.Build();
            Meshes.Add(Open, Mesh);
            return Mesh;
        }

        /**
         * One metre of an outside corner whose wall faces look along X and Y. The round stands just proud of the box's sharp
         * edge and runs out over three centimetres on both walls.
         */
        UStaticMesh* RoundMesh()
        {
            static TWeakObjectPtr<UStaticMesh> Known;
            if (Known.IsValid()) return Known.Get();

            constexpr int32 Facets = 6;
            const double Radius = RadiusCm(), Proud = Radius * .35, Leg = FMath::Max(RoundLeg, Radius * 2.);
            const bool bSmooth = IsSmooth();
            const auto OnRound = [&](int32 I)
            {
                const double Angle = HALF_PI * I / Facets;
                return FVector(Proud - Radius + Radius * FMath::Cos(Angle), Proud - Radius + Radius * FMath::Sin(Angle), 0.);
            };
            const auto NormalAt = [&](int32 I) { return FVector(FMath::Cos(HALF_PI * I / Facets), FMath::Sin(HALF_PI * I / Facets), 0.); };
            const FVector X = FVector::ForwardVector, Y = FVector::RightVector, Top(0., 0., 100.);
            FMeshWriter Writer;
            const auto Strip = [&](const FVector& A, const FVector& B, const FVector& NormalA, const FVector& NormalB)
            {
                Writer.Quad({A, B, B + Top, A + Top}, {NormalA, NormalB, NormalB, NormalA});
            };
            Strip(FVector(0., -Leg, 0.), OnRound(0), X, X);
            for (int32 I = 0; I < Facets; ++I)
            {
                const FVector Own = I < Facets / 2 ? X : Y;
                Strip(OnRound(I), OnRound(I + 1), bSmooth ? NormalAt(I) : Own, bSmooth ? NormalAt(I + 1) : Own);
            }
            Strip(OnRound(Facets), FVector(-Leg, 0., 0.), Y, Y);
            UStaticMesh* Mesh = Writer.Build();
            Known = Mesh;
            return Mesh;
        }

        UInstancedStaticMeshComponent* AddInstances(AActor& Owner, USceneComponent& Root, const FVector& Offset, UStaticMesh* Mesh,
            UMaterialInterface* Surface, const TArray<FTransform>& Instances, const TCHAR* Tag)
        {
            if (!Mesh || !Surface || Instances.IsEmpty()) return nullptr;
            auto* Component = NewObject<UInstancedStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->ComponentTags.Add(Tag);
            Component->SetupAttachment(&Root);
            Component->SetRelativeLocation(Offset);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetStaticMesh(Mesh);
            Component->SetMaterial(0, Surface);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(false);
            // Too thin for a surface card: a ray that met one would bring back black.
            Component->SetVisibleInRayTracing(false);
            Component->RegisterComponent();
            Component->AddInstances(Instances, false, false, false);
            return Component;
        }
    }

    bool IsEnabled()
    {
        static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("shellRelief"));
        return bOn;
    }

    void FBuilder::AddEdge(const FVector& Foot, const FVector& Along, double Length, FVector FaceA, FVector FaceB, int32 Paper)
    {
        // The strip is the same seen from either wall, so the order of the faces only has to send its length along the edge.
        if ((FVector::CrossProduct(FaceA, FaceB) | Along) < 0.) Swap(FaceA, FaceB);
        Edges[Paper].Emplace(FRotationMatrix::MakeFromXY(FaceA, FaceB).ToQuat(), Foot, FVector(1., 1., Length * .01));
    }

    void FBuilder::AddCorner(const FVector& At, TConstArrayView<FrontRoomsWallCorners::FPiece> Pieces)
    {
        if (!bEnabled) return;
        for (const auto& Piece : Pieces)
            for (const double North : {-1., 1.})
                for (const double East : {-1., 1.})
                {
                    // A piece reaches one or two corners of the post.
                    const FVector Corner(North * WallHalf, East * WallHalf, 0.);
                    if (FMath::Abs(Corner.X - Piece.Centre.X) > Piece.Size.X * .5 + .01 ||
                        FMath::Abs(Corner.Y - Piece.Centre.Y) > Piece.Size.Y * .5 + .01) continue;
                    AddEdge(At + Corner, FVector::UpVector, Piece.Size.Z, FVector(North, 0., 0.), FVector(0., East, 0.), Piece.Paper);
                }
    }

    void FBuilder::AddColumn(const FVector& At, double Width, double Height, int32 Paper)
    {
        if (!bEnabled) return;
        for (const double North : {-1., 1.})
            for (const double East : {-1., 1.})
                AddEdge(At + FVector(North, East, 0.) * (Width * .5), FVector::UpVector, Height,
                    FVector(North, 0., 0.), FVector(0., East, 0.), Paper);
    }

    void FBuilder::AddArch(const FVector& Start, bool bNorth, double From, double To, double Top, int32 PaperA, int32 PaperB)
    {
        if (!bEnabled) return;
        const FVector Along = bNorth ? FVector::RightVector : FVector::ForwardVector;
        const FVector Across = bNorth ? FVector::ForwardVector : FVector::RightVector;
        for (const double Side : {-1., 1.})
        {
            const FVector Face = Across * Side, Foot = Start + Face * WallHalf;
            const int32 Paper = Side < 0. ? PaperA : PaperB;
            AddEdge(Foot + Along * From, FVector::UpVector, Top, Along, Face, Paper);
            AddEdge(Foot + Along * To, FVector::UpVector, Top, -Along, Face, Paper);
            AddEdge(Foot + Along * From + FVector::UpVector * Top, Along, To - From, FVector::DownVector, Face, Paper);
        }
    }

    void FBuilder::CreateEdges(AActor& Owner, USceneComponent& Root, const FVector& Offset, int32 Paper,
        TFunctionRef<UMaterialInterface*(bool)> Surface, TArray<TObjectPtr<UPrimitiveComponent>>& Parts) const
    {
        if (Edges[Paper].IsEmpty()) return;
        UMaterialInterface* Finish = Surface(IsSmooth());
        const FName Snap(TEXT("FrontRoomsPlanarSnap"));
        float Snapped = 1.f;
        if (IsSmooth() && Finish && Finish->GetScalarParameterValue(Snap, Snapped) && Snapped < .5f)
        {
            auto* Round = UMaterialInstanceDynamic::Create(Finish, &Owner);
            Round->SetScalarParameterValue(Snap, 1.f);
            Finish = Round;
        }
        if (auto* Part = AddInstances(Owner, Root, Offset, RoundMesh(), Finish, Edges[Paper], TEXT("FrontRooms.ShellRelief.Edge")))
            Parts.Add(Part);
    }

    TArray<FBox> LampFrames(TConstArrayView<TWeakObjectPtr<UInstancedStaticMeshComponent>> Models, const FVector& Offset)
    {
        TArray<FBox> Frames;
        for (const auto& Model : Models)
        {
            if (!Model.IsValid() || !Model->GetStaticMesh()) continue;
            const FBox Box = Model->GetStaticMesh()->GetBoundingBox();
            // A frame is neither flat nor does it hang on rods.
            if (IsCard(Box) || Box.GetSize().Z > 15.) continue;
            for (int32 Index = 0; Index < Model->GetInstanceCount(); ++Index)
            {
                FTransform Pose;
                if (Model->GetInstanceTransform(Index, Pose, false))
                    Frames.Add(Box.TransformBy(Pose * Model->GetRelativeTransform()).ShiftBy(-Offset));
            }
        }
        return Frames;
    }

    void LowerCards(TConstArrayView<TWeakObjectPtr<UInstancedStaticMeshComponent>> Models)
    {
        for (const auto& Model : Models)
            if (Model.IsValid() && Model->GetStaticMesh() && IsCard(Model->GetStaticMesh()->GetBoundingBox()))
                Model->AddRelativeLocation(FVector(0., 0., -BarDepth));
    }

    void CreateCeiling(AActor& Owner, USceneComponent& Root, const FVector& Offset, TConstArrayView<FTransform> CeilingBoxes,
        TConstArrayView<FBox> Lamps, UMaterialInterface* Surface, TArray<TObjectPtr<UPrimitiveComponent>>& Parts)
    {
        TMap<uint64, TArray<FTransform>> Cells;
        for (const FTransform& Box : CeilingBoxes)
        {
            const FVector Centre = Box.GetLocation() - FVector(0., 0., Box.GetScale3D().Z * 50.);
            uint64 Open = 0;
            for (const FBox& Lamp : Lamps)
            {
                const FBox2D Frame(FVector2D(Lamp.Min - Centre) - 1., FVector2D(Lamp.Max - Centre) + 1.);
                if (Frame.Max.X < -Cell * .5 || Frame.Min.X > Cell * .5 || Frame.Max.Y < -Cell * .5 || Frame.Min.Y > Cell * .5) continue;
                for (const bool bAlongEast : {false, true})
                    for (int32 Line = 0; Line < Tiles - 1; ++Line)
                        for (int32 Index = 0; Index < Tiles; ++Index)
                        {
                            const FSegment Segment = SegmentAt(bAlongEast, Line, Index);
                            if (Frame.IsInsideOrOn(Segment.From) && Frame.IsInsideOrOn(Segment.To)) Open |= SegmentBit(bAlongEast, Line, Index);
                        }
            }
            Cells.FindOrAdd(Open).Emplace(Centre);
        }
        for (const auto& [Open, Instances] : Cells)
            if (auto* Part = AddInstances(Owner, Root, Offset, GridMesh(Open), Surface, Instances, TEXT("FrontRooms.ShellRelief.Ceiling")))
            {
                Part->SetCullDistances(0, GridCullCm);
                Parts.Add(Part);
            }
    }
}
