#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayRuntime.h"

#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"

namespace
{
    using namespace frontrooms::migration;
}

/** A floor's lamps while only the Relay makes one flicker: what decided their kinds, and those its way is near. */
struct FFrontRoomsSteadyLamps
{
    lamps::SteadyDealer Dealer;
    TMap<FIntPoint, lamps::WarnBulb> Near;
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
    // It is away, and every lamp has come back.
    if (Near.IsEmpty() && !(RelayLayer && RelayLayer->IsReleased())) return;
    const float Clock = SteadyLamps->Clock += DeltaSeconds;
    const bool bReduced = FrontRoomsProceduralLighting::GetReduceFlashing();
    for (auto It = Near.CreateIterator(); It; ++It)
    {
        It.Value().Tick(RelayWayMetres(It.Key()), Clock, DeltaSeconds, bReduced);
        if (!It.Value().Felt()) It.RemoveCurrent();
    }
    for (auto& Pair : Chunks)
        for (auto& Lamp : Pair.Value.Lighting.Fixtures)
        {
            const auto* Bulb = Near.Find(Lamp.Cell);
            if (!Bulb)
            {
                const float Metres = RelayWayMetres(Lamp.Cell);
                if (Metres <= lamps::WarnBulb::Way::Alert + lamps::WarnBulb::Way::Hysteresis)
                {
                    lamps::WarnBulb Fresh({Lamp.Cell.X, Lamp.Cell.Y}, (Lamp.Cell.X + .5f) * MapConstants::CellSizeMeters,
                        (Lamp.Cell.Y + .5f) * MapConstants::CellSizeMeters);
                    Fresh.Tick(Metres, Clock, DeltaSeconds, bReduced);
                    Bulb = &Near.Add(Lamp.Cell, Fresh);
                }
            }
            Lamp.bLook = Bulb != nullptr;
            Lamp.LookLight = Bulb ? Bulb->LightShare() : 1.f;
            Lamp.LookLens = Bulb ? Bulb->LensShare() : 1.f;
        }
}

bool AFrontRoomsProceduralWorld::IsDarkFromRelay(FIntPoint Cell) const
{
    // The level from which a lamp shows the Relay.
    constexpr float Lit = .15f;
    const auto* Bulb = SteadyLamps ? SteadyLamps->Near.Find(Cell) : nullptr;
    return Bulb && Bulb->LightShare() < Lit;
}

lamps::LampNow AFrontRoomsProceduralWorld::GetLampNow(FIntPoint Cell) const
{
    const GridCoord Coord = MapGenerator::ChunkOf({Cell.X, Cell.Y});
    const auto* Chunk = Chunks.Find({Coord.x, Coord.y});
    const auto* Lamp = Chunk ? Chunk->Lighting.Fixtures.FindByPredicate([Cell](const auto& Fixture) { return Fixture.Cell == Cell; }) : nullptr;
    if (!Lamp) return {};
    return lamps::ReadLamp(Lamp->State, Lamp->Level(), SteadyLamps ? SteadyLamps->Near.Find(Cell) : nullptr, Lamp->WarningGain < 1.f);
}
