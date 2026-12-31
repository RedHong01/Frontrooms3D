#include "FrontRoomsProceduralWarnLook.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayBody.h"
#include "FrontRoomsWarnLookAssets.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SceneViewExtension.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsWarnLook, Log, All);

using namespace FrontRoomsAirRenderer;
using frontrooms::migration::EdgeKind;
using frontrooms::migration::GridCoord;
using frontrooms::migration::MapGenerator;
using frontrooms::migration::ZoneTheme;
namespace WarnRelay = frontrooms::migration::relay;

namespace
{
    // Metres of walking: a square that is the real place, the ring in which the lamps are out, where the colour begins to go, and the lead of
    // the squares it is heading for.
    constexpr float RealPlace = 40.f, CoreMetres = 7.5f, LossFrom = 30.f, LeadMetres = 7.51f;
    constexpr double Tile = 300.;

    TAutoConsoleVariable<int32> WarnLookEnabled(TEXT("FrontRooms.WarnLook"), 1,
        TEXT("The black and white look round the pursuer: 1 on, 0 off."));

    uint32 WarnByte(double Share)
    {
        return static_cast<uint32>(FMath::Clamp(FMath::RoundToInt32(Share * 255.), 0, 255));
    }

    uint32 WarnShort(double Share)
    {
        return static_cast<uint32>(FMath::Clamp(FMath::RoundToInt32(Share * 65535.), 0, 65535));
    }

    float WarnStep(float From, float To, float Value)
    {
        return FMath::SmoothStep(From, To, Value);
    }

    float FlatMetres(FVector A, FVector B)
    {
        return static_cast<float>(FVector::Dist2D(A, B) * .01);
    }

    FVector3f MapMetres(FVector Centimetres) { return UFrontRoomsWarnLookSubsystem::PictureMetres(Centimetres); }
}

// ---------------------------------------------------------------- the map

FIntPoint FFrontRoomsWarnMap::Beside(FIntPoint Cell, int32 Side)
{
    return Cell + (Side == 0 ? FIntPoint(1, 0) : Side == 1 ? FIntPoint(-1, 0) : Side == 2 ? FIntPoint(0, 1) : FIntPoint(0, -1));
}

FIntPoint FFrontRoomsWarnMap::CellAt(FVector Place) const
{
    const FVector Local = World.GetActorTransform().InverseTransformPosition(Place);
    return FIntPoint(FMath::FloorToInt32(Local.Y / Tile), FMath::FloorToInt32(Local.X / Tile));
}

FVector FFrontRoomsWarnMap::CentreOf(FIntPoint Cell) const
{
    return World.GetActorTransform().TransformPosition(FVector((Cell.Y + .5) * Tile, (Cell.X + .5) * Tile, 0.));
}

bool FFrontRoomsWarnMap::IsBuilt(FIntPoint Cell) const
{
    return World.RelayCellLoaded(Cell) && !World.RelaySanctuary(Cell);
}

FFrontRoomsWarnMap::ESide FFrontRoomsWarnMap::KindOf(FIntPoint Cell, FIntPoint Next) const
{
    if (!IsBuilt(Cell) || !IsBuilt(Next)) return ESide::Closed;
    switch (World.TryRuntimeEdge(Cell, Next).Get(EdgeKind::Wall))
    {
    case EdgeKind::Open: return ESide::Open;
    case EdgeKind::Arch: return ESide::Arch;
    case EdgeKind::Door: return ESide::Door;
    default: return ESide::Closed;
    }
}

WarnRelay::AcousticPassage FFrontRoomsWarnMap::PassageOf(FIntPoint Cell, FIntPoint Next) const
{
    return World.RelayPassage(Cell, Next);
}

FVector2f FFrontRoomsWarnMap::OpeningOn(FIntPoint Cell, int32 Side) const
{
    double Width = 100.;
    const FVector Off = World.GetActorTransform().InverseTransformVector(World.RelayCrossingPoint(Cell, Beside(Cell, Side), &Width) - CentreOf(Cell));
    return FVector2f(static_cast<float>((Side < 2 ? Off.X : Off.Y) * .01), static_cast<float>(Width * .01));
}

bool FFrontRoomsWarnMap::IsPapered(FIntPoint Cell) const
{
    const GridCoord At{Cell.X, Cell.Y};
    const auto Layout = World.Opening ? World.Opening->StreamingStationLayout() : TOptional<frontrooms::migration::StartGroupLayout>{};
    if ((Layout && Layout->InStation(At)) || World.IsRunRoomCell(At)) return false;
    const GridCoord Chunk = MapGenerator::ChunkOf(At);
    const auto* Loaded = World.Chunks.Find(FIntPoint(Chunk.x, Chunk.y));
    const auto* Row = Loaded ? Loaded->WallRowCells.FindByPredicate([Cell](const auto& Item) { return Item.X == Cell.X && Item.Y == Cell.Y; }) : nullptr;
    return Loaded && (!Row || Row->Theme != static_cast<uint8>(ZoneTheme::Office));
}

float FFrontRoomsWarnMap::CeilingOf(FIntPoint Cell) const
{
    return World.RelayCeiling(Cell) * .01f;
}

float FFrontRoomsWarnMap::LampOf(FIntPoint Cell) const
{
    return World.RelayLampLevel(Cell);
}

float FFrontRoomsWarnMap::LampShareOf(FIntPoint Cell) const
{
    return World.LampShareNearRelay(Cell);
}

TConstArrayView<FColor> FFrontRoomsWarnMap::Arrows() const
{
    return World.GetWallArrows();
}

uint32 FFrontRoomsWarnMap::Revision() const
{
    uint32 Sum = HashCombineFast(::GetTypeHash(World.LoadedRevision), ::GetTypeHash(World.LoadedFloor));
    for (const auto& Chunk : World.Chunks)
        Sum += HashCombineFast(GetTypeHash(Chunk.Key), ::PointerHash(Chunk.Value.Snapshot.Get()));
    if (World.Opening)
        Sum = HashCombineFast(Sum, World.Opening->bTitleStartAreaReturned + 2 * World.Opening->Reservation.startAreaCleared);
    return Sum;
}

FFrontRoomsWarnMap::FSquare FFrontRoomsWarnMap::Read(FIntPoint Cell) const
{
    FSquare Square;
    Square.Cell = Cell;
    Square.Middle = Square.HalfWidth = 0;
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const ESide Kind = Square.Kinds[Side] = KindOf(Cell, Beside(Cell, Side));
        uint32 Middle = 128, HalfWidth = 128;
        if (Kind >= ESide::Arch)
        {
            const FVector2f Opening = OpeningOn(Cell, Side);
            Middle = WarnByte(Opening.X / 3. + .5);
            HalfWidth = WarnByte(Opening.Y / 3.);
        }
        Square.Middle |= Middle << (8 * Side);
        Square.HalfWidth |= HalfWidth << (8 * Side);
    }
    Square.Ceiling = CeilingOf(Cell);
    Square.bPaper = IsPapered(Cell);
    return Square;
}

TMap<FIntPoint, float> FFrontRoomsWarnMap::Ways(FVector Feet, FVector Heading, bool bWalks, float Cap) const
{
    TMap<FIntPoint, float> Found;
    const FIntPoint Root = CellAt(Feet);
    const auto Built = [this](GridCoord Cell) { return IsBuilt({Cell.x, Cell.y}); };
    const auto Passage = [this](GridCoord A, GridCoord B) { return World.RelayPassage({A.x, A.y}, {B.x, B.y}); };
    const auto Passable = [this](FIntPoint A, FIntPoint B) { return KindOf(A, B) != ESide::Closed; };
    WarnRelay::PathField Field(Cap);
    const int32 Ring = FMath::CeilToInt32(Cap / WarnRelay::OrthogonalMetres) + 1;
    const auto Take = [&](FIntPoint From, float Offset)
    {
        Field.Build({From.X, From.Y}, {}, Built, Passage);
        for (int32 Y = -Ring; Y <= Ring; ++Y)
            for (int32 X = -Ring; X <= Ring; ++X)
            {
                const FIntPoint Cell = From + FIntPoint(X, Y);
                const float Metres = Field.At({Cell.X, Cell.Y}).metres;
                if (!FMath::IsFinite(Metres)) continue;
                float& Least = Found.FindOrAdd(Cell, MAX_flt);
                Least = FMath::Min(Least, Metres + Offset);
            }
    };

    // Two roots, its own square and the one it leans to, so that everything slides with it instead of stepping.
    Take(Root, FlatMetres(Feet, CentreOf(Root)));
    const FVector Local = World.GetActorTransform().InverseTransformVector(Feet - CentreOf(Root));
    const int32 Lean = FMath::Abs(Local.Y) > FMath::Abs(Local.X) ? (Local.Y >= 0. ? 0 : 1) : (Local.X >= 0. ? 2 : 3);
    const FIntPoint Beyond = Beside(Root, Lean);
    if (Passable(Root, Beyond)) Take(Beyond, FlatMetres(Feet, CentreOf(Beyond)));

    // While it walks the look runs ahead of it, up to five squares of free way along its heading.
    if (bWalks)
    {
        const FVector Way = World.GetActorTransform().InverseTransformVector(Heading);
        const int32 Ahead = FMath::Abs(Way.Y) > FMath::Abs(Way.X) ? (Way.Y >= 0. ? 0 : 1) : (Way.X >= 0. ? 2 : 3);
        FIntPoint Lead = Root;
        int32 Free = 0;
        for (; Free < 5 && Passable(Lead, Beside(Lead, Ahead)); ++Free) Lead = Beside(Lead, Ahead);
        const FVector Axis = CentreOf(Beside(Root, Ahead)) - CentreOf(Root);
        const float Slide = Free == 5 ? FMath::Clamp(static_cast<float>(((Feet - CentreOf(Root)) | Axis.GetSafeNormal()) * .01), -1.5f, 1.5f) : 0.f;
        if (Free > 0) Take(Lead, LeadMetres - Slide);
    }
    return Found;
}

// ---------------------------------------------------------------- the record

bool UFrontRoomsWarnLookSubsystem::IsEnabled()
{
    return WarnLookEnabled.GetValueOnGameThread() != 0;
}

FVector3f UFrontRoomsWarnLookSubsystem::PictureMetres(FVector Centimetres)
{
    return FVector3f(static_cast<float>(Centimetres.Y * .01), static_cast<float>(Centimetres.Z * .01), static_cast<float>(Centimetres.X * .01));
}

bool UFrontRoomsWarnLookSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFrontRoomsWarnLookSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsWarnLookSubsystem, STATGROUP_Tickables);
}

void UFrontRoomsWarnLookSubsystem::Fill(FRecord& Record, const AFrontRoomsProceduralWorld& World, TConstArrayView<FFrontRoomsWarnNumber> Numbers,
    FVector PlayerFeet)
{
    const FFrontRoomsWarnMap Map(World);
    const uint32 Revision = Map.Revision();
    if (BuildingFor != Revision || Building.Num() != FRecord::Side * FRecord::Side)
    {
        BuildingFor = Revision;
        Building.Reset();
        Building.SetNum(FRecord::Side * FRecord::Side);
    }

    Record.MapCorner = MapMetres(World.GetActorLocation());
    Record.MiddleSquare = Map.CellAt(PlayerFeet);
    Record.Squares.Init(FWarnSquare(), FRecord::Side * FRecord::Side);
    const auto Holds = [&](FIntPoint Cell)
    {
        const FIntPoint Off = Cell - Record.MiddleSquare;
        return FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y)) <= FRecord::Reach && Map.IsBuilt(Cell);
    };

    // A square that is black and white, on its way there or back: its openings toward the others keep their strip until it is real again.
    const float Turned = Record.Tuning.Reach + 3.99f;
    TBitArray<> Panel(false, FRecord::Side * FRecord::Side);
    for (const auto& Item : Numbers)
    {
        if (!Holds(Item.Cell)) continue;
        const int32 Index = FRecord::Index(Item.Cell);
        FWarnSquare& Square = Record.Squares[Index];
        Square.Cell = Item.Cell;
        Square.Number = Item.Number;
        Square.LossDark = WarnShort(Item.Loss) | WarnShort(Item.Dark) << 16;
        Panel[Index] = Item.bGrey || Item.Number < Turned;
    }

    const auto IsPanel = [&](FIntPoint Cell)
    {
        const int32 Index = FRecord::Index(Cell);
        return Record.Squares[Index].Cell == Cell && Panel[Index];
    };
    const TConstArrayView<FColor> Arrows = Map.Arrows();
    for (int32 Index = 0; Index < Record.Squares.Num(); ++Index)
    {
        FWarnSquare& Square = Record.Squares[Index];
        if (Square.Cell.X == MIN_int32) continue;
        auto& Place = Building[Index];
        if (Place.Cell != Square.Cell) Place = Map.Read(Square.Cell);
        Square.Sides = 1u << 17 | (Place.bPaper ? 1u << 16 : 0u);
        for (int32 Side = 0; Side < 4; ++Side)
        {
            // 0 flat (a wall, or nothing to carry over), 1 the field runs on, 2 the line lies in this opening, 3 in this doorway or door
            using ESide = FFrontRoomsWarnMap::ESide;
            const ESide Kind = Place.Kinds[Side];
            if (Kind != ESide::Open) Square.Sides |= 1u << (12 + Side);
            if (Kind == ESide::Closed) continue;
            const bool bSplit = Panel[Index] != IsPanel(FFrontRoomsWarnMap::Beside(Square.Cell, Side));
            Square.Sides |= 1u << (8 + Side) | (bSplit ? Kind == ESide::Open ? 2u : 3u : 1u) << (2 * Side);
        }
        Square.Middle = Place.Middle;
        Square.HalfWidth = Place.HalfWidth;
        Square.LampCeiling = WarnShort(FMath::Clamp(Map.LampOf(Square.Cell), 0.f, 1.f)) | WarnShort(Place.Ceiling / 8.f) << 16;
        if (Arrows.Num() == Record.Squares.Num())
        {
            const FColor Arrow = Arrows[Index];
            Square.Arrow = Arrow.R | uint32(Arrow.G) << 8 | uint32(Arrow.B) << 16 | uint32(Arrow.A) << 24;
        }
    }
}

void UFrontRoomsWarnLookSubsystem::FillScreenLamps(FRecord& Record, const AFrontRoomsProceduralWorld& World, FVector Eye) const
{
    for (int32 Index = 0; Index < 4; ++Index) Record.Lamps[Index] = FVector4f::Zero();
    const auto Put = [&Record](FVector3f Place, float Strength)
    {
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (Record.Lamps[Index].W >= Strength) continue;
            for (int32 Later = 3; Later > Index; --Later) Record.Lamps[Later] = Record.Lamps[Later - 1];
            Record.Lamps[Index] = FVector4f(Place, Strength);
            return;
        }
    };
    const FFrontRoomsWarnMap Map(World);
    const FVector3f At = MapMetres(Eye);
    const FIntPoint Own = Map.CellAt(Eye);
    for (int32 Y = -3; Y <= 3; ++Y)
        for (int32 X = -3; X <= 3; ++X)
        {
            const FIntPoint Cell = Own + FIntPoint(X, Y);
            const float Level = FMath::Min(Map.LampOf(Cell), 1.f);
            if (Level <= .01f) continue;
            const FVector3f Place = MapMetres(Map.CentreOf(Cell)) + FVector3f(0.f, Map.CeilingOf(Cell) - .05f, 0.f);
            const float Distance = FVector3f::Distance(Place, At);
            const float Strength = Level * FMath::Clamp(1.f - Distance / 10.f, 0.f, 1.f) / (1.f + Distance * Distance / 9.f);
            if (Strength > .004f) Put(Place, Strength);
        }
    if (Record.PursuerLight.W > 0.f)
    {
        const FVector3f Place(Record.PursuerLight);
        const float Distance = FVector3f::Distance(Place, At);
        if (Distance < 12.f) Put(Place, Record.PursuerLight.W * (1.f - Distance / 12.f) / (1.f + Distance * Distance / 16.f));
    }
}

void UFrontRoomsWarnLookSubsystem::TurnBed(FRecord& Record, FVector Forward, float DeltaSeconds)
{
    const double East = FMath::Abs(Forward.Y), North = FMath::Abs(Forward.X);
    if (BedTurn >= 1.f && (bBedAlongEast ? North > 1.73 * East : East > 1.73 * North))
    {
        bBedAlongEast = !bBedAlongEast;
        BedTurn = 0.f;
    }
    BedTurn = FMath::Min(1.f, BedTurn + DeltaSeconds * 2.f);
    Record.BedAxis = bBedAlongEast ? 1.f : 0.f;
    Record.BedTurn = BedTurn;
}

FVector4f UFrontRoomsWarnLookSubsystem::PursuerLight(const AFrontRoomsRelayActor& Pursuer)
{
    const auto* Body = Pursuer.FindComponentByClass<UFrontRoomsRelayBodyComponent>();
    FVector Place, Direction;
    if (!Body || Pursuer.IsHidden() || !Body->GetBodyLocator(TEXT("lens"), Place, Direction)) return FVector4f::Zero();
    const float Intensity = 1.6f * Body->LensLightLevel();
    return Intensity > 0.f ? FVector4f(MapMetres(Place), FMath::Clamp(Intensity * .5f, .3f, 1.5f)) : FVector4f::Zero();
}

bool UFrontRoomsWarnLookSubsystem::LoadArt()
{
    if (!bTriedArt)
    {
        bTriedArt = true;
        BedN = LoadObject<UTexture2D>(nullptr, *FrontRoomsWarnLookAssets::ObjectPath(TEXT("SlotBedN")));
        BedM = LoadObject<UTexture2D>(nullptr, *FrontRoomsWarnLookAssets::ObjectPath(TEXT("SlotBedM")));
        Print = LoadObject<UTexture2DArray>(nullptr, TEXT("/Game/FrontRooms/RuntimeMaterials/Print/FR_Print_HardEdge.FR_Print_HardEdge"));
        Cue = LoadObject<UTexture2DArray>(nullptr, TEXT("/Game/FrontRooms/RuntimeMaterials/Print/FR_Cue_HardEdge.FR_Cue_HardEdge"));
        if (!BedN || !BedM) UE_LOG(LogFrontRoomsWarnLook, Error, TEXT("The glass textures of the black and white look are missing; it is not drawn."));
    }
    return BedN && BedM;
}

bool UFrontRoomsWarnLookSubsystem::Publish(FRecord& Record)
{
    if (!IsEnabled() || !FApp::CanEverRender() || !LoadArt()) return false;
    if (!View) View = FSceneViewExtensions::NewExtension<FWarnLookView>(GetWorld());
    Record.BedN = BedN;
    Record.BedM = BedM;
    Record.Print = Print;
    Record.Cue = Cue;
    // The lowest quality has the original's lighter set of the handhelds: flat pixels, lit by their own square's lamp.
    static const auto* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.PostProcessQuality"));
    Record.bLite |= Quality && Quality->GetInt() <= 0;
    return View->Publish(Record);
}

bool UFrontRoomsWarnLookSubsystem::Show(FRecord&& Record)
{
    Last = MoveTemp(Record);
    if (!Publish(Last))
    {
        Hide();
        return false;
    }
    if (!bShown) MarkAgain = 0.f;
    bShown = bFed = true;
    return true;
}

void UFrontRoomsWarnLookSubsystem::Hide()
{
    if (View) View->Clear();
    ClearMarks();
    bShown = false;
    if (!Last.Squares.IsEmpty()) Last = FRecord();
}

// ---------------------------------------------------------------- the marks of phone and pursuer

void UFrontRoomsWarnLookSubsystem::Mark()
{
    // Parts are only added while the look runs: each switch builds a component's render state again.
    const auto Take = [this](UPrimitiveComponent& Part, int32 Stencil)
    {
        if (Part.bRenderCustomDepth) return;
        Part.SetCustomDepthStencilValue(Stencil);
        Part.SetRenderCustomDepth(true);
        Marked.Add(&Part);
    };
    const auto* Player = GetWorld()->GetFirstPlayerController();
    if (const APawn* Pawn = Player ? Player->GetPawn() : nullptr)
        Pawn->ForEachComponent<UPrimitiveComponent>(false, [&](UPrimitiveComponent* Part)
        {
            if (Part->FirstPersonPrimitiveType == EFirstPersonPrimitiveType::FirstPerson) Take(*Part, HandStencil);
        });
    for (TActorIterator<AFrontRoomsRelayActor> Pursuer(GetWorld()); Pursuer; ++Pursuer)
        Pursuer->ForEachComponent<UPrimitiveComponent>(false, [&](UPrimitiveComponent* Part) { Take(*Part, PursuerStencil); });
}

void UFrontRoomsWarnLookSubsystem::ClearMarks()
{
    for (const auto& Part : Marked)
        if (Part.IsValid()) Part->SetRenderCustomDepth(false);
    Marked.Reset();
}

// ---------------------------------------------------------------- the frame

AFrontRoomsProceduralWorld* UFrontRoomsWarnLookSubsystem::FindMap()
{
    if (auto* Map = CurrentMap.Get(); Map && Map->IsActorTickEnabled()) return Map;
    CurrentMap = nullptr;
    // The slot that is prepared behind the title does not tick.
    for (TActorIterator<AFrontRoomsProceduralWorld> Map(GetWorld()); Map; ++Map)
        if (Map->IsActorTickEnabled())
        {
            CurrentMap = *Map;
            FramesToWarm = 2;
            break;
        }
    return CurrentMap.Get();
}

// Both draws without changing a pixel, and the marks, in the first two frames of a run and when a pursuer has come: so their pipelines are
// there before the look needs them.
bool UFrontRoomsWarnLookSubsystem::Warm(const AFrontRoomsProceduralWorld* Map)
{
    const auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Map || !Player || !Player->GetPawn() || !IsEnabled() || !FApp::CanEverRender()) return false;
    if (MarkAgain <= 0.f)
    {
        MarkAgain = .1f;
        TActorIterator<AFrontRoomsRelayActor> Pursuer(GetWorld());
        if (Pursuer && PreparedPursuer != *Pursuer)
        {
            PreparedPursuer = *Pursuer;
            FramesToWarm = FMath::Max(FramesToWarm, 1);
        }
    }
    if (FramesToWarm <= 0) return false;
    --FramesToWarm;
    FRecord Record;
    Record.bWarm = true;
    if (!Publish(Record)) return false;
    Mark();
    return true;
}

void UFrontRoomsWarnLookSubsystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // The frame in which the game is paused still comes by here, but the world gives no record any more. The last one stands until it goes on.
    if (GetWorld()->IsPaused()) return;
    Clock = FMath::Fmod(Clock + DeltaSeconds, 600.f);
    MarkAgain -= DeltaSeconds;
    AFrontRoomsProceduralWorld* Map = FindMap();
#if !UE_BUILD_SHIPPING
    if (!bFed && Stage.IsSet() && IsEnabled()) ShowStage(Map, DeltaSeconds);
#endif
    if (bFed)
    {
        if (MarkAgain <= 0.f)
        {
            Mark();
            MarkAgain = .1f;
        }
    }
    else if (!Warm(Map)) Hide();
    bFed = false;
}

void UFrontRoomsWarnLookSubsystem::Deinitialize()
{
    Hide();
    View.Reset();
    Super::Deinitialize();
}

// ---------------------------------------------------------------- the stage of the console

#if !UE_BUILD_SHIPPING
void UFrontRoomsWarnLookSubsystem::ShowStage(const AFrontRoomsProceduralWorld* Map, float DeltaSeconds)
{
    FVector Eye = FVector::ZeroVector;
    FRotator Facing = FRotator::ZeroRotator;
    if (const auto* Player = GetWorld()->GetFirstPlayerController(); Player && Player->PlayerCameraManager)
        Player->PlayerCameraManager->GetCameraViewPoint(Eye, Facing);

    FRecord Record;
    if (Stage.Table) Record = Stage.Table->Look;
    else
    {
        Record.Clock = Clock;
        TurnBed(Record, Facing.Vector(), DeltaSeconds);
        Record.bReduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
        if (Stage.Feet && Map)
        {
            // At rest: every square within the reach has turned, its lamps within the last ring are out.
            const FFrontRoomsWarnMap Read(*Map);
            const float Reach = Record.Tuning.Reach;
            const FVector Way = FRotator(0., Stage.Yaw, 0.).Vector();
            const FIntPoint Own = Read.CellAt(*Stage.Feet);
            TArray<FFrontRoomsWarnNumber> Numbers;
            for (const auto& [Cell, Metres] : Read.Ways(*Stage.Feet, Way, Stage.bWalks, RealPlace))
            {
                FFrontRoomsWarnNumber Number;
                Number.Cell = Cell;
                Number.bGrey = Metres < Reach;
                Number.Number = FMath::Min(Number.bGrey ? FMath::Min(Metres, Reach - 7.f) : FMath::Max(Metres, Reach + 4.f), RealPlace);
                Number.Loss = WarnStep(0.f, 1.f, (LossFrom - FMath::Min(Metres, Number.Number)) / (LossFrom - CoreMetres));
                Number.Dark = Metres <= CoreMetres ? 1.f : 0.f;
                if (Cell == Own) Record.PursuerLoss = Number.Loss;
                Numbers.Add(Number);
            }
            Fill(Record, *Map, Numbers, Eye);
        }
    }
    if (Stage.Clock) Record.Clock = *Stage.Clock;
    if (Stage.Age)
    {
        const float Total = FWarnAge::Make(Record.Tuning, Record.bReduceFlashing).Total();
        const float Lift = Map && Map->GetPhone() ? Map->GetPhone()->GetLift() : 0.f;
        const float Flat = 1.f - WarnStep(0.f, 1.f, Lift);
        Record.Age = FMath::Clamp(*Stage.Age, 0.f, Total);
        Record.Tube = Stage.Tube * Flat;
        Record.Bend = Stage.Bend * Flat;
        if (Map && Record.Age > 0.f && Record.Age < Total) FillScreenLamps(Record, *Map, Eye);
    }
    Record.Debug = Stage.Debug;
    Record.Instead = Stage.Picture.Get();
    Show(MoveTemp(Record));
}

void UFrontRoomsWarnLookSubsystem::LayTable(TSharedPtr<FFrontRoomsWarnTable> Table)
{
    Stage.Table = Table;
    if (auto* Body = StageBody.Get()) Body->Destroy();
    StageBody = nullptr;
    auto* World = FindMap();
    StandWalls(World);
    if (auto* Phone = World ? World->GetPhone() : nullptr; Phone && bStagePhone != (Table && Table->bPhoneUp))
    {
        bStagePhone = !bStagePhone;
        if (Phone->IsRaised() != bStagePhone) Phone->HandlePhoneInput(true, true);
    }
    if (!Table || !World) return;

    // How far this map reads as the original's did.
    const FFrontRoomsWarnMap Map(*World);
    int32 Known = 0, Sides = 0, Openings = 0, Ceilings = 0, Papers = 0;
    FString Others;
    for (const FWarnSquare& Square : Table->Look.Squares)
    {
        if (!(Square.Sides >> 17 & 1u) || !Map.IsBuilt(Square.Cell)) continue;
        ++Known;
        const auto Here = Map.Read(Square.Cell);
        uint32 Edges = 0;
        bool bOpenings = true;
        for (int32 Side = 0; Side < 4; ++Side)
        {
            using ESide = FFrontRoomsWarnMap::ESide;
            Edges |= (Here.Kinds[Side] != ESide::Closed ? 1u << Side : 0u) | (Here.Kinds[Side] != ESide::Open ? 16u << Side : 0u);
            if (Here.Kinds[Side] < ESide::Arch) continue;
            const auto Byte = [Side](uint32 Four) { return static_cast<int32>(Four >> (8 * Side) & 255u); };
            bOpenings &= FMath::Abs(Byte(Here.Middle) - Byte(Square.Middle)) <= 1 && FMath::Abs(Byte(Here.HalfWidth) - Byte(Square.HalfWidth)) <= 1;
        }
        const uint32 There = Square.Sides >> 8 & 255u;
        Sides += Edges == There;
        if (Edges != There) Others += FString::Printf(TEXT(" %d,%d %02x/%02x"), Square.Cell.X, Square.Cell.Y, Edges, There);
        Openings += bOpenings;
        Ceilings += FMath::Abs(Here.Ceiling - (Square.LampCeiling >> 16) / 65535.f * 8.f) < .04f;
        Papers += Here.bPaper == ((Square.Sides >> 16 & 1u) != 0u);
    }
    const FVector3f Corner = MapMetres(World->GetActorLocation());
    UE_LOG(LogFrontRoomsWarnLook, Display, TEXT("Table %s: %d squares are built here; the map reads the same sides on %d, openings on %d, ceilings on %d, paper on %d. Corner %s here, %s there."),
        *Table->Picture, Known, Sides, Openings, Ceilings, Papers, *Corner.ToString(), *Table->Look.MapCorner.ToString());
    if (!Others.IsEmpty())
        UE_LOG(LogFrontRoomsWarnLook, Display, TEXT("Table %s: squares with other sides (bits 0-3 open, 4-7 a wall is drawn; here/there):%s"), *Table->Picture, *Others);

    if (!Table->bBody) return;
    auto* Body = GetWorld()->SpawnActor<AFrontRoomsRelayActor>();
    const float Ceiling = Map.CeilingOf(Map.CellAt(Table->BodyFeet)) * 100.f;
    if (!Body || !Body->PrepareBody(Ceiling)) return;
    Body->StageAt(Table->BodyFeet, FRotator(0., Table->BodyYaw, 0.).Vector(), Ceiling);
    Body->ShowStepIn(Ceiling, Table->Look.bReduceFlashing);
    Body->SetActorHiddenInGame(false);
    StageBody = Body;
}

void UFrontRoomsWarnLookSubsystem::StandWalls(AFrontRoomsProceduralWorld* World)
{
    if (auto* Walls = StageWalls.Get()) Walls->Destroy();
    StageWalls = nullptr;
    for (const auto& Thing : StageAway)
        if (Thing.IsValid()) Thing->SetVisibility(true);
    StageAway.Reset();
    if (!World || !Stage.Table) return;

    // Thickness and tops of doorways: FrontRoomsModuleUnits.cs, cm.
    constexpr double Thick = 16., DoorwayTop = 220., Header = 20., Half = Tile * .5;
    const FFrontRoomsWarnMap Map(*World);
    TArray<FTransform> Pieces;
    TSet<FIntVector> Edges;
    for (const FWarnSquare& Square : Stage.Table->Look.Squares)
    {
        if (!(Square.Sides >> 17 & 1u) || !Map.IsBuilt(Square.Cell)) continue;
        for (int32 Side = 0; Side < 4; ++Side)
        {
            const FIntPoint Next = FFrontRoomsWarnMap::Beside(Square.Cell, Side);
            const bool bWall = (Square.Sides >> (12 + Side) & 1u) != 0u, bOpen = (Square.Sides >> (8 + Side) & 1u) != 0u;
            if (!bWall || Map.KindOf(Square.Cell, Next) != FFrontRoomsWarnMap::ESide::Open) continue;
            const FIntPoint First = Side & 1 ? Next : Square.Cell;
            bool bThere = false;
            Edges.Add(FIntVector(First.X, First.Y, Side >> 1), &bThere);
            if (bThere) continue;

            const FVector Along = Side < 2 ? FVector::ForwardVector : FVector::RightVector, Across = Side < 2 ? FVector::RightVector : FVector::ForwardVector;
            const FVector Foot = (Map.CentreOf(Square.Cell) + Map.CentreOf(Next)) * .5;
            const double High = Map.CeilingOf(Square.Cell) * 100.;
            const auto Piece = [&](double From, double To, double Bottom, double Top)
            {
                if (To - From > .5 && Top - Bottom > .5)
                    Pieces.Emplace(FQuat::Identity, Foot + Along * ((From + To) * .5) + FVector::UpVector * ((Bottom + Top) * .5),
                        (Along * (To - From) + Across * Thick + FVector::UpVector * (Top - Bottom)) * .01);
            };
            if (!bOpen) Piece(-Half, Half, 0., High);
            else
            {
                const double Middle = (Square.Middle >> (8 * Side) & 255u) / 255. * Tile - Half, Wide = (Square.HalfWidth >> (8 * Side) & 255u) / 255. * Half;
                const double Top = FMath::Min(DoorwayTop, High - Header);
                Piece(-Half, Middle - Wide, 0., High);
                Piece(Middle + Wide, Half, 0., High);
                Piece(Middle - Wide, Middle + Wide, Top, High);
            }
        }
    }
    if (Pieces.IsEmpty()) return;

    AActor* Walls = GetWorld()->SpawnActor<AActor>();
    auto* Cubes = NewObject<UInstancedStaticMeshComponent>(Walls, NAME_None, RF_Transient);
    Walls->SetRootComponent(Cubes);
    Cubes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Cubes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Cubes->RegisterComponent();
    Cubes->AddInstances(Pieces, false, true);
    StageWalls = Walls;

    World->ForEachComponent<UStaticMeshComponent>(false, [&](UStaticMeshComponent* Thing)
    {
        const FBoxSphereBounds Place = Thing->Bounds;
        if (Thing->IsA<UInstancedStaticMeshComponent>() || !Thing->IsVisible() || Place.BoxExtent.GetMax() > 200. || Place.Origin.Z > 240.) return;
        if (!Pieces.ContainsByPredicate([&](const FTransform& Piece) { return FVector::Dist2D(Piece.GetLocation(), Place.Origin) < 450.; })) return;
        Thing->SetVisibility(false);
        StageAway.Add(Thing);
    });
    UE_LOG(LogFrontRoomsWarnLook, Display, TEXT("Table %s: %d walls of its floor stand in for this maze's open sides, %d pieces of furniture are away."),
        *Stage.Table->Picture, Edges.Num(), StageAway.Num());
}

bool FFrontRoomsWarnTable::Read(const FString& Text, FFrontRoomsWarnTable& Out, FString& Error)
{
#define WARN_TUNE(Name) {TEXT(#Name), &FWarnTuning::Name}
    static const TPair<const TCHAR*, float FWarnTuning::*> Tunings[] = {
        WARN_TUNE(Reach), WARN_TUNE(StripWidth), WARN_TUNE(Wander), WARN_TUNE(TurnWander), WARN_TUNE(CoastSize), WARN_TUNE(OwnShare),
        WARN_TUNE(ColourShare), WARN_TUNE(Redraw), WARN_TUNE(PixelSize), WARN_TUNE(PrintContrast), WARN_TUNE(BwContrast), WARN_TUNE(Grille),
        WARN_TUNE(Relief), WARN_TUNE(Shine), WARN_TUNE(Glow), WARN_TUNE(Breath), WARN_TUNE(BwBlack), WARN_TUNE(BwMid), WARN_TUNE(BwWhite),
        WARN_TUNE(ArrowWhite), WARN_TUNE(PrintWhite), WARN_TUNE(Snow), WARN_TUNE(SnowSize), WARN_TUNE(SnowRate), WARN_TUNE(Lines),
        WARN_TUNE(LinesGap), WARN_TUNE(AgeClimb), WARN_TUNE(AgeLife), WARN_TUNE(AgeWander), WARN_TUNE(AgePixel), WARN_TUNE(AgeStrength),
        WARN_TUNE(AgeColour), WARN_TUNE(AgeRelief), WARN_TUNE(AgeOne), WARN_TUNE(AgeBw), WARN_TUNE(AgeGrille), WARN_TUNE(AgeDead),
        WARN_TUNE(AgeKeep), WARN_TUNE(AgeRest), WARN_TUNE(AgeLine), WARN_TUNE(TubeNoise), WARN_TUNE(PaneVig), WARN_TUNE(PaneGlass),
        WARN_TUNE(PaneMirror), WARN_TUNE(PaneCorner), WARN_TUNE(PaneBow), WARN_TUNE(PaneMargin), WARN_TUNE(PaneRim), WARN_TUNE(PaneShadow)};
#undef WARN_TUNE

    TArray<FString> Rows;
    Text.ParseIntoArrayLines(Rows);
    if (Rows.IsEmpty() || Rows[0].TrimEnd() != TEXT("warn-look-table 1"))
    {
        Error = TEXT("the first line is not \"warn-look-table 1\"");
        return false;
    }
    Out = FFrontRoomsWarnTable();
    FWarnLook& Look = Out.Look;
    Look.Squares.Init(FWarnSquare(), Look.Side * Look.Side);
    float Loss = 0.f;
    int32 Squares = 0, Promised = INDEX_NONE;
    bool bScreen = false;
    for (int32 Row = 1; Row < Rows.Num(); ++Row)
    {
        TArray<FString> Words;
        Rows[Row].ParseIntoArrayWS(Words);
        if (Words.IsEmpty() || Words[0].StartsWith(TEXT("#"))) continue;
        const FString& Name = Words[0];
        TArray<double> Values;
        const auto Has = [&](int32 Count, int32 First = 1)
        {
            Values.Reset();
            for (int32 Index = First; Index < First + Count; ++Index)
            {
                double Value = 0.;
                if (!Words.IsValidIndex(Index) || !LexTryParseString(Value, *Words[Index]) || !FMath::IsFinite(Value)) break;
                Values.Add(Value);
            }
            if (Values.Num() == Count) return true;
            Error = FString::Printf(TEXT("line %d: \"%s\" needs %d numbers"), Row + 1, *Name, Count);
            return false;
        };
        const auto Metres = [&Values](int32 First) { return FVector3f(Values[First], Values[First + 1], Values[First + 2]); };
        if (Name == TEXT("Picture") && Words.Num() > 1) Out.Picture = Words[1];
        else if (Name == TEXT("Pose"))
        {
            if (!Has(5)) return false;
            Out.Eye = FVector(Values[0], Values[1], Values[2]);
            Out.Facing = FRotator(Values[4], Values[3], 0.);
        }
        else if (Name == TEXT("Root")) { if (!Has(3)) return false; Look.MapCorner = Metres(0); }
        else if (Name == TEXT("Clock")) { if (!Has(1)) return false; Look.Clock = Values[0]; }
        else if (Name == TEXT("Window")) { if (!Has(2)) return false; Look.MiddleSquare = FIntPoint(Values[0], Values[1]); }
        else if (Name == TEXT("BedAxis")) { if (!Has(1)) return false; Look.BedAxis = Values[0]; }
        else if (Name == TEXT("BedTurn")) { if (!Has(1)) return false; Look.BedTurn = Values[0]; }
        else if (Name == TEXT("RelayPose"))
        {
            if (!Has(4)) return false;
            Out.BodyFeet = FVector(Values[0], Values[1], Values[2]);
            Out.BodyYaw = Values[3];
        }
        else if (Name == TEXT("RelayBody")) { if (!Has(1)) return false; Out.bBody = Values[0] > 0.; }
        else if (Name == TEXT("RelayLoss")) { if (!Has(1)) return false; Loss = Values[0]; }
        else if (Name == TEXT("PhoneLift")) { if (!Has(1)) return false; Out.bPhoneUp = Values[0] > .5; }
        else if (Name == TEXT("RelayLight")) { if (!Has(4)) return false; Look.PursuerLight = FVector4f(Metres(0), Values[3]); }
        else if (Name.StartsWith(TEXT("Lamp")) && Name.Len() == 5 && Name[4] >= '0' && Name[4] <= '3')
        {
            if (!Has(4)) return false;
            Look.Lamps[Name[4] - '0'] = FVector4f(Metres(0), Values[3]);
        }
        else if (Name == TEXT("Age")) { if (!Has(1)) return false; Look.Age = Values[0]; }
        else if (Name == TEXT("Tube")) { if (!Has(1)) return false; Look.Tube = Values[0]; }
        else if (Name == TEXT("Bend")) { if (!Has(1)) return false; Look.Bend = Values[0]; }
        else if (Name == TEXT("ReduceFlashing")) { if (!Has(1)) return false; Look.bReduceFlashing = Values[0] > 0.; }
        else if (Name == TEXT("Screen")) { if (!Has(1)) return false; bScreen = Values[0] > 0.; }
        else if (Name == TEXT("PrintST")) { if (!Has(4)) return false; Look.PrintST = FVector4f(Metres(0), Values[3]); }
        else if (Name == TEXT("Tune"))
        {
            if (!Has(1, 2)) return false;
            for (const auto& Tuning : Tunings)
                if (Words[1].Equals(Tuning.Key, ESearchCase::IgnoreCase)) Look.Tuning.*Tuning.Value = Values[0];
        }
        else if (Name == TEXT("Square"))
        {
            if (!Has(28)) return false;
            ++Squares;
            const FIntPoint Cell(Values[0], Values[1]);
            FWarnSquare& Square = Look.Squares[Look.Index(Cell)];
            if (Square.Cell.X != MIN_int32)
            {
                Error = FString::Printf(TEXT("line %d: two squares share one place of the table"), Row + 1);
                return false;
            }
            Square.Cell = Cell;
            Square.Number = Values[3];
            Square.LossDark = WarnShort(Values[4]) | WarnShort(Values[5]) << 16;
            Square.LampCeiling = WarnShort(Values[6]) | WarnShort(Values[7] / 8.) << 16;
            Square.Sides = (Values[2] > 0. ? 1u << 17 : 0u) | (Values[8] > 0. ? 1u << 16 : 0u) | static_cast<uint32>(Values[9]) << 8 |
                static_cast<uint32>(Values[10]) << 12;
            Square.Middle = Square.HalfWidth = 0;
            for (int32 Side = 0; Side < 4; ++Side)
            {
                Square.Sides |= static_cast<uint32>(Values[11 + Side]) << (2 * Side);
                Square.Middle |= WarnByte(Values[15 + Side] / 3. + .5) << (8 * Side);
                Square.HalfWidth |= WarnByte(Values[19 + Side] / 1.5) << (8 * Side);
            }
            Square.Arrow = static_cast<uint32>(Values[23]) | static_cast<uint32>(Values[24]) << 8 | static_cast<uint32>(Values[25]) << 16 |
                static_cast<uint32>(Values[26]) << 24;
            Square.Turn = Values[27];
        }
        else if (Name == TEXT("End")) { if (!Has(1)) return false; Promised = static_cast<int32>(Values[0]); }
    }
    if (Promised != Squares)
    {
        Error = FString::Printf(TEXT("%d squares are there, the last line says %d"), Squares, Promised);
        return false;
    }
    Look.PursuerLoss = Out.bBody ? Loss : 0.f;
    if (!bScreen) Look.Age = Look.Tube = Look.Bend = 0.f;
    return true;
}

namespace
{
    using FWarnArgs = const TArray<FString>&;

    float NumberOf(FWarnArgs Args, int32 Index, float Otherwise = 0.f)
    {
        float Value = Otherwise;
        if (Args.IsValidIndex(Index)) LexTryParseString(Value, *Args[Index]);
        return FMath::IsFinite(Value) ? Value : Otherwise;
    }

    template <class Work>
    FConsoleCommandWithWorldAndArgsDelegate OnStage(Work&& Do)
    {
        return FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([Do](const TArray<FString>& Args, UWorld* World)
        {
            if (auto* Look = World ? World->GetSubsystem<UFrontRoomsWarnLookSubsystem>() : nullptr) Do(*Look, Args);
        });
    }

    FAutoConsoleCommandWithWorldAndArgs StageCommand(TEXT("FrontRooms.WarnLook.Stage"),
        TEXT("X Y Yaw [walk]: a pursuer without a body stands there (cm, degrees), its look at rest. Without arguments it is gone."),
        OnStage([](UFrontRoomsWarnLookSubsystem& Look, FWarnArgs Args)
        {
            Look.Stage.Feet.Reset();
            if (Args.Num() < 2) return;
            Look.Stage.Feet = FVector(NumberOf(Args, 0), NumberOf(Args, 1), 0.);
            Look.Stage.Yaw = NumberOf(Args, 2);
            Look.Stage.bWalks = Args.IsValidIndex(3) && Args[3] == TEXT("walk");
        }));

    FAutoConsoleCommandWithWorldAndArgs ClockCommand(TEXT("FrontRooms.WarnLook.Clock"),
        TEXT("t: the look's clock stands at so many seconds. Without an argument it runs."),
        OnStage([](UFrontRoomsWarnLookSubsystem& Look, FWarnArgs Args)
        {
            Look.Stage.Clock.Reset();
            if (!Args.IsEmpty()) Look.Stage.Clock = NumberOf(Args, 0);
        }));

    FAutoConsoleCommandWithWorldAndArgs AgeCommand(TEXT("FrontRooms.WarnLook.Age"),
        TEXT("a [tube] [bend]: the screen is so many seconds old (99: at rest), lies so far on its pane (0 .. 1) and bends its sides (picture widths). ")
        TEXT("Without an argument it is new."),
        OnStage([](UFrontRoomsWarnLookSubsystem& Look, FWarnArgs Args)
        {
            Look.Stage.Age.Reset();
            if (!Args.IsEmpty()) Look.Stage.Age = NumberOf(Args, 0);
            Look.Stage.Tube = NumberOf(Args, 1);
            Look.Stage.Bend = NumberOf(Args, 2);
        }));

    FAutoConsoleCommandWithWorldAndArgs DebugCommand(TEXT("FrontRooms.WarnLook.Debug"),
        TEXT("1: the states of the pixels in flat colours (real black, own colours yellow, red green blue magenta, black and white pixels cyan, ")
        TEXT("picture white); 2: the steps of the ageing screen; 0: the picture."),
        OnStage([](UFrontRoomsWarnLookSubsystem& Look, FWarnArgs Args) { Look.Stage.Debug = FMath::RoundToInt32(NumberOf(Args, 0)); }));

    FAutoConsoleCommandWithWorldAndArgs TableCommand(TEXT("FrontRooms.WarnLook.Table"),
        TEXT("file: lays the table of a picture of the original (warn-look-table 1) under the look. Without an argument it is taken away."),
        OnStage([](UFrontRoomsWarnLookSubsystem& Look, FWarnArgs Args)
        {
            TSharedPtr<FFrontRoomsWarnTable> Table;
            if (!Args.IsEmpty())
            {
                FString Text, Error = TEXT("it cannot be read");
                Table = MakeShared<FFrontRoomsWarnTable>();
                if (!FFileHelper::LoadFileToString(Text, *Args[0]) || !FFrontRoomsWarnTable::Read(Text, *Table, Error))
                {
                    UE_LOG(LogFrontRoomsWarnLook, Error, TEXT("Table %s: %s."), *FPaths::GetCleanFilename(Args[0]), *Error);
                    Table.Reset();
                }
            }
            Look.LayTable(Table);
        }));

    FAutoConsoleCommandWithWorldAndArgs PictureCommand(TEXT("FrontRooms.WarnLook.Picture"),
        TEXT("file: the stage draws on this picture of the view's size instead of the game's own, to compare the draws alone. Without an argument: the game's."),
        OnStage([](UFrontRoomsWarnLookSubsystem& Look, FWarnArgs Args)
        {
            Look.Stage.Picture.Reset(Args.IsEmpty() ? nullptr : FImageUtils::ImportFileAsTexture2D(Args[0]));
        }));
}
#endif
