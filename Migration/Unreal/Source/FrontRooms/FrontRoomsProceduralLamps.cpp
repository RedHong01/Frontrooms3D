#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayRuntime.h"

#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"
#include "../../../UnrealCore/FrontRoomsWarnLook.hpp"

namespace
{
    using namespace frontrooms::migration;

    /** A lamp the Relay shows in: its one lens, or the two of a square pair, each by its own way and with its own draws. */
    struct FNearLamp
    {
        lamps::WarnBulb South;
        TOptional<lamps::WarnBulb> North;

        // The one real light of a pair is at the mean of its lenses.
        float LightShare() const { return North ? .5f * (South.LightShare() + North->LightShare()) : South.LightShare(); }
        bool Felt() const { return South.Felt() || (North && North->Felt()); }
        const lamps::WarnBulb& Teller() const { return North && !South.Felt() ? *North : South; }
    };

    /** How far the lenses of a pair hang south and north of the middle of their square, in metres. */
    constexpr float PairOff = .6f;

    // Its draws come from its place in the world, so the map's corner counts.
    lamps::WarnBulb FreshBulb(FIntPoint Cell, FVector Corner, float North = 0.f)
    {
        const float East = (Cell.X + .5f) * MapConstants::CellSizeMeters + static_cast<float>(Corner.Y * .01);
        const float Middle = (Cell.Y + .5f) * MapConstants::CellSizeMeters + static_cast<float>(Corner.X * .01);
        return lamps::WarnBulb({Cell.X, Cell.Y}, East, Middle + North);
    }
}

/** A floor's lamps while only the Relay makes one flicker: what decided their kinds, and those its way is near. */
struct FFrontRoomsSteadyLamps
{
    lamps::SteadyDealer Dealer;
    TMap<FIntPoint, FNearLamp> Near;
    float Clock = 0.f;
};

lamps::SteadyDealer* AFrontRoomsProceduralWorld::LampDealer()
{
    if (!Rules.bSteadyLamps) return nullptr;
    if (!SteadyLamps) SteadyLamps = MakeShared<FFrontRoomsSteadyLamps>();
    return &SteadyLamps->Dealer;
}

void AFrontRoomsProceduralWorld::TickLampsNearRelay(float DeltaSeconds)
{
    if (!SteadyLamps || DeltaSeconds <= 0.f) return;
    auto& Near = SteadyLamps->Near;
    // It is away, and every lamp has come back. Floor 1's scene behind the glass counts as the Relay itself does.
    const bool bStaged = GetStagedRelay() != nullptr;
    if (Near.IsEmpty() && !bStaged && !(RelayLayer && RelayLayer->IsReleased())) return;
    const float Clock = SteadyLamps->Clock += DeltaSeconds;
    const bool bReduced = FrontRoomsProceduralLighting::GetReduceFlashing();

    const auto* Way = ReadRelayWay();
    // The squares round the staged one have measured its way already in this frame.
    if (const auto* Look = bStaged && !Way ? ReadWarnLook() : nullptr) Way = &Look->Way();
    const auto MetresTo = [Way](FIntPoint Cell) { return Way ? Way->Ahead({Cell.X, Cell.Y}) : relay::Unreachable; };
    const FFrontRoomsWarnMap Map(*this);
    const auto TickLamp = [&](FIntPoint Cell, FNearLamp& Lamp, float Metres)
    {
        if (!Lamp.North)
        {
            Lamp.South.Tick(Metres, Clock, DeltaSeconds, bReduced);
            return;
        }
        // The lenses of a pair hang off the middle of their square. Each measures through its own square and the open ones beside it,
        // so that a row of them fails one by one.
        float South = Metres + PairOff, North = South;
        for (int32 Side = 0; Way && Side < 4; ++Side)
        {
            const FIntPoint Next = FFrontRoomsWarnMap::Beside(Cell, Side), Step = Next - Cell;
            const float There = MetresTo(Next);
            const FVector2f Middle(Step.X * MapConstants::CellSizeMeters, Step.Y * MapConstants::CellSizeMeters);
            const float BySouth = There + (Middle + FVector2f(0.f, PairOff)).Size(), ByNorth = There + (Middle - FVector2f(0.f, PairOff)).Size();
            if ((BySouth >= South && ByNorth >= North) || Map.KindOf(Cell, Next) == FFrontRoomsWarnMap::ESide::Closed) continue;
            South = FMath::Min(South, BySouth);
            North = FMath::Min(North, ByNorth);
        }
        Lamp.South.Tick(South, Clock, DeltaSeconds, bReduced);
        Lamp.North->Tick(North, Clock, DeltaSeconds, bReduced);
    };

    for (auto It = Near.CreateIterator(); It; ++It)
    {
        TickLamp(It.Key(), It.Value(), MetresTo(It.Key()));
        if (!It.Value().Felt()) It.RemoveCurrent();
    }
    for (auto& Pair : Chunks)
        for (auto& Lamp : Pair.Value.Lighting.Fixtures)
        {
            const auto* Bulbs = Near.Find(Lamp.Cell);
            if (!Bulbs)
            {
                const float Metres = MetresTo(Lamp.Cell);
                if (Metres <= lamps::WarnBulb::Way::Alert + lamps::WarnBulb::Way::Hysteresis)
                {
                    FNearLamp Fresh{FreshBulb(Lamp.Cell, GetActorLocation(), Lamp.IsPair() ? -PairOff : 0.f)};
                    if (Lamp.IsPair()) Fresh.North = FreshBulb(Lamp.Cell, GetActorLocation(), PairOff);
                    TickLamp(Lamp.Cell, Fresh, Metres);
                    Bulbs = &Near.Add(Lamp.Cell, Fresh);
                }
            }
            Lamp.bLook = Bulbs != nullptr;
            Lamp.LookLight = Bulbs ? Bulbs->LightShare() : 1.f;
            Lamp.LookLens = Bulbs ? Bulbs->South.LensShare() : 1.f;
            Lamp.LookNorthLens = Bulbs && Bulbs->North ? Bulbs->North->LensShare() : Lamp.LookLens;
        }
}

float AFrontRoomsProceduralWorld::LampShareNearRelay(FIntPoint Cell) const
{
    const auto* Bulbs = SteadyLamps ? SteadyLamps->Near.Find(Cell) : nullptr;
    return Bulbs ? Bulbs->LightShare() : 1.f;
}

bool AFrontRoomsProceduralWorld::IsDarkFromRelay(FIntPoint Cell) const
{
    // The level from which a lamp shows the Relay.
    constexpr float Lit = .15f;
    return LampShareNearRelay(Cell) < Lit;
}

bool AFrontRoomsProceduralWorld::IsRelayInLamps() const
{
    return SteadyLamps && !SteadyLamps->Near.IsEmpty();
}

lamps::LampNow AFrontRoomsProceduralWorld::GetLampNow(FIntPoint Cell) const
{
    const GridCoord Coord = MapGenerator::ChunkOf({Cell.X, Cell.Y});
    const auto* Chunk = Chunks.Find({Coord.x, Coord.y});
    const auto* Lamp = Chunk ? Chunk->Lighting.Fixtures.FindByPredicate([Cell](const auto& Fixture) { return Fixture.Cell == Cell; }) : nullptr;
    if (!Lamp) return {};
    const auto* Bulbs = SteadyLamps ? SteadyLamps->Near.Find(Cell) : nullptr;
    return lamps::ReadLamp(Lamp->State, Lamp->Level(), Bulbs ? &Bulbs->Teller() : nullptr, Lamp->WarningGain < 1.f);
}
