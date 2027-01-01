#include "FrontRoomsModuleDressing.h"
#include "FrontRoomsPropForms.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsPhoneOutletBinding.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsModuleCatalog.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
    using namespace frontrooms::migration;
    constexpr float Cell = MapConstants::CellSizeMeters;
    constexpr int32 Cells = MapConstants::ChunkCells;
    constexpr float RelayHeight = 2.05f;
    constexpr float GroundHeight = 0.01f;

    bool Overlaps(const FBox2D& A, const FBox2D& B)
    {
        return A.bIsValid && B.bIsValid && A.Max.X > B.Min.X && B.Max.X > A.Min.X &&
            A.Max.Y > B.Min.Y && B.Max.Y > A.Min.Y;
    }

    FBox2D Bounds(const ModuleProp& Prop, const FVector2D& RoomOrigin, const FBox2D& Footprint)
    {
        FBox2D Result(ForceInit);
        if (!Footprint.bIsValid) return Result;
        const double Angle = FMath::DegreesToRadians(static_cast<double>(Prop.yaw));
        const float C = FMath::Cos(Angle);
        const float S = FMath::Sin(Angle);
        for (const float X : {static_cast<float>(Footprint.Min.X), static_cast<float>(Footprint.Max.X)})
        for (const float Z : {static_cast<float>(Footprint.Min.Y), static_cast<float>(Footprint.Max.Y)})
        {
            const float PlacedX = Prop.x + X * C + Z * S;
            const float PlacedZ = Prop.z - X * S + Z * C;
            Result += RoomOrigin + FVector2D(PlacedX, PlacedZ);
        }
        return Result;
    }

    void AddClearStrip(TArray<FBox2D>& Strips, EdgeKind Edge, int32 X, int32 Y, bool bNorth, bool bFar)
    {
        // Unity MapGrid.Passable also includes the window edge.
        if (Edge == EdgeKind::Wall) return;
        const float Depth = (Edge == EdgeKind::Door ? 1.2f : 1.0f) + 0.08f;
        const FVector2D Size = bNorth ? FVector2D(Cell, Depth) : FVector2D(Depth, Cell);
        FVector2D Start(X * Cell, Y * Cell);
        if (bFar) Start += bNorth ? FVector2D(0, Cell - Depth) : FVector2D(Cell - Depth, 0);
        Strips.Emplace(Start, Start + Size);
    }

    void RoomObstacles(const ChunkSnapshot& Chunk, const CellRect& Room, TArray<FBox2D>& Clear, TArray<FBox2D>& Columns)
    {
        const int32 East = Room.x + Room.w - 1;
        const int32 North = Room.y + Room.h - 1;
        for (int32 X = Room.x; X <= East; ++X)
        {
            AddClearStrip(Clear, Room.y > 0 ? Chunk.north[LocalIndex(X, Room.y - 1)] : Chunk.south[X], X, Room.y, true, false);
            AddClearStrip(Clear, Chunk.north[LocalIndex(X, North)], X, North, true, true);
        }
        for (int32 Y = Room.y; Y <= North; ++Y)
        {
            AddClearStrip(Clear, Room.x > 0 ? Chunk.east[LocalIndex(Room.x - 1, Y)] : Chunk.west[Y], Room.x, Y, false, false);
            AddClearStrip(Clear, Chunk.east[LocalIndex(East, Y)], East, Y, false, true);
        }
        for (int32 Y = Room.y + 1; Y <= North; ++Y)
        for (int32 X = Room.x + 1; X <= East; ++X)
        {
            const int32 Vertex = X + Y * (Cells + 1);
            if (!Chunk.pillar[Vertex]) continue;
            const float Half = Chunk.pillarStyle[Vertex] & ChunkSnapshot::ColumnLarge ? 0.45f : 0.30f;
            const FVector2D Centre(X * Cell, Y * Cell);
            Columns.Emplace(Centre - FVector2D(Half), Centre + FVector2D(Half));
        }
        constexpr int32 Mid = Cells / 2;
        if (Chunk.coord == GridCoord{} && Room.x <= Mid && East >= Mid && Room.y <= Mid && North >= Mid)
        {
            const FVector2D Spawn((Mid + 0.5) * Cell);
            Clear.Emplace(Spawn - FVector2D(1), Spawn + FVector2D(1));
        }
    }

    struct FProp
    {
        FBox2D Footprint = FBox2D(ForceInit);
        const FFrontRoomsModulePropKit* Kit = nullptr;
        bool bOmitted = false;
    };

    FFrontRoomsStreamWork AddRoomProps(AActor& Owner, USceneComponent& Root, const FFrontRoomsModuleCatalog& Catalog,
        const ChunkSnapshot& Chunk, const CellRect& Room, const RoomModuleData& Data, FVector Offset,
        TArray<TObjectPtr<UStaticMeshComponent>>& Components, TArray<RoomFurnishingRect>& PlacedFootprints,
        const FFrontRoomsStreamClock& Clock)
    {
        FFrontRoomsStreamSteps Steps("ModuleProps");
        auto* Phone = Owner.FindComponentByClass<UFrontRoomsPlayerPhoneComponent>();
        TArray<FBox2D> Clear, Columns;
        RoomObstacles(Chunk, Room, Clear, Columns);
        const FVector2D RoomOrigin(Room.x * Cell, Room.y * Cell);
        const int32 Count = static_cast<int32>(Data.props.size());
        TArray<FProp> Props;
        Props.SetNum(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const ModuleProp& Authored = Data.props[Index];
            FProp& Prop = Props[Index];
            Prop.Kit = Catalog.PropKits.Find(UTF8_TO_TCHAR(Authored.kit.c_str()));
            if (!Prop.Kit) continue;
            Prop.Footprint = Bounds(Authored, RoomOrigin, Prop.Kit->Footprint);
            const auto Blocks = [&](const FBox2D& Rect) { return Overlaps(Prop.Footprint, Rect); };
            Prop.bOmitted = (Authored.y <= RelayHeight && !Authored.noCollider && Clear.ContainsByPredicate(Blocks)) ||
                Columns.ContainsByPredicate(Blocks);
        }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const ModuleProp& Authored = Data.props[Index];
            const FProp& Prop = Props[Index];
            if (Prop.bOmitted || !Prop.Kit || Prop.Kit->Mesh.IsNull()) continue;
            bool bUnsupported = false;
            if (Authored.y > GroundHeight && Authored.y <= RelayHeight)
            {
                for (int32 Other = 0; Other < Count; ++Other)
                {
                    if (Other == Index || !Props[Other].bOmitted || Data.props[Other].y > GroundHeight) continue;
                    if (Overlaps(Prop.Footprint, Props[Other].Footprint))
                    {
                        bUnsupported = true;
                        break;
                    }
                }
            }
            if (bUnsupported) continue;
            UStaticMesh* Mesh = Cast<UStaticMesh>(Prop.Kit->Mesh.TryLoad());
            if (!Mesh) continue;
            const FVector Location = Offset + FVector(RoomOrigin.Y + Authored.z, RoomOrigin.X + Authored.x, Authored.y) * 100.0;
            Mesh = FrontRoomsPropForms::At(Mesh, FrontRoomsPropForms::InMap(Root, Location));
            UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Component->SetupAttachment(&Root);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeLocation(Location);
            Component->SetRelativeRotation(FRotator(0, Authored.yaw, 0));
            Component->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
            const UBodySetup* Body = Mesh->GetBodySetup();
            const bool bCollision = !Authored.noCollider && Body && Body->AggGeom.BoxElems.Num() > 0;
            Component->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->RegisterComponent();
            Components.Add(Component);
            if (Authored.y <= RelayHeight && Prop.Footprint.bIsValid)
                PlacedFootprints.Add({static_cast<float>(Prop.Footprint.Min.X), static_cast<float>(Prop.Footprint.Min.Y),
                    static_cast<float>(Prop.Footprint.Max.X), static_cast<float>(Prop.Footprint.Max.Y)});
            RegisterFrontRoomsPhoneOutlet(Phone, FName(UTF8_TO_TCHAR(Authored.kit.c_str())), *Component);
            co_await Clock.Pause(Steps);
        }
    }
}

FFrontRoomsStreamWork AddFrontRoomsModuleProps(AActor& Owner, USceneComponent& Root, const FFrontRoomsModuleCatalog& Catalog,
    const frontrooms::migration::ChunkSnapshot& Chunk, const frontrooms::migration::MapGenerator& Generator,
    FVector ChunkOffset, TArray<TObjectPtr<UStaticMeshComponent>>& Components,
    TConstArrayView<frontrooms::migration::CellRect> ExcludedAreas,
    TArray<TArray<frontrooms::migration::RoomFurnishingRect>>& PlacedFootprints, const FFrontRoomsStreamClock& Clock)
{
    FFrontRoomsStreamSteps Steps("ModuleRooms");
    PlacedFootprints.SetNum(static_cast<int32>(Chunk.rooms.size()));
    for (size_t RoomIndex = 0; RoomIndex < Chunk.rooms.size(); ++RoomIndex)
    {
        const RoomModuleData* Module = Generator.ModuleOf(Chunk, RoomIndex);
        if (!Module || Module->props.empty()) continue;
        if (!ExcludedAreas.IsEmpty())
        {
            auto Room = Chunk.rooms[RoomIndex];
            const auto Origin = frontrooms::migration::MapGenerator::Cell(Chunk.coord, 0, 0);
            Room.x += Origin.x;
            Room.y += Origin.y;
            if (ExcludedAreas.ContainsByPredicate([&](const auto& Area) { return Room.Overlaps(Area); })) continue;
        }
        auto Work = AddRoomProps(Owner, Root, Catalog, Chunk, Chunk.rooms[RoomIndex], *Module, ChunkOffset, Components,
            PlacedFootprints[static_cast<int32>(RoomIndex)], Clock);
        while (!Work.Advance()) co_await Clock.Stop(Steps);
    }
}
