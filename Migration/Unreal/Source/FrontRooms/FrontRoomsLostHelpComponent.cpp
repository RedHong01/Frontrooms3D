#include "FrontRoomsLostHelpComponent.h"

#include "Algo/Count.h"
#include "CanvasItem.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "UObject/ConstructorHelpers.h"

namespace Fr = frontrooms::migration;

struct FFrontRoomsLostSheetPrint
{
    FFrontRoomsPhoneMapPlan Plan;
    Fr::LostSheetDocument Document;
    Fr::SheetWall Wall = Fr::SheetWall::North;
    FIntPoint WindowMin;
    FIntPoint WindowSize;
    FIntPoint Cell;
    FIntPoint Goal;
    bool bGoalIsStation = false;
    bool bExitLocked = false;
};

namespace
{
    constexpr int32 SheetWidth = 1536;
    constexpr int32 SheetHeight = 1024;
    constexpr float MetresToCm = 100.f;
    constexpr float CmToMetres = .01f;
    constexpr int32 FirstSheet = 4;
    constexpr int32 RouteLimit = 256;
    const FName PrintSlot(TEXT("Prop_EvacPlan"));
    const FName LostSheetTag(TEXT("FrontRoomsLostSheet"));

    struct FMountedLostSheet
    {
        Fr::SheetSpot Spot;
        Fr::GridCoord Chunk;
        int32 Revision = 0;
        TSharedPtr<const FFrontRoomsLostSheetPrint> Print;
        Fr::LostSheetLatch Latch;
        TWeakObjectPtr<USceneComponent> Parent;
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        TWeakObjectPtr<UStaticMeshComponent> Lens;
        TWeakObjectPtr<UCanvasRenderTarget2D> Texture;
        TSet<FIntPoint> Room;
        int32 Moves = 0;
        float LastMoveAt = 0.f;
        bool bWithdrawing = false;
        bool bRemember = true;

        void Unmount()
        {
            if (UStaticMeshComponent* Glass = Lens.Get()) Glass->DestroyComponent();
            if (UStaticMeshComponent* Frame = Mesh.Get()) Frame->DestroyComponent();
            Lens.Reset();
            Mesh.Reset();
            Texture.Reset();
            Parent.Reset();
        }
    };

    FIntPoint Point(Fr::GridCoord Cell) { return {Cell.x, Cell.y}; }

    FVector WorldPoint(const FTransform& Map, Fr::SheetPosition P)
    {
        return Map.TransformPosition(FVector(P.z * MetresToCm, P.x * MetresToCm, P.y * MetresToCm));
    }

    Fr::SheetPoint LocalXZ(FVector Point)
    {
        return {static_cast<float>(Point.Y * CmToMetres), static_cast<float>(Point.X * CmToMetres)};
    }

    Fr::GridCoord OwnerChunk(const Fr::SheetSpot& Spot)
    {
        const auto Other = Fr::lost_sheet_detail::Step(Spot.cell, Spot.wall);
        const auto A = Spot.cell;
        return Fr::MapGenerator::ChunkOf(Other.x < A.x || Other.y < A.y ? Other : A);
    }

    FVector Face(const FTransform& Map, const Fr::SheetSpot& Spot)
    {
        return WorldPoint(Map, {Spot.center.x, Fr::LostSheetPlacement::CenterHeight, Spot.center.z});
    }

    FTransform WorldPose(const FTransform& Map, const Fr::SheetSpot& Spot)
    {
        const auto Normal = Fr::lost_sheet_detail::Into(Spot.wall);
        const FVector X = Map.TransformVectorNoScale(FVector(-Normal.z, -Normal.x, 0));
        const FVector Z = Map.TransformVectorNoScale(FVector::UpVector);
        return FTransform(FRotationMatrix::MakeFromXZ(X, Z).ToQuat(), Face(Map, Spot), Map.GetScale3D());
    }

    bool SameWall(const Fr::SheetSpot& A, const Fr::SheetSpot& B)
    {
        return A.cell == B.cell && A.wall == B.wall && FMath::Abs(A.along - B.along) < .01f;
    }

    TOptional<FFrontRoomsLostHelpChunk> OwnerOf(const FFrontRoomsLostHelpCallbacks& Bindings, Fr::GridCoord Coord)
    {
        return Bindings.FindChunk ? Bindings.FindChunk(Coord) : TOptional<FFrontRoomsLostHelpChunk>{};
    }

    bool Blocked(UWorld& World, FVector Eye, FVector Point, const AActor* Ignore,
        const FFrontRoomsLostHelpCallbacks& Bindings, bool bArchitectureOnly)
    {
        const FVector Ray = Point - Eye;
        const double Distance = Ray.Size();
        if (Distance < 2.0 || !Bindings.ClassifyBlocker) return false;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontRoomsLostSheetSight), false, Ignore);
        TArray<FHitResult> Hits;
        World.LineTraceMultiByObjectType(Hits, Eye, Eye + Ray * ((Distance - .5) / Distance),
            FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Params);
        for (const FHitResult& Hit : Hits)
        {
            const UPrimitiveComponent* Component = Hit.GetComponent();
            if (!Component) continue;
            const auto Kind = Bindings.ClassifyBlocker(*Component);
            if (Kind == EFrontRoomsSheetBlocker::Architecture ||
                (!bArchitectureOnly && Kind == EFrontRoomsSheetBlocker::Furnishing)) return true;
        }
        return false;
    }

    Fr::SheetPosition Project(const FFrontRoomsLostHelpFrame& Frame, FVector Point)
    {
        if (!Frame.Controller) return {0, 0, -1};
        int32 Width = 0, Height = 0;
        Frame.Controller->GetViewportSize(Width, Height);
        FVector2D Pixel;
        if (Width <= 0 || Height <= 0 || !Frame.Controller->ProjectWorldLocationToScreen(Point, Pixel, true))
            return {0, 0, -1};
        const auto Depth = FVector::DotProduct(Point - Frame.Eye, Frame.Forward.GetSafeNormal()) * CmToMetres;
        return {static_cast<float>(Pixel.X / Width), static_cast<float>(Pixel.Y / Height), static_cast<float>(Depth)};
    }

    bool Hidden(UWorld& World, const FFrontRoomsLostHelpFrame& Frame, const FFrontRoomsLostHelpCallbacks& Bindings,
        const Fr::SheetSpot& Spot)
    {
        const APawn* Pawn = Frame.Controller ? Frame.Controller->GetPawn() : nullptr;
        return Fr::LostSheetPlacement::OutOfSight(Fr::LostSheetPlacement::Samples(Spot.cell, Spot.wall, Spot.along),
            [&](Fr::SheetPosition P) { return Blocked(World, Frame.Eye, WorldPoint(Frame.MapTransform, P), Pawn, Bindings, true); });
    }

    bool PhysicalClear(UWorld& World, const FFrontRoomsLostHelpFrame& Frame,
        const FFrontRoomsLostHelpCallbacks& Bindings, const Fr::SheetSpot& Spot)
    {
        const auto Owner = OwnerOf(Bindings, OwnerChunk(Spot));
        if (!Owner || !IsValid(Owner->Parent) || !Owner->bRoomDressed) return false;
        if (Bindings.WallFixturesClear && !Bindings.WallFixturesClear(Spot)) return false;
        using Placement = Fr::LostSheetPlacement;
        const auto Pose = WorldPose(Frame.MapTransform, Spot);
        const FVector Center = Pose.TransformPosition(FVector((Placement::ClearDeep + Placement::ClearOffFace) * 50.f,
            0, ((Placement::ClearBottom + Placement::ClearTop) * .5f - Placement::CenterHeight) * MetresToCm));
        const FVector Half = FVector((Placement::ClearDeep - Placement::ClearOffFace) * 50.f,
            Placement::ClearAlong * 50.f, (Placement::ClearTop - Placement::ClearBottom) * 50.f) * Pose.GetScale3D().GetAbs();
        TArray<FOverlapResult> Overlaps;
        World.OverlapMultiByObjectType(Overlaps, Center, Pose.GetRotation(),
            FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeBox(Half),
            FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsLostSheetPlacement), false));
        for (const FOverlapResult& Overlap : Overlaps)
        {
            const UPrimitiveComponent* Component = Overlap.GetComponent();
            if (!Component) continue;
            const auto Kind = Bindings.ClassifyBlocker(*Component);
            if (Kind != EFrontRoomsSheetBlocker::Ignore && Kind != EFrontRoomsSheetBlocker::Glass) return false;
        }
        return true;
    }

    FFrontRoomsPhoneMapCell CellFromGrid(const Fr::LostSheetMap& Grid, Fr::GridCoord Cell)
    {
        const auto Edge = [&](Fr::SheetWall Side) {
            return static_cast<EFrontRoomsPhoneMapEdge>(Grid.Edge(Cell, Fr::lost_sheet_detail::Step(Cell, Side)));
        };
        return {Point(Cell), Point(Cell), Edge(Fr::SheetWall::East), Edge(Fr::SheetWall::North),
            Edge(Fr::SheetWall::West), Edge(Fr::SheetWall::South)};
    }

    bool InsideWindow(const FFrontRoomsLostSheetPrint& Print, FIntPoint Cell)
    {
        const FIntPoint Relative = Cell - Print.WindowMin;
        return Relative.X >= 0 && Relative.Y >= 0 && Relative.X < Print.WindowSize.X && Relative.Y < Print.WindowSize.Y;
    }

    TSharedPtr<const FFrontRoomsLostSheetPrint> BuildPrint(const FFrontRoomsLostHelpFrame& Frame,
        const FFrontRoomsLostHelpCallbacks& Bindings, const Fr::SheetSpot& Spot, int32 Sheet, uint64 Token)
    {
        if (!Frame.Play.goal || !Bindings.RouteFrom) return {};
        auto Print = MakeShared<FFrontRoomsLostSheetPrint>();
        Print->Document = {Frame.Floor, Sheet, Token};
        Print->Wall = Spot.wall;
        Print->Cell = Point(Spot.cell);
        Print->Goal = Point(Frame.Play.goal->cell);
        Print->bGoalIsStation = Frame.Play.goal->station;
        Print->bExitLocked = Frame.bExitLocked;

        const bool bAcrossX = Spot.wall == Fr::SheetWall::North || Spot.wall == Fr::SheetWall::South;
        Print->WindowSize = bAcrossX ? FIntPoint(15, 9) : FIntPoint(9, 15);
        Print->WindowMin = Print->Cell - FIntPoint(Print->WindowSize.X / 2, Print->WindowSize.Y / 2);
        FFrontRoomsPhoneMapPlan& Plan = Print->Plan;
        Plan.Floor = Frame.Floor;
        Plan.YouAreHere = Print->Cell;
        if (Frame.bStationFloor && Print->bGoalIsStation) Plan.StationRoom = Frame.StationRoom;
        if (Frame.Eligibility.hasExit && InsideWindow(*Print, Frame.ExitCell)) Plan.Exits.Add(Frame.ExitCell);
        for (int32 Y = 0; Y < Print->WindowSize.Y; ++Y)
        {
            for (int32 X = 0; X < Print->WindowSize.X; ++X)
            {
                const FIntPoint P = Print->WindowMin + FIntPoint(X, Y);
                const Fr::GridCoord Key{P.X, P.Y};
                if (Bindings.QueryPlanCell)
                {
                    if (const auto Cell = Bindings.QueryPlanCell(Key))
                    {
                        auto& Record = Plan.Cells.Add_GetRef(*Cell);
                        Record.Cell = Record.Room = P;
                    }
                }
                else if (Bindings.Grid->IsBuilt(Key)) Plan.Cells.Add(CellFromGrid(*Bindings.Grid, Key));
            }
        }
        const TArray<FIntPoint> Route = Bindings.RouteFrom(Spot.cell);
        if (Route.IsEmpty() || Route[0] != Print->Cell) return {};
        for (const auto Cell : Route)
        {
            if (Plan.Route.Num() == RouteLimit) break;
            if (!Plan.Route.IsEmpty())
            {
                const auto Prev = Plan.Route.Last();
                if (FMath::Abs(Cell.X - Prev.X) + FMath::Abs(Cell.Y - Prev.Y) != 1) break;
            }
            Plan.Route.Add(Cell);
            if (!InsideWindow(*Print, Cell) || Cell == Print->Goal) break;
        }
        Plan.bRouteContinues = !Plan.Route.IsEmpty() && Plan.Route.Last() != Print->Goal;
        return Print;
    }

    FString FloorLabel(int32 Floor)
    {
        if (Floor <= 1) return TEXT("LEVEL 0");
        return Floor > 10 ? TEXT("LEVEL B10+") : FString::Printf(TEXT("LEVEL B%d"), Floor - 1);
    }

    FFrontRoomsPhoneDocument MakeDocument(const FFrontRoomsLostSheetPrint& Print, bool bExitLocked)
    {
        FFrontRoomsPhoneDocument Document;
        Document.Id = UTF8_TO_TCHAR(Print.Document.Id().c_str());
        Document.Title = FString::Printf(TEXT("EGRESS PLAN  /  SHEET A-%d"), Print.Document.sheet);
        Document.Body = bExitLocked
            ? TEXT("YOU ARE HERE. FOLLOW THE ROUTE TO SECURITY. STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.")
            : TEXT("YOU ARE HERE. FOLLOW THE ROUTE TO THE EXIT. EXIT BY STAIR, ONE FLOOR DOWN.");
        Document.Note = FloorLabel(Print.Document.floor) + (bExitLocked
            ? TEXT(" · STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.") : TEXT(" · EXIT BY STAIR, ONE FLOOR DOWN."));
        Document.NoteUse = FName(UTF8_TO_TCHAR(Print.Document.NoteUse(bExitLocked).c_str()));
        Document.Floor = Print.Document.floor;
        Document.bPlan = true;
        return Document;
    }
}

struct FFrontRoomsLostHelpState
{
    Fr::LostWatch Watch;
    Fr::ReplanScheduler Scheduler;
    TOptional<Fr::ReplanProposal> Draft;
    Fr::LostSheetCadence Cadence;
    Fr::LostSheetPredictor Predictor;
    Fr::LostSheetPhoneReader PhoneReader;
    TOptional<FMountedLostSheet> Live;
    TArray<FMountedLostSheet> Seen;
    TSharedPtr<const FFrontRoomsLostSheetPrint> Reading;
    TSharedPtr<const FFrontRoomsLostSheetPrint> PreviousPhoneReading;
    int32 Floor = 0;
    int32 LastStage = 0;
    int32 NextSheet = FirstSheet;
    uint64 NextToken = 1;
    float NextTick = 0.f;
    bool bPhoneOffered = false;
};

namespace
{
    FCanvasTileItem Tile(FVector2D At, FVector2D Size, FLinearColor Colour)
    {
        FCanvasTileItem Item(At, Size, Colour);
        Item.BlendMode = SE_BLEND_Opaque;
        return Item;
    }

    FVector2D PlotPosition(const FFrontRoomsLostSheetPrint& Print, FVector2D Grid)
    {
        const auto Into = Fr::lost_sheet_detail::Into(Print.Wall);
        const auto Right = Fr::lost_sheet_detail::Right(Print.Wall);
        const FVector2D Delta = Grid - FVector2D(Print.Cell.X + .5, Print.Cell.Y + .5);
        return FVector2D(570, 548) + 63.0 * FVector2D(Delta.X * Right.x + Delta.Y * Right.z,
            -Delta.X * Into.x - Delta.Y * Into.z);
    }

    void PrintEdge(UCanvas& Canvas, const FFrontRoomsLostSheetPrint& Print, FIntPoint Cell,
        Fr::SheetWall Side, EFrontRoomsPhoneMapEdge Edge, FLinearColor Ink)
    {
        if (Edge == EFrontRoomsPhoneMapEdge::Open) return;
        const auto D = Fr::lost_sheet_detail::Into(Side);
        const FVector2D Center(Cell.X + .5 + .5 * D.x, Cell.Y + .5 + .5 * D.z);
        const FVector2D Along(-D.z, D.x);
        const FVector2D A = PlotPosition(Print, Center - Along * .5);
        const FVector2D B = PlotPosition(Print, Center + Along * .5);
        if (Edge == EFrontRoomsPhoneMapEdge::Wall)
        {
            Canvas.K2_DrawLine(A, B, 3.6f, Ink);
            return;
        }
        const double HalfGap = Edge == EFrontRoomsPhoneMapEdge::Window ? .23 : Edge == EFrontRoomsPhoneMapEdge::Door ? .17 : .26;
        const FVector2D C = PlotPosition(Print, Center - Along * HalfGap);
        const FVector2D E = PlotPosition(Print, Center + Along * HalfGap);
        Canvas.K2_DrawLine(A, C, 3.6f, Ink);
        Canvas.K2_DrawLine(E, B, 3.6f, Ink);
        if (Edge == EFrontRoomsPhoneMapEdge::Window)
        {
            Canvas.K2_DrawLine(C, E, 1.5f, Ink);
        }
        else if (Edge == EFrontRoomsPhoneMapEdge::Door)
        {
            const auto Leaf = E + (PlotPosition(Print, Center + FVector2D(-D.x, -D.z) * (2 * HalfGap))
                - PlotPosition(Print, Center));
            Canvas.K2_DrawLine(E, Leaf, 2.3f, Ink);
        }
    }

    UStaticMeshComponent* MakeFrame(AActor& Actor, UStaticMesh& Mesh, USceneComponent& Parent,
        const FTransform& Pose, const TCHAR* Name)
    {
        UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(&Actor, MakeUniqueObjectName(&Actor,
            UStaticMeshComponent::StaticClass(), FName(Name)));
        Component->SetStaticMesh(&Mesh);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCastShadow(false);
        Component->ComponentTags.Add(LostSheetTag);
        Component->SetupAttachment(&Parent);
        Actor.AddInstanceComponent(Component);
        Component->RegisterComponent();
        Component->SetWorldTransform(Pose);
        return Component;
    }

    int32 FindPrintSlot(const UStaticMesh& Frame)
    {
        const auto& Slots = Frame.GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            if (Slots[Index].MaterialSlotName == PrintSlot || Slots[Index].ImportedMaterialSlotName == PrintSlot)
                return Index;
        }
        return INDEX_NONE;
    }

    bool IsCurrentMount(const FMountedLostSheet& Sheet, const FFrontRoomsLostHelpCallbacks& Bindings)
    {
        const auto Owner = OwnerOf(Bindings, Sheet.Chunk);
        return Owner && Owner->Revision == Sheet.Revision && IsValid(Owner->Parent) && Owner->Parent == Sheet.Parent.Get()
            && Sheet.Mesh.IsValid() && Sheet.Texture.IsValid();
    }
}

void UFrontRoomsLostHelpComponent::FDeleteState::operator()(FFrontRoomsLostHelpState* Value) const
{
    delete Value;
}

UFrontRoomsLostHelpComponent::UFrontRoomsLostHelpComponent() : State(new FFrontRoomsLostHelpState)
{
    PrimaryComponentTick.bCanEverTick = false;
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Frame(
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_EvacPlacard/Kit_EvacPlacard.Kit_EvacPlacard"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Opaque_OneSided.Widget3DPassThrough_Opaque_OneSided"));
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Glass(
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_EvacPlacardLens/Kit_EvacPlacardLens.Kit_EvacPlacardLens"));
    FrameMesh = Frame.Object;
    LensMesh = Glass.Object;
    PrintMaterial = Material.Object;
}

UFrontRoomsLostHelpComponent::~UFrontRoomsLostHelpComponent() = default;

void UFrontRoomsLostHelpComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    ResetRun();
    Super::EndPlay(Reason);
}

void UFrontRoomsLostHelpComponent::ResetRun()
{
    ResetFloor(0);
    State->PhoneReader.NewRun();
    State->PreviousPhoneReading.Reset();
    State->NextToken = 1;
}

void UFrontRoomsLostHelpComponent::ResetFloor(int32 Floor)
{
    if (State->Live) State->Live->Unmount();
    State->Live.Reset();
    for (auto& Sheet : State->Seen) Sheet.Unmount();
    State->Seen.Reset();
    State->Watch.Reset();
    State->Scheduler.BeginFloor();
    State->Draft.Reset();
    State->Cadence.NewLeg();
    State->Predictor.Reset();
    State->Reading.Reset();
    State->Floor = Floor;
    State->LastStage = 0;
    State->NextTick = 0.f;
    State->NextSheet = FirstSheet;
    State->bPhoneOffered = false;
}

void UFrontRoomsLostHelpComponent::DrawSheet(UCanvas* Canvas, int32 Width, int32 Height)
{
    if (!Canvas || !Drawing || Width != SheetWidth || Height != SheetHeight) return;
    const FFrontRoomsLostSheetPrint& Print = *Drawing;
    const auto Paper = FLinearColor(FColor(244, 241, 232));
    const auto Ink = FLinearColor(FColor(31, 39, 43));
    const auto Grid = FLinearColor(FColor(182, 183, 173));
    const auto RouteColour = FLinearColor(FColor(152, 39, 36));
    auto Fill = Tile(FVector2D::ZeroVector, FVector2D(SheetWidth, SheetHeight), Paper);
    Canvas->DrawItem(Fill);
    UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
    const auto Text = [&](const FString& Words, FVector2D At, float Scale, FLinearColor Colour) {
        if (Font) Canvas->K2_DrawText(Font, Words, At, FVector2D(Scale, Scale), Colour, 0, FLinearColor::Transparent, FVector2D::ZeroVector);
    };

    Text(TEXT("EGRESS PLAN"), FVector2D(70, 54), 3.2f, Ink);
    Text(FloorLabel(Print.Document.floor), FVector2D(795, 66), 2.1f, Ink);
    Text(FString::Printf(TEXT("SHEET A-%d"), Print.Document.sheet), FVector2D(1170, 66), 2.1f, Ink);
    Canvas->K2_DrawLine(FVector2D(70, 132), FVector2D(1465, 132), 4.f, Ink);
    Canvas->K2_DrawLine(FVector2D(1110, 184), FVector2D(1110, 906), 3.f, Ink);
    Text(TEXT("LEGEND"), FVector2D(1153, 190), 2.1f, Ink);
    Text(TEXT("YOU ARE HERE"), FVector2D(1153, 265), 1.65f, Ink);
    Text(TEXT("EGRESS ROUTE"), FVector2D(1153, 324), 1.65f, RouteColour);
    if (Print.bGoalIsStation) Text(TEXT("SECURITY DESK"), FVector2D(1153, 383), 1.65f, Ink);
    Text(TEXT("EXIT / STAIR A"), FVector2D(1153, 443), 1.65f, Ink);

    TMap<FIntPoint, const FFrontRoomsPhoneMapCell*> Shown;
    for (const FFrontRoomsPhoneMapCell& Cell : Print.Plan.Cells)
    {
        Shown.Add(Cell.Cell, &Cell);
        const FVector2D A = PlotPosition(Print, FVector2D(Cell.Cell.X, Cell.Cell.Y));
        const FVector2D B = PlotPosition(Print, FVector2D(Cell.Cell.X + 1, Cell.Cell.Y + 1));
        const FVector2D Low(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
        const FVector2D High(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y));
        auto GridTile = Tile(Low + FVector2D(1, 1), High - Low - FVector2D(2, 2), FLinearColor(FColor(225, 224, 211)));
        Canvas->DrawItem(GridTile);
    }
    for (const FFrontRoomsPhoneMapCell& Cell : Print.Plan.Cells)
    {
        PrintEdge(*Canvas, Print, Cell.Cell, Fr::SheetWall::East, Cell.East, Ink);
        PrintEdge(*Canvas, Print, Cell.Cell, Fr::SheetWall::North, Cell.North, Ink);
        if (!Shown.Contains(Cell.Cell - FIntPoint(1, 0))) PrintEdge(*Canvas, Print, Cell.Cell, Fr::SheetWall::West, Cell.West, Ink);
        if (!Shown.Contains(Cell.Cell - FIntPoint(0, 1))) PrintEdge(*Canvas, Print, Cell.Cell, Fr::SheetWall::South, Cell.South, Ink);
    }
    const auto PlotCell = [&](FIntPoint Cell) { return PlotPosition(Print, FVector2D(Cell.X + .5, Cell.Y + .5)); };
    FVector2D End = PlotCell(Print.Cell);
    for (int32 I = 1; I < Print.Plan.Route.Num(); ++I)
    {
        const FVector2D A = PlotCell(Print.Plan.Route[I - 1]);
        const FVector2D B = PlotCell(Print.Plan.Route[I]);
        End = InsideWindow(Print, Print.Plan.Route[I]) ? B : (A + B) * .5;
        Canvas->K2_DrawLine(A, End, 4.f, RouteColour);
    }
    if (Print.Plan.bRouteContinues)
        Text(TEXT("MATCH LINE"), End + FVector2D(6, -25), 1.25f, RouteColour);
    if (Shown.Contains(Print.Goal))
        Text(Print.bGoalIsStation ? TEXT("SECURITY") : TEXT("EXIT"), PlotCell(Print.Goal) + FVector2D(-22, -23), 1.35f, Ink);
    for (const auto Exit : Print.Plan.Exits)
        Text(TEXT("A"), PlotCell(Exit) + FVector2D(-8, -9), 1.5f, Ink);
    const FVector2D Here = PlotCell(Print.Cell);
    auto HereDot = Tile(Here - FVector2D(6, 6), FVector2D(12, 12), Ink);
    Canvas->DrawItem(HereDot);
    Text(TEXT("YOU ARE HERE"), Here + FVector2D(9, 6), 1.33f, Ink);

    Canvas->K2_DrawLine(FVector2D(70, 926), FVector2D(1465, 926), 2.f, Grid);
    Text(Print.bExitLocked ? TEXT("4  STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.")
        : TEXT("4  EXIT BY STAIR, ONE FLOOR DOWN."), FVector2D(70, 949), 1.65f, Ink);
}

void UFrontRoomsLostHelpComponent::TickLostHelp(const FFrontRoomsLostHelpFrame& Frame, const FFrontRoomsLostHelpCallbacks& Bindings)
{
    if (!State || !GetWorld() || !GetOwner()) return;
    if (State->Floor != Frame.Floor) ResetFloor(Frame.Floor);

    auto& S = *State;
    Fr::ReplanFrame Play = Frame.Play;
    Play.inspecting |= S.Reading.IsValid();
    const FVector LocalFeet = Frame.MapTransform.InverseTransformPosition(Frame.Feet);
    const auto FlatFeet = LocalXZ(LocalFeet);
    const bool bGoalBuilt = Play.goal && Bindings.Grid && Bindings.Grid->IsBuilt(Play.goal->cell);
    const auto Watch = S.Watch.Update({Play.goal, Frame.PlayerCell, FlatFeet.x, FlatFeet.z, Frame.RouteMetres,
        Play.dt, bGoalBuilt, Play.inspecting, Play.threatened});
    Play.stage = S.Watch.Stage();

    if (Watch.replanWanted && Bindings.PrepareReplan && Bindings.FinishReplan)
    {
        auto Eligibility = Frame.Eligibility;
        Eligibility.enabled &= Frame.bLostReplan;
        Eligibility.floor = Frame.Floor;
        S.Scheduler.Request(Eligibility, Play.goal);
    }

    const bool bPhone = IsValid(Frame.Phone) && Frame.Phone->IsActive();
    const std::optional<Fr::LostSheetDocument> Reading = S.Reading ? std::optional(S.Reading->Document) : std::nullopt;
    const auto Phone = S.PhoneReader.Tick(true, bPhone, bPhone && Frame.Phone->IsDead(), Reading, Frame.ReadDeltaSeconds);
    if (bPhone && Phone.file && S.PreviousPhoneReading)
        Frame.Phone->FilePhoneDocument(MakeDocument(*S.PreviousPhoneReading,
            S.PreviousPhoneReading->Document.floor == Frame.Floor ? Frame.bExitLocked : S.PreviousPhoneReading->bExitLocked));
    if (bPhone && Phone.store && S.Reading)
        Frame.Phone->StoreMapPlan(S.Reading->Plan);
    S.PreviousPhoneReading = S.Reading;
    S.bPhoneOffered = Phone.offerPhone;

    if (Frame.bLostSheet && FrameMesh && PrintMaterial && Bindings.Grid && Bindings.FindChunk && Bindings.ClassifyBlocker)
    {
        UWorld& World = *GetWorld();
        const APawn* Pawn = Frame.Controller ? Frame.Controller->GetPawn() : nullptr;
        const auto SightBlocked = [&](Fr::SheetPosition P) {
            return Blocked(World, Frame.Eye, WorldPoint(Frame.MapTransform, P), Pawn, Bindings, false);
        };
        const auto ProjectPoint = [&](Fr::SheetPosition P) { return Project(Frame, WorldPoint(Frame.MapTransform, P)); };
        const auto CanRemove = [&](const FMountedLostSheet& Sheet) {
            const auto Samples = Fr::LostSheetPlacement::Samples(Sheet.Spot.cell, Sheet.Spot.wall, Sheet.Spot.along);
            const auto Visible = Fr::LostSheetPlacement::AnyVisible(Samples, ProjectPoint, SightBlocked);
            return Sheet.Latch.MayRemove(Visible, Sheet.Latch.Glimpsed() && Hidden(World, Frame, Bindings, Sheet.Spot));
        };

        if (S.Live && !IsCurrentMount(*S.Live, Bindings))
        {
            S.Live->Unmount();
            S.Live.Reset();
        }
        if (S.Live)
        {
            auto& Sheet = *S.Live;
            const FVector Center = Face(Frame.MapTransform, Sheet.Spot);
            const auto Metres = static_cast<float>(FVector::Dist(Frame.Eye, Center) * CmToMetres);
            const auto Samples = Fr::LostSheetPlacement::Samples(Sheet.Spot.cell, Sheet.Spot.wall, Sheet.Spot.along);
            const bool bReady = Sheet.Texture.IsValid();
            const bool bInView = bReady && Metres <= 12.f
                && Fr::LostSheetPlacement::InView(Project(Frame, Center), Samples, SightBlocked);
            if (Sheet.Latch.Step(bReady, bInView, Metres))
            {
                S.Cadence.Seen();
                S.Seen.Add(MoveTemp(Sheet));
                S.Live.Reset();
                auto Remembered = Algo::CountIf(S.Seen, [](const FMountedLostSheet& Seen) { return Seen.bRemember; });
                for (auto& Seen : S.Seen)
                {
                    if (Remembered <= Fr::LostSheetPlacement::MaxSnapshots) break;
                    if (Seen.bRemember)
                    {
                        Seen.bRemember = false;
                        --Remembered;
                    }
                }
            }
        }

        if (Play.now >= S.NextTick)
        {
            S.NextTick = Play.now + Fr::LostSheetPlacement::SlowTickSeconds;
            if (Play.stage == 0 && S.LastStage > 0)
            {
                S.Cadence.NewLeg();
                S.Predictor.Reset();
                if (S.Live) S.Live->bWithdrawing = true;
            }
            S.LastStage = Play.stage;
            S.Cadence.Walk(S.Watch.WalkedSinceProgress());

            const auto Mount = [&](FMountedLostSheet& Sheet, const FFrontRoomsLostHelpChunk& Chunk) {
                if (!IsValid(Chunk.Parent) || !Sheet.Print) return false;
                const auto Slot = FindPrintSlot(*FrameMesh);
                if (Slot == INDEX_NONE) return false;
                auto* Target = UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(this,
                    UCanvasRenderTarget2D::StaticClass(), SheetWidth, SheetHeight);
                if (!IsValid(Target)) return false;
                Target->OnCanvasRenderTargetUpdate.AddDynamic(this, &UFrontRoomsLostHelpComponent::DrawSheet);
                Drawing = Sheet.Print.Get();
                Target->FastUpdateResource();
                Drawing = nullptr;
                Target->OnCanvasRenderTargetUpdate.RemoveDynamic(this, &UFrontRoomsLostHelpComponent::DrawSheet);

                const auto Pose = WorldPose(Frame.MapTransform, Sheet.Spot);
                auto* Mesh = MakeFrame(*GetOwner(), *FrameMesh, *Chunk.Parent, Pose, TEXT("EGRESSLiveSheet"));
                if (Mesh)
                {
                    auto* Material = UMaterialInstanceDynamic::Create(PrintMaterial, Mesh);
                    Material->SetTextureParameterValue(TEXT("SlateUI"), Target);
                    Material->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor::White);
                    Mesh->SetMaterial(Slot, Material);
                    if (LensMesh)
                    {
                        auto* Lens = MakeFrame(*GetOwner(), *LensMesh, *Mesh, Pose, TEXT("EGRESSLiveSheetLens"));
                        Lens->SetCullDistance(600.f);
                        Sheet.Lens = Lens;
                    }
                    Sheet.Mesh = Mesh;
                    Sheet.Texture = Target;
                    Sheet.Parent = Chunk.Parent;
                }
                return Mesh != nullptr;
            };

            for (int32 I = S.Seen.Num() - 1; I >= 0; --I)
            {
                auto& Seen = S.Seen[I];
                if (IsCurrentMount(Seen, Bindings)) continue;
                Seen.Unmount();
                const auto Chunk = OwnerOf(Bindings, Seen.Chunk);
                if (!Seen.bRemember || (Chunk && Chunk->Revision != Seen.Revision))
                {
                    S.Seen.RemoveAt(I);
                    continue;
                }
                if (Chunk && Chunk->bRoomDressed && Hidden(World, Frame, Bindings, Seen.Spot)) Mount(Seen, *Chunk);
            }
            if (S.Live && S.Live->bWithdrawing)
            {
                if (CanRemove(*S.Live))
                {
                    S.Live->Unmount();
                    S.Live.Reset();
                }
            }
            else if (Play.Hold() == Fr::ReplanHold::None)
            {
                const bool bHang = !S.Live && S.Cadence.Due(Play.stage, false);
                bool bMove = false;
                std::vector<Fr::SheetOpening> Openings;
                int32 Predicted = -1;
                if (bHang || S.Live)
                {
                    const auto Eye = LocalXZ(Frame.MapTransform.InverseTransformPosition(Frame.Eye));
                    const auto Velocity = LocalXZ(Frame.MapTransform.InverseTransformVectorNoScale(Frame.Velocity));
                    const auto Look = LocalXZ(Frame.MapTransform.InverseTransformVectorNoScale(Frame.Forward));
                    Openings = Fr::LostSheetPlacement::Openings(*Bindings.Grid, Frame.PlayerCell, Eye, Velocity, Look);
                    Predicted = S.Predictor.Update(Openings, Play.now);
                }
                if (S.Live)
                {
                    const bool bSameRoom = Predicted < 0 || S.Live->Room.Contains(Point(Openings[Predicted].into));
                    bMove = Fr::LostSheetLatch::MoveDue(S.Live->Latch.Seen(), S.Live->bWithdrawing, S.Live->Moves,
                        Play.now - S.Live->LastMoveAt, S.Live->Room.Contains(Point(Frame.PlayerCell)), bSameRoom) && CanRemove(*S.Live);
                    if (bMove) S.Live->LastMoveAt = Play.now;
                }
                if (bHang || bMove)
                {
                    const auto Candidates = Fr::LostSheetPlacement::Candidates(*Bindings.Grid, Openings, Predicted);
                    const auto Chosen = Fr::LostSheetPlacement::FirstFit(Candidates,
                        [&](const Fr::SheetSpot& Spot) { return PhysicalClear(World, Frame, Bindings, Spot); },
                        [&](const Fr::SheetSpot& Spot) { return Hidden(World, Frame, Bindings, Spot); });
                    if (Chosen && (!S.Live || !SameWall(S.Live->Spot, *Chosen)))
                    {
                        const auto Coord = OwnerChunk(*Chosen);
                        const auto Chunk = OwnerOf(Bindings, Coord);
                        const int32 Number = S.Live ? S.Live->Print->Document.sheet : S.NextSheet;
                        if (Chunk)
                        {
                            FMountedLostSheet Sheet;
                            Sheet.Spot = *Chosen;
                            Sheet.Chunk = Coord;
                            Sheet.Revision = Chunk->Revision;
                            Sheet.Print = BuildPrint(Frame, Bindings, *Chosen, Number, S.NextToken);
                            Sheet.LastMoveAt = Play.now;
                            for (const auto Cell : Bindings.Grid->Room(Chosen->cell)) Sheet.Room.Add(Point(Cell));
                            if (Mount(Sheet, *Chunk))
                            {
                                ++S.NextToken;
                                if (S.Live)
                                {
                                    Sheet.Moves = S.Live->Moves + 1;
                                    S.Live->Unmount();
                                }
                                else ++S.NextSheet;
                                S.Live = MoveTemp(Sheet);
                            }
                        }
                    }
                }
            }
        }
    }

    const auto Step = S.Scheduler.Update(Play);
    switch (Step)
    {
    case Fr::ReplanTick::Cancelled:
        S.Draft.Reset();
        break;
    case Fr::ReplanTick::Waiting:
        S.Draft.Reset();
        break;
    case Fr::ReplanTick::FrameA:
        if (Bindings.PrepareReplan)
        {
            auto Draft = Bindings.PrepareReplan(Frame.PlayerCell, S.Scheduler.Count() + 1, S.Watch.Metres());
            if (Draft.scope == Fr::ReplanScope::Wait) break;
            if (Draft.miss != Fr::ReplanMiss::None)
            {
                S.Scheduler.Failed(Play.now);
                break;
            }
            S.Draft = MoveTemp(Draft);
            S.Scheduler.ProposalReady();
        }
        break;
    case Fr::ReplanTick::FrameB:
        if (S.Draft && Bindings.FinishReplan && Bindings.FinishReplan(*S.Draft, Frame.PlayerCell))
        {
            S.Scheduler.Committed();
            S.Watch.Reset();
        }
        else S.Scheduler.Failed(Play.now);
        S.Draft.Reset();
        break;
    default:
        break;
    }
}

TOptional<FFrontRoomsReadableSheet> UFrontRoomsLostHelpComponent::FindReadableSheet(FVector Eye, FVector Forward,
    float ReachCm, const FFrontRoomsLostHelpCallbacks& Bindings) const
{
    if (!State || !GetWorld() || !Bindings.ClassifyBlocker || ReachCm <= 0) return {};
    Forward = Forward.GetSafeNormal();
    auto Nearest = static_cast<double>(ReachCm);
    TOptional<FFrontRoomsReadableSheet> Target;
    const auto TryRead = [&](const FMountedLostSheet& Sheet) {
        UStaticMeshComponent* Mesh = Sheet.Mesh.Get();
        if (!Mesh || !Sheet.Texture.IsValid() || !IsCurrentMount(Sheet, Bindings)) return;
        const auto& Pose = Mesh->GetComponentTransform();
        const FVector Normal = Pose.GetUnitAxis(EAxis::X);
        const auto Facing = FVector::DotProduct(Forward, Normal);
        if (Facing >= -0.001 || FVector::DotProduct(Eye - Pose.GetLocation(), Normal) <= 0) return;
        const auto Distance = FVector::DotProduct(Pose.GetLocation() - Eye, Normal) / Facing;
        if (Distance <= 0 || Distance >= Nearest) return;
        const FVector At = Eye + Forward * Distance;
        const FVector Local = Pose.InverseTransformPosition(At);
        if (FMath::Abs(Local.Y) > Fr::LostSheetPlacement::FrameWidth * 50.f
            || FMath::Abs(Local.Z) > Fr::LostSheetPlacement::FrameHeight * 50.f) return;
        const APlayerController* Player = GetWorld()->GetFirstPlayerController();
        if (Blocked(*GetWorld(), Eye, At, Player ? Player->GetPawn() : nullptr, Bindings, false)) return;
        Nearest = Distance;
        Target = FFrontRoomsReadableSheet{Sheet.Print->Document.target, Pose.GetLocation(), Sheet.Texture.Get()};
    };
    if (State->Live) TryRead(*State->Live);
    for (const auto& Sheet : State->Seen) TryRead(Sheet);
    return Target;
}

bool UFrontRoomsLostHelpComponent::OpenSheet(uint64 Id)
{
    if (!State || Id == 0) return false;
    const auto Read = [&](const FMountedLostSheet& Sheet) {
        if (!Sheet.Mesh.IsValid() || !Sheet.Texture.IsValid() || Sheet.Print->Document.target != Id) return false;
        State->Reading = Sheet.Print;
        State->bPhoneOffered = false;
        return true;
    };
    if (State->Live && Read(*State->Live)) return true;
    for (const auto& Sheet : State->Seen)
        if (Read(Sheet)) return true;
    return false;
}

void UFrontRoomsLostHelpComponent::CloseSheet()
{
    if (!State) return;
    State->Reading.Reset();
    State->bPhoneOffered = false;
}

bool UFrontRoomsLostHelpComponent::IsReadingSheet() const { return State && State->Reading.IsValid(); }
bool UFrontRoomsLostHelpComponent::PhoneOffered() const { return State && State->bPhoneOffered; }

bool UFrontRoomsLostHelpComponent::RaisePhoneFromSheet(UFrontRoomsPlayerPhoneComponent& Phone,
    float InspectionAge, float CancelAfter)
{
    if (!IsReadingSheet() || !Fr::LostSheetPhoneReader::MayRaiseMap(PhoneOffered(), InspectionAge, CancelAfter)) return false;
    if (!Phone.RaiseOnMap(State->Reading->Document.floor)) return false;
    CloseSheet();
    return true;
}

int32 UFrontRoomsLostHelpComponent::LostStage() const { return State ? State->Watch.Stage() : 0; }
int32 UFrontRoomsLostHelpComponent::ReplansCommitted() const { return State ? State->Scheduler.Count() : 0; }
