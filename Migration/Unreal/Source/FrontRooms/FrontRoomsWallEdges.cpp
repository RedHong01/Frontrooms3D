#include "FrontRoomsWallEdges.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsVariation.h"
#include "FrontRoomsWallEdgeShader.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsWallEdges
{
    using FrontRoomsWallEdgeMesh::EFinish;
    using FrontRoomsWallEdgeMesh::EShape;

    namespace
    {
        constexpr double HalfWall = 8., WallSpan = 12.;     // a corner is as wide as half a wall both ways, an end one way
        const FName Tag(TEXT("FrontRooms.WallEdge"));

        TAutoConsoleVariable<int32> Strength(TEXT("FrontRooms.WallEdges"), -1,
            TEXT("Outside wall edges: -1 as the place asks for, 0 plain boxes, 1 light, 2 medium, 3 heavy. Rooms that are already up keep theirs."));

        /** The print hides what a plain wall shows, so paper needs more of it to be seen from as far. */
        float WearAt(int32 Level, bool bPaper)
        {
            constexpr float Paint[] = {.45f, 1.f, 1.7f}, Paper[] = {.95f, 1.5f, 2.05f};
            return (bPaper ? Paper : Paint)[Level];
        }

        /** The levels that may be needed now, as a half-open range. */
        FIntPoint LevelsInUse()
        {
            const int32 Value = FMath::Min(Strength.GetValueOnGameThread(), FrontRoomsWallEdgeMesh::Levels);
            if (Value == 0 || !FrontRoomsShellMeshAsset::IsDetailed()) return {0, 0};
            return Value < 0 ? FIntPoint(0, FrontRoomsWallEdgeMesh::Levels) : FIntPoint(Value - 1, Value);
        }
    }

    FUse UseOf(GridCoord Post, FEdgeAt Edge)
    {
        const auto IsPassage = [](EdgeKind Kind) { return Kind == EdgeKind::Door || Kind == EdgeKind::Arch; };
        int32 Doors = 0, Arches = 0, Near = 0, Room = 0;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const GridCoord Cell{Post.x - (Index & 1), Post.y - (Index >> 1)};
            for (const GridCoord Way : {GridCoord{1, 0}, GridCoord{-1, 0}, GridCoord{0, 1}, GridCoord{0, -1}})
            {
                const GridCoord Beside{Cell.x + Way.x, Cell.y + Way.y};
                const EdgeKind Kind = Edge(Cell, Beside);
                Room += Kind == EdgeKind::Open;
                // A wall that meets the others at the post is seen from both its cells.
                const bool bOwn = Beside.x <= Post.x && Beside.x >= Post.x - 1 && Beside.y <= Post.y && Beside.y >= Post.y - 1;
                if (!bOwn) Near += IsPassage(Kind);
                else
                {
                    Doors += Kind == EdgeKind::Door;
                    Arches += Kind == EdgeKind::Arch;
                }
            }
        }
        const bool bPassage = Doors + Arches > 0;
        // Set on the maps the game plays, whose rooms end at doorways: four corners in ten have no way through within a cell.
        double Score = Doors ? 1.3 : Arches ? 1. : Near ? .6 : .05;
        Score += .2 * FMath::Min(Near, 3);
        // In a passage everybody keeps close to the corners. In a hall one walks round them.
        Score += Room <= 9 ? .4 : Room >= 13 ? -.45 : 0.;
        return {Score, bPassage};
    }

    void LoadArt()
    {
        const FIntPoint Range = LevelsInUse();
        for (int32 Level = Range.X; Level < Range.Y; ++Level)
            for (int32 Shape = 0; Shape < FrontRoomsWallEdgeMesh::Shapes; ++Shape)
                for (int32 Finish = 0; Finish < 2; ++Finish)
                    for (int32 Variant = 0; Variant < FrontRoomsWallEdgeMesh::Variants; ++Variant)
                        FrontRoomsWallEdgeMesh::Load(EShape(Shape), EFinish(Finish), Level, Variant);
    }

    FBuilder::FBuilder(int32 InSeed, FEdgeAt InEdge)
        : Edge(InEdge), Seed(InSeed)
    {
        const FIntPoint Range = LevelsInUse();
        Fixed = Range.Y - Range.X == 1 ? Range.X : INDEX_NONE;
        bOn = Range.Y > Range.X;
        // Without its meshes a wall keeps its boxes.
        for (int32 Level = Range.X; Level < Range.Y; ++Level)
            bOn &= FrontRoomsWallEdgeMesh::Load(EShape::Lintel, EFinish::Paper, Level, FrontRoomsWallEdgeMesh::Variants - 1) != nullptr;
    }

    int32 FBuilder::LevelFor(GridCoord Cell, int32 Number, FUse Use, int32 Paper) const
    {
        if (Fixed != INDEX_NONE) return Fixed;
        // Six in ten come out medium, three heavy and one or two light. The print hides wear, so papered walls get a little more.
        const double Score = Use.Score + (Paper == 0 ? .18 : 0.) +
            .75 * FrontRoomsVariation::Slip(Seed, {Cell.x, Cell.y}, FrontRoomsVariation::EKind::WallEdge, Number, 1);
        return Score >= 1.42 ? 2 : Score < .10 && !Use.bPassage ? 0 : 1;
    }

    void FBuilder::Add(GridCoord Cell, int32 Number, EShape Shape, int32 Level, FIntVector Papers, const FVector& Foot, const FVector& X,
        const FVector& Y, const FVector& Scale)
    {
        // The paint of an end goes over its edges, and paper ends under it.
        const EFinish Finish = Papers.Y == 0 ? EFinish::Paper : EFinish::Paint;
        const int32 Variant = FrontRoomsVariation::Pick(Seed, {Cell.x, Cell.y}, FrontRoomsVariation::EKind::WallEdge, Number, FrontRoomsWallEdgeMesh::Variants);
        FGroup* Group = Groups.FindByPredicate([&](const FGroup& Known)
        {
            return Known.Shape == Shape && Known.Finish == Finish && Known.Variant == Variant && Known.Level == Level && Known.Papers == Papers;
        });
        if (!Group) Group = &Groups.Add_GetRef({Shape, Finish, Variant, Level, Papers, {}});
        Group->Instances.Emplace(FRotationMatrix::MakeFromXY(X, Y).ToQuat(), Foot, Scale);
    }

    void FBuilder::AddUpright(GridCoord Cell, int32 Number, EShape Shape, int32 Level, FIntVector Papers, const FVector& Foot, const FVector& X,
        const FVector& Y, double Height)
    {
        using FrontRoomsWallEdgeMesh::HeightCm;
        // A tall room takes one on top of the other.
        for (double From = 0.; From < Height - 1.; From += HeightCm, ++Number)
            Add(Cell, Number, Shape, Level, Papers, Foot + FVector::UpVector * From, X, Y, FVector(1., 1., FMath::Min(Height - From, HeightCm) / HeightCm));
    }

    bool FBuilder::AddColumn(GridCoord Cell, const FVector& At, double Width, double Height, int32 Paper)
    {
        if (!bOn || Paper < 0 || Paper >= UE_ARRAY_COUNT(Surfaces)) return false;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const FVector North(Index & 1 ? 1. : -1., 0., 0.), East(0., Index & 2 ? 1. : -1., 0.);
            const bool bRight = North.X * East.Y > 0.;
            // A column stands in the open, where some of its edges are met and others never.
            AddUpright(Cell, 4 + 4 * Index, EShape::Corner, LevelFor(Cell, 4 + 4 * Index, {-.05, false}, Paper), FIntVector(Paper),
                At + (North + East) * (Width * .5), bRight ? North : East, bRight ? East : North, Height);
        }
        return true;
    }

    bool FBuilder::AddArch(GridCoord Cell, const FVector& Start, bool bNorth, double From, double To, double Top, int32 PaperA, int32 PaperB)
    {
        using namespace FrontRoomsWallEdgeMesh;
        const double Middle = To - From - 2. * ArchStubCm;
        if (!bOn || PaperA != PaperB || PaperA < 0 || PaperA >= UE_ARRAY_COUNT(Surfaces) || Middle < 5. || FMath::Abs(Top - ArchTopCm) > .5) return false;
        const FVector Along = bNorth ? FVector::RightVector : FVector::ForwardVector;
        const FIntVector Papers(PaperA);
        const int32 Number = bNorth ? 24 : 28, Level = LevelFor(Cell, Number, {1.05, true}, PaperA);
        for (const bool bFar : {false, true})
        {
            const FVector X = bFar ? -Along : Along;
            Add(Cell, Number + bFar, EShape::Arch, Level, Papers, Start + Along * (bFar ? To : From), X, FVector::CrossProduct(FVector::UpVector, X), FVector::OneVector);
        }
        Add(Cell, Number + 2, EShape::Lintel, Level, Papers, Start + Along * (From + ArchStubCm) + FVector::UpVector * ArchTopCm, Along,
            FVector::CrossProduct(FVector::UpVector, Along), FVector(Middle / LintelCm, 1., 1.));
        return true;
    }

    bool FBuilder::AddPost(GridCoord Cell, const FVector& At, TConstArrayView<FrontRoomsWallCorners::FPiece> Pieces)
    {
        if (!bOn || Pieces.IsEmpty()) return false;
        FBox2D Whole(ForceInit);
        double Height = 0.;
        for (const auto& Piece : Pieces)
        {
            if (Piece.Paper < 0 || Piece.Paper >= UE_ARRAY_COUNT(Surfaces)) return false;
            const FVector2D Middle(Piece.Centre), Half = FVector2D(Piece.Size) * .5;
            Whole += FBox2D(Middle - Half, Middle + Half);
            Height = FMath::Max(Height, Piece.Size.Z);
        }
        const FVector2D Size = Whole.GetSize(), Middle = Whole.GetCenter();
        const bool bAlongX = Size.X < WallSpan && Size.Y > WallSpan, bAlongY = Size.Y < WallSpan && Size.X > WallSpan;
        if (!bAlongX && !bAlongY)
        {
            const FVector North(FMath::Sign(Middle.X), 0., 0.), East(0., FMath::Sign(Middle.Y), 0.);
            const bool bRight = North.X * East.Y > 0.;
            const int32 Paper = Pieces[0].Paper;
            AddUpright(Cell, 0, EShape::Corner, LevelFor(Cell, 0, UseOf(Cell, Edge), Paper), FIntVector(Paper), At + (North + East) * HalfWall, bRight ? North : East, bRight ? East : North, Height);
            return true;
        }
        const FVector Out = bAlongX ? FVector(FMath::Sign(Middle.X), 0., 0.) : FVector(0., FMath::Sign(Middle.Y), 0.);
        const FVector Side = FVector::CrossProduct(FVector::UpVector, Out);
        // Which paper each side wears, and the plate that closes the end where an office ends.
        FIntVector Papers(INDEX_NONE);
        for (const auto& Piece : Pieces)
        {
            const double Across = Piece.Centre | Side;
            const double Depth = FMath::Abs(Piece.Size | Out);
            if (Depth < FrontRoomsWallCorners::CapCm + .1) { Papers.Y = Piece.Paper; continue; }
            if (Across > -1.) Papers.X = Piece.Paper;
            if (Across < 1.) Papers.Z = Piece.Paper;
        }
        if (Papers.Y == INDEX_NONE)
        {
            if (Papers.X != Papers.Z) return false;
            Papers.Y = Papers.X;
        }
        const FVector Middle3d = At + Out * HalfWall;
        AddUpright(Cell, 0, EShape::End, LevelFor(Cell, 0, UseOf(Cell, Edge), Papers.Y), Papers, Middle3d, Out, Side, Height);
        if (Papers.X == Papers.Y && Papers.Z == Papers.Y) Feet[Papers.Y].Add({Middle3d - Side * HalfWall, Middle3d + Side * HalfWall, Out, true, true});
        return true;
    }

    UInstancedStaticMeshComponent* FBuilder::Create(int32 Index, AActor& Owner, USceneComponent& Root, const FVector& Offset,
        TFunctionRef<UMaterialInterface*(int32)> Surface) const
    {
        const FGroup& Group = Groups[Index];
        UStaticMesh* Mesh = FrontRoomsWallEdgeMesh::Load(Group.Shape, Group.Finish, Group.Level, Group.Variant);
        if (!Mesh) return nullptr;
        auto* Component = NewObject<UInstancedStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Component);
        Component->ComponentTags = {Tag};
        Component->SetupAttachment(&Root);
        Component->SetRelativeLocation(Offset);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Mesh);
        for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot) Component->SetMaterial(Slot, Surface(Group.Papers[Slot]));
        // The strength goes with the part, so that all strengths can share one material.
        for (const bool bPaper : {false, true}) Component->SetCustomPrimitiveDataFloat(FrontRoomsWallEdgeShader::WearSlot(bPaper), WearAt(Group.Level, bPaper));
        Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Component->SetCanEverAffectNavigation(false);
        Component->SetGenerateOverlapEvents(false);
        Component->RegisterComponent();
        Component->AddInstances(Group.Instances, false, false, false);
        return Component;
    }
}
