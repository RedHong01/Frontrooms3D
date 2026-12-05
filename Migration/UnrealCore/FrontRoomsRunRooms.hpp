#pragma once

#include "FrontRoomsFoil.hpp"
#include "FrontRoomsMapGenerator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace frontrooms::migration::run_rooms
{
    constexpr int FirstCells = 7, StandardCells = 9, LateCells = 12, MaximumCells = 14;
    constexpr float EntranceArchWidthMetres = 1.4f;
    constexpr int MinimumEntryCells = 9;

    enum class CardKind : std::uint8_t { Plain, Ramp, Door, Recede };

    struct Card
    {
        CardKind kind = CardKind::Plain;
        int cells = 0;
        int from = 0;

        constexpr bool operator==(const Card&) const = default;
    };

    constexpr int PlainCells(int tier)
    {
        return tier >= 5 ? MaximumCells : tier >= 4 ? LateCells : StandardCells;
    }

    // Zero denotes an absent entry. Only plain 14 may fit as a shorter card.
    constexpr std::array<int, 2> PlainFitOrder(int cells)
    {
        return {cells, cells == MaximumCells ? LateCells : 0};
    }

    struct PlainDeal
    {
        int floor;
        int tier;
        Card raw;
        int playedCells;
        int builtCells;
    };

    // FrontRoomsRunDeck with the source profile's Door, Ramp and Recede switches off.
    // Preserve their raw cards in the shuffle: removing those cards would change the odds of Nothing.
    class PlainDeck
    {
    public:
        explicit PlainDeck(int seed) : seed_(seed)
        {
            for (int t = 0; t < static_cast<int>(decks_.size()); ++t) Shuffle(t, {});
        }

        void MarkMet() { met_ = true; }
        bool HasMet() const { return met_; }
        int Rooms() const { return rooms_; }

        bool Dealt(int floor) const
        {
            return std::any_of(history_.begin(), history_.end(), [floor](const PlainDeal& d) { return d.floor == floor; });
        }

        const std::vector<PlainDeal>& History() const { return history_; }

        Card Top(int tier) const
        {
            const auto t = TierIndex(tier);
            return decks_[t][order_[t][next_[t]]];
        }

        int Peek(int tier) const
        {
            const Card raw = Top(tier);
            if (raw.cells == 0) return 0;
            if (!met_) return FirstCells;
            return raw.kind == CardKind::Plain ? raw.cells : PlainCells(tier);
        }

        // A zone that cannot fit the played card leaves the deck alone for the next eligible zone.
        std::optional<PlainDeal> Commit(int floor, int tier, int builtCells)
        {
            const int played = Peek(tier);
            const auto fit = PlainFitOrder(played);
            if (Dealt(floor) || (played != 0 && builtCells == 0) ||
                (builtCells != fit[0] && builtCells != fit[1])) return {};

            const PlainDeal deal{floor, tier, Top(tier), played, builtCells};
            history_.push_back(deal);
            if (builtCells != 0) ++rooms_;
            const auto t = TierIndex(tier);
            const int last = order_[t][next_[t]];
            if (++next_[t] == counts_[t])
            {
                ++round_[t];
                Shuffle(t, last);
                next_[t] = 0;
            }
            return deal;
        }

    private:
        static constexpr int Salt = 0x52554e34;
        static constexpr std::array<int, 4> counts_{2, 4, 5, 5};
        static constexpr std::array<std::array<Card, 5>, 4> decks_{{
            {{{CardKind::Plain, 9}, {}, {}, {}, {}}},
            {{{CardKind::Plain, 9}, {CardKind::Ramp, 9}, {CardKind::Door, 9}, {}, {}}},
            {{{CardKind::Plain, 12}, {CardKind::Ramp, 9}, {CardKind::Door, 9}, {CardKind::Recede, 12, 9}, {}}},
            {{{CardKind::Plain, 14}, {CardKind::Ramp, 9}, {CardKind::Door, 9}, {CardKind::Recede, 14, 9}, {}}},
        }};

        int seed_;
        int rooms_ = 0;
        bool met_ = false;
        std::array<std::array<int, 5>, 4> order_{};
        std::array<int, 4> next_{}, round_{};
        std::vector<PlainDeal> history_;

        static int TierIndex(int tier) { return std::clamp(tier, 2, 5) - 2; }

        void Shuffle(int tierIndex, std::optional<int> last)
        {
            auto& order = order_[tierIndex];
            const int n = counts_[tierIndex];
            const int round = round_[tierIndex];
            const int tier = tierIndex + 2;
            for (int i = 0; i < n; ++i) order[i] = i;
            for (int i = n - 1; i > 0; --i)
                std::swap(order[i], order[MapHash::Hash(seed_, tier, round, Salt, i) % (i + 1)]);
            if (last && order[0] == *last)
                std::swap(order[0], order[1 + MapHash::Hash(seed_, tier, round, Salt, 97) % (n - 1)]);
        }
    };

    struct PlainSiteRules
    {
        bool optIn = false;
        bool inOffice = true;
        bool forceGoalDoor = true;
        bool calm = true;
        int minTier = 2;
        int minStartCells = 15;
        float maximumBudgetChance = 1.f / 1.5f;
        std::optional<GridCoord> startDoor;
        std::function<bool(GridCoord)> blocked;
        std::function<std::optional<GridCoord>(GridCoord)> movedKey;
    };

    struct PlainCorridor
    {
        GridCoord zone, axis, outside, beyond, chunkA, chunkB;
        ZoneHeight beyondHeight = ZoneHeight::Standard;
        ZoneTheme theme = ZoneTheme::Level0;
        std::vector<GridCoord> zones, cells;

        GridCoord Goal() const { return cells.back(); }

        bool Contains(GridCoord cell) const
        {
            return std::find(cells.begin(), cells.end(), cell) != cells.end();
        }

        bool ExcludesRelayEntry(GridCoord cell, int minCells = MinimumEntryCells) const
        {
            const auto near = [&](GridCoord c) { return std::abs(cell.x - c.x) + std::abs(cell.y - c.y) < minCells; };
            return near(beyond) || std::any_of(cells.begin(), cells.end(), near);
        }
    };

    constexpr float BudgetRoll(int seed, GridCoord zone)
    {
        return MapHash::Unit(MapHash::Hash(seed, zone.x, zone.y, TriggerDeviceBudget::RollSalt));
    }

    inline bool CompetesForPlain(MapGenerator& generator, GridCoord zoneId, const PlainSiteRules& rules)
    {
        if (!rules.optIn) return false;
        const auto zone = generator.Zone(zoneId);
        return zone.height == ZoneHeight::Standard &&
            (zone.theme == ZoneTheme::Level0 || (zone.theme == ZoneTheme::Office && rules.inOffice)) &&
            BudgetRoll(generator.Seed(), zoneId) < rules.maximumBudgetChance;
    }

    // This is the live host-zone admission gate. The caller retains first-visit and shared-budget ownership.
    inline bool CanOfferPlainCorridor(MapGenerator& generator, GridCoord zone, const PlainSiteRules& rules,
        int tier, bool ready, bool firstSend, bool slotFree, float tierBudgetChance)
    {
        return ready && firstSend && slotFree && tier >= rules.minTier &&
            CompetesForPlain(generator, zone, rules) && BudgetRoll(generator.Seed(), zone) < tierBudgetChance &&
            (!rules.startDoor || generator.ZoneOf(*rules.startDoor).id != zone);
    }

    // FrontRoomsRunRooms.Candidate considers a straight in this exact E/N/W/S order from each host cell.
    inline std::optional<PlainCorridor> FindPlainCorridor(MapGenerator& generator, GridCoord zoneId,
        int length, const PlainSiteRules& rules)
    {
        if (length < FirstCells || length > MaximumCells || !CompetesForPlain(generator, zoneId, rules)) return {};
        constexpr int n = MapConstants::ChunkCells;
        constexpr float cellSize = MapConstants::CellSizeMeters;
        constexpr int PickSalt = 0x52554e32;
        const auto host = generator.Zone(zoneId);
        std::unordered_map<GridCoord, std::optional<GridCoord>, MapGenerator::CoordHash> keys;

        const auto scanZone = [&](GridCoord id, std::vector<GridCoord>* hostCells)
        {
            const auto info = generator.Zone(id);
            std::optional<GridCoord> key;
            float best = std::numeric_limits<float>::max();
            for (int y = (id.y - 2) * n; y < (id.y + 3) * n; ++y)
            {
                for (int x = (id.x - 2) * n; x < (id.x + 3) * n; ++x)
                {
                    const GridCoord cell{x, y};
                    if (generator.ZoneOf(cell).id != id) continue;
                    if (hostCells) hostCells->push_back(cell);

                    const float dx = (x + .5f) * cellSize - info.siteX;
                    const float dz = (y + .5f) * cellSize - info.siteZ;
                    const float distance = dx * dx + dz * dz;
                    if (distance >= best) continue;
                    best = distance;
                    key = cell;
                }
            }
            if (info.height == ZoneHeight::Tall) return std::optional<GridCoord>{};
            if (rules.movedKey)
                if (const auto moved = rules.movedKey(id)) return moved;
            return key;
        };
        std::vector<GridCoord> hostCells;
        keys.emplace(zoneId, scanZone(zoneId, &hostCells));
        const auto keyAt = [&](GridCoord id)
        {
            const auto existing = keys.find(id);
            if (existing != keys.end()) return existing->second;
            return keys.emplace(id, scanZone(id, nullptr)).first->second;
        };
        const auto blocked = [&](GridCoord c) { return rules.blocked && rules.blocked(c); };
        const auto nearStart = [&](GridCoord c)
        {
            return rules.startDoor &&
                std::abs(c.x - rules.startDoor->x) + std::abs(c.y - rules.startDoor->y) < rules.minStartCells;
        };
        const auto local = [](int v) { return (v % n + n) % n; };
        std::vector<PlainCorridor> candidates;
        const auto consider = [&](GridCoord low, GridCoord axis, bool reverse)
        {
            const int perp = axis.x ? local(low.y) : local(low.x);
            const int along = axis.x ? local(low.x) : local(low.y);
            if (perp < 1 || perp > n - 2 || along < 1 || along > n - 2) return;
            const int reach = along + length - 1;
            if (reach < n || reach >= 2 * n || local(reach) < 1 || local(reach) > n - 2) return;

            PlainCorridor plan;
            plan.zone = zoneId;
            plan.zones.push_back(zoneId);
            plan.theme = host.theme;
            for (int k = 0; k < length; ++k)
            {
                const GridCoord c{low.x + axis.x * k, low.y + axis.y * k};
                const auto zone = generator.ZoneOf(c);
                if (zone.height != ZoneHeight::Standard || zone.theme != host.theme || blocked(c) ||
                    keyAt(zone.id) == c || nearStart(c)) return;
                if (generator.HeightOf({c.x + axis.y, c.y + axis.x}) == ZoneHeight::Tall ||
                    generator.HeightOf({c.x - axis.y, c.y - axis.x}) == ZoneHeight::Tall) return;
                if (std::find(plan.zones.begin(), plan.zones.end(), zone.id) == plan.zones.end())
                    plan.zones.push_back(zone.id);
                plan.cells.push_back(c);
            }

            const GridCoord lowEnd{low.x - axis.x, low.y - axis.y};
            const GridCoord highEnd{low.x + axis.x * length, low.y + axis.y * length};
            plan.outside = reverse ? highEnd : lowEnd;
            plan.beyond = reverse ? lowEnd : highEnd;
            if (generator.ZoneOf(plan.outside).id != zoneId || blocked(plan.outside) ||
                nearStart(plan.outside) || blocked(plan.beyond)) return;
            plan.beyondHeight = generator.HeightOf(plan.beyond);
            if (plan.beyondHeight == ZoneHeight::Tall ||
                (!rules.forceGoalDoor && plan.beyondHeight != ZoneHeight::Low)) return;
            if (reverse) std::reverse(plan.cells.begin(), plan.cells.end());
            plan.axis = reverse ? GridCoord{-axis.x, -axis.y} : axis;
            plan.chunkA = MapGenerator::ChunkOf(plan.cells.front());
            plan.chunkB = MapGenerator::ChunkOf(plan.Goal());
            for (int y = 0; y < n; ++y)
            {
                for (int x = 0; x < n; ++x)
                {
                    if (generator.ZoneOf(MapGenerator::Cell(plan.chunkB, x, y)).id != zoneId) continue;
                    candidates.push_back(std::move(plan));
                    return;
                }
            }
        };
        for (const GridCoord c : hostCells)
        {
            consider({c.x + 1, c.y}, {1, 0}, false);
            consider({c.x, c.y + 1}, {0, 1}, false);
            consider({c.x - length, c.y}, {1, 0}, true);
            consider({c.x, c.y - length}, {0, 1}, true);
        }
        if (candidates.empty()) return {};
        const auto pick = MapHash::Hash(generator.Seed(), zoneId.x, zoneId.y, PickSalt,
            length == StandardCells ? 0 : length);
        return std::move(candidates[pick % candidates.size()]);
    }

    enum class VisitResult : std::uint8_t { NotReady, Ineligible, Spent, NoFit, CalmRefused, Nothing, Placed };

    struct PlainZoneVisit
    {
        int tier;
        bool afterFirstSend;
        VisitResult result = VisitResult::NotReady;
    };

    // Own one floor of zone history, and share the deck across floors and the budget with every device on this floor.
    class PlainFloor
    {
    public:
        using DeviceTouches = std::function<bool(GridCoord)>;

        PlainFloor(MapGenerator& generator, TriggerDeviceBudget& budget, PlainDeck& deck, int floor,
            PlainSiteRules rules = {}, DeviceTouches deviceTouches = {})
            : generator_(generator), budget_(budget), deck_(deck), floor_(floor), rules_(std::move(rules)),
              deviceTouches_(std::move(deviceTouches))
        {
            rules_.maximumBudgetChance = budget_.MaxChance();
            if (rules_.startDoor) SetStart(*rules_.startDoor);
        }

        void SetReady(bool ready) { ready_ = ready; }
        void SetFirstSend(bool sent) { firstSend_ = sent; }

        void SetStart(GridCoord door)
        {
            rules_.startDoor = door;
            arrival_ = generator_.ZoneOf(door).id;
        }

        const PlainZoneVisit* Visit(GridCoord zone) const
        {
            const auto it = visits_.find(zone);
            return it == visits_.end() ? nullptr : &it->second;
        }

        const PlainCorridor* Room() const { return room_ ? &*room_ : nullptr; }

        const PlainZoneVisit* MeetZone(GridCoord zone, int tier)
        {
            if (!rules_.optIn) return nullptr;
            auto [it, first] = visits_.try_emplace(zone, PlainZoneVisit{tier, ready_ && firstSend_});
            auto& visit = it->second;
            if (first) visit.result = Decide(zone, tier);
            return &visit;
        }

        // Source MapCache.Get records its own zone first, then the cells' zones in row-major order.
        void MeetChunk(GridCoord chunk, int tier)
        {
            if (!rules_.optIn) return;
            tier = std::max(1, tier);
            MeetZone(chunk, tier);
            constexpr int n = MapConstants::ChunkCells;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    MeetZone(generator_.ZoneOf(MapGenerator::Cell(chunk, x, y)).id, tier);
        }

        bool MarkPlayerMet(GridCoord cell, bool bothChunksBuilt)
        {
            if (!room_ || roomMet_ || !bothChunksBuilt ||
                (cell != room_->outside && cell != room_->beyond && !room_->Contains(cell))) return false;
            roomMet_ = true;
            deck_.MarkMet();
            return true;
        }

        bool IsCalmZone(GridCoord zone) const
        {
            return rules_.calm && room_ && (room_->zone == zone || goalZone_ == zone);
        }

        bool CalmTouches(GridCoord a, GridCoord b)
        {
            return room_ && (IsCalmZone(generator_.ZoneOf(a).id) || IsCalmZone(generator_.ZoneOf(b).id));
        }

    private:
        VisitResult Decide(GridCoord zone, int tier)
        {
            if (!ready_) return VisitResult::NotReady;
            if (!CanOfferPlainCorridor(generator_, zone, rules_, tier, ready_, firstSend_,
                budget_.HolderOf(zone) == TriggerDeviceKind::None, budget_.ChanceAt(tier))) return VisitResult::Ineligible;
            if (deck_.Dealt(floor_)) return VisitResult::Spent;

            const int played = deck_.Peek(tier);
            if (played == 0)
            {
                deck_.Commit(floor_, tier, 0);
                return VisitResult::Nothing;
            }

            bool refused = false;
            for (const int length : PlainFitOrder(played))
            {
                if (length == 0) break;
                auto candidate = FindPlainCorridor(generator_, zone, length, rules_);
                if (!candidate || !ZonesStillOk(*candidate)) continue;
                const auto beyond = generator_.ZoneOf(candidate->beyond).id;
                // Query only the sides of devices already decided by the foil/alarm planner.
                if (rules_.calm && deviceTouches_ && deviceTouches_(beyond))
                {
                    refused = true;
                    continue;
                }
                if (!budget_.Take(zone, TriggerDeviceKind::Run)) return VisitResult::Ineligible;
                room_ = std::move(*candidate);
                goalZone_ = beyond;
                deck_.Commit(floor_, tier, length);
                return VisitResult::Placed;
            }
            return refused ? VisitResult::CalmRefused : VisitResult::NoFit;
        }

        bool ZonesStillOk(const PlainCorridor& candidate) const
        {
            for (const auto zone : candidate.zones)
            {
                if (arrival_ == zone) return false;
                if (zone == candidate.zone) continue;
                const auto* prior = Visit(zone);
                if (prior && (!prior->afterFirstSend || prior->tier < rules_.minTier)) return false;
            }
            return true;
        }

        MapGenerator& generator_;
        TriggerDeviceBudget& budget_;
        PlainDeck& deck_;
        int floor_;
        PlainSiteRules rules_;
        DeviceTouches deviceTouches_;
        bool ready_ = false, firstSend_ = false, roomMet_ = false;
        std::optional<GridCoord> arrival_, goalZone_;
        std::optional<PlainCorridor> room_;
        std::unordered_map<GridCoord, PlainZoneVisit, MapGenerator::CoordHash> visits_;
    };

    // Merge these into the start carve's border map. Existing carve writes retain priority over Run!.
    inline void AddPlainBorders(const PlainCorridor& run, MapGenerator::BorderOverrides& borders)
    {
        for (std::size_t i = 1; i < run.cells.size(); ++i)
        {
            auto a = run.cells[i - 1], b = run.cells[i];
            if (MapGenerator::ChunkOf(a) == MapGenerator::ChunkOf(b)) continue;
            if (b.x < a.x || b.y < a.y) std::swap(a, b);
            borders.try_emplace(MapGenerator::EdgeId(a, a.x != b.x), EdgeKind::Open);
        }
    }

    constexpr bool Passable(EdgeKind kind)
    {
        // Unity MapGrid.Passable includes windows when validating the map graph.
        return kind != EdgeKind::Wall;
    }

    namespace detail
    {
        inline constexpr int n = MapConstants::ChunkCells;
        inline constexpr int count = MapConstants::CellsPerChunk;
        using Mask = std::array<bool, count>;

        inline void WriteEdge(ChunkSnapshot& chunk, GridCoord a, GridCoord b, EdgeKind edge)
        {
            if (b.x < a.x || b.y < a.y) std::swap(a, b);
            const bool east = a.x != b.x;
            const auto origin = MapGenerator::Cell(chunk.coord, 0, 0);
            if (MapGenerator::ChunkOf(a) == chunk.coord)
                (east ? chunk.east : chunk.north)[LocalIndex(a.x - origin.x, a.y - origin.y)] = edge;
            else if (MapGenerator::ChunkOf(b) == chunk.coord)
            {
                if (east && b.x == origin.x) chunk.west[b.y - origin.y] = edge;
                else if (!east && b.y == origin.y) chunk.south[b.x - origin.x] = edge;
            }
        }

        inline void DropCoveredRooms(MapGenerator& generator, ChunkSnapshot& chunk, const Mask& corridor)
        {
            const auto indexes = [&](CellRect rect, const auto& use)
            {
                for (int y = rect.y; y < rect.y + rect.h; ++y)
                    for (int x = rect.x; x < rect.x + rect.w; ++x) use(x, y);
            };
            Mask restoreLamps{};
            std::vector<CellRect> kept;
            std::vector<RoomModuleRef> keptModules;
            for (std::size_t r = 0; r < chunk.rooms.size(); ++r)
            {
                const auto room = chunk.rooms[r];
                bool intersects = false;
                indexes(room, [&](int x, int y) { intersects |= corridor[LocalIndex(x, y)]; });
                if (!intersects)
                {
                    kept.push_back(room);
                    keptModules.push_back(r < chunk.roomModules.size() ? chunk.roomModules[r] : RoomModuleRef{});
                }
                else if (generator.ModuleOf(chunk, r))
                    indexes(room, [&](int x, int y) { restoreLamps[LocalIndex(x, y)] = true; });
            }
            if (kept.size() == chunk.rooms.size()) return;
            chunk.rooms = std::move(kept);
            chunk.roomModules = std::move(keptModules);
            generator.RebuildRoomDerivedData(chunk);
            for (int k = 0; k < count; ++k)
            {
                if (!restoreLamps[k]) continue;
                const int x = k % n, y = k / n;
                chunk.lamp[k] = ModuleLamp::Auto;
                for (auto r = chunk.rooms.size(); r > 0; --r)
                {
                    const auto room = chunk.rooms[r - 1];
                    const auto* module = generator.ModuleOf(chunk, r - 1);
                    if (!module || !room.Contains(x, y)) continue;
                    chunk.lamp[k] = module->LampAt(x - room.x, y - room.y);
                    break;
                }
            }
        }

        inline EdgeKind ReconnectKind(MapGenerator& generator, GridCoord a, GridCoord b)
        {
            const auto heightA = generator.HeightOf(a);
            const auto heightB = generator.HeightOf(b);
            if (heightA == heightB) return EdgeKind::Arch;
            return heightA == ZoneHeight::Tall || heightB == ZoneHeight::Tall ? EdgeKind::Window : EdgeKind::Door;
        }

        // Open the first generated wall between two outside components, row first, east before north, glass last.
        inline void Reconnect(MapGenerator& generator, ChunkSnapshot& chunk, const Mask& corridor)
        {
            std::array<int, count> parents{};
            const auto rootOf = [&](int i)
            {
                while (parents[i] != i) i = parents[i] = parents[parents[i]];
                return i;
            };
            for (int round = 0; round < count; ++round)
            {
                for (int k = 0; k < count; ++k) parents[k] = k;
                for (int k = 0; k < count; ++k)
                {
                    if (corridor[k]) continue;
                    if (k % n < n - 1 && !corridor[k + 1] && Passable(chunk.east[k])) parents[rootOf(k)] = rootOf(k + 1);
                    if (k / n < n - 1 && !corridor[k + n] && Passable(chunk.north[k])) parents[rootOf(k)] = rootOf(k + n);
                }

                int root = -1;
                bool joined = true;
                for (int k = 0; k < count && joined; ++k)
                {
                    if (corridor[k]) continue;
                    const int current = rootOf(k);
                    if (root < 0) root = current;
                    else joined = current == root;
                }
                if (joined) return;

                EdgeKind* best = nullptr;
                EdgeKind bestKind = EdgeKind::Window;
                for (int k = 0; k < count && bestKind == EdgeKind::Window; ++k)
                {
                    if (corridor[k]) continue;
                    for (bool east : {true, false})
                    {
                        const int other = east ? k + 1 : k + n;
                        if ((east ? k % n == n - 1 : k / n == n - 1) || corridor[other] || rootOf(k) == rootOf(other)) continue;
                        auto& edge = (east ? chunk.east : chunk.north)[k];
                        if (edge != EdgeKind::Wall) continue;

                        const auto a = MapGenerator::Cell(chunk.coord, k % n, k / n);
                        const GridCoord b{a.x + (east ? 1 : 0), a.y + (east ? 0 : 1)};
                        const auto kind = ReconnectKind(generator, a, b);
                        if (!best || (bestKind == EdgeKind::Window && kind != EdgeKind::Window))
                        {
                            best = &edge;
                            bestKind = kind;
                        }
                    }
                }
                if (!best) return;
                *best = bestKind;
            }
        }
    }

    // Apply after the ordinary generator and any carve. Use one pass when more than one tools fixture touches a chunk.
    inline void ApplyPlainCorridors(MapGenerator& generator, ChunkSnapshot& chunk, std::span<const PlainCorridor> runs)
    {
        detail::Mask corridor{};
        const auto origin = MapGenerator::Cell(chunk.coord, 0, 0);
        for (const auto& run : runs)
        {
            if (run.chunkA != chunk.coord && run.chunkB != chunk.coord) continue;
            for (const auto cell : run.cells)
                if (MapGenerator::ChunkOf(cell) == chunk.coord)
                    corridor[LocalIndex(cell.x - origin.x, cell.y - origin.y)] = true;
        }
        if (std::none_of(corridor.begin(), corridor.end(), [](bool c) { return c; })) return;
        detail::DropCoveredRooms(generator, chunk, corridor);

        for (const auto& run : runs)
        {
            if (run.chunkA != chunk.coord && run.chunkB != chunk.coord) continue;
            const GridCoord across{run.axis.y != 0 ? 1 : 0, run.axis.x != 0 ? 1 : 0};
            for (std::size_t k = 0; k < run.cells.size(); ++k)
            {
                const auto c = run.cells[k];
                detail::WriteEdge(chunk, c, {c.x + across.x, c.y + across.y}, EdgeKind::Wall);
                detail::WriteEdge(chunk, c, {c.x - across.x, c.y - across.y}, EdgeKind::Wall);
                if (k + 1 < run.cells.size()) detail::WriteEdge(chunk, c, run.cells[k + 1], EdgeKind::Open);
                if (MapGenerator::ChunkOf(c) == chunk.coord)
                    chunk.lamp[LocalIndex(c.x - origin.x, c.y - origin.y)] = ModuleLamp::Off;
            }
            detail::WriteEdge(chunk, run.outside, run.cells.front(), EdgeKind::Arch);
            detail::WriteEdge(chunk, run.Goal(), run.beyond, EdgeKind::Door);
        }
        detail::Reconnect(generator, chunk, corridor);
    }

    // F5, FrontRoomsMapValidator.ReachesWithout: a door-to-entrance walk cannot rely on the corridor.
    template<class EdgeQuery>
    bool ReachesOutside(const PlainCorridor& run, EdgeQuery edge)
    {
        constexpr std::array<GridCoord, 4> steps{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
        const GridCoord low{std::min(run.chunkA.x, run.chunkB.x) - 2, std::min(run.chunkA.y, run.chunkB.y) - 2};
        const GridCoord high{std::max(run.chunkA.x, run.chunkB.x) + 2, std::max(run.chunkA.y, run.chunkB.y) + 2};
        std::vector<GridCoord> queue{run.beyond};
        std::unordered_set<GridCoord, MapGenerator::CoordHash> visited{run.beyond};
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const auto c = queue[i];
            if (c == run.outside) return true;
            for (const auto step : steps)
            {
                const GridCoord next{c.x + step.x, c.y + step.y};
                const auto chunk = MapGenerator::ChunkOf(next);
                if (chunk.x < low.x || chunk.x > high.x || chunk.y < low.y || chunk.y > high.y ||
                    visited.contains(next) || run.Contains(next) || !Passable(edge(c, next))) continue;
                visited.insert(next);
                queue.push_back(next);
            }
        }
        return false;
    }
}
