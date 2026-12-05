#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsRelayDirector.hpp"

#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace frontrooms::migration::relay {

constexpr float Unreachable = std::numeric_limits<float>::infinity();
constexpr float OrthogonalMetres = 3.f, DiagonalMetres = 4.2426407f;
constexpr float AjarOpening = 4.f, ShutOpening = 9.f;
constexpr float SourceFieldCap = 90.f, PlayerFieldCap = 45.f;
constexpr float ExitLineSlack = .05f, HeardDoorMetres = .20f;

enum class NoiseKind : std::uint8_t { Glass, Sprint, Device, Pry, Ease, Barge, Slam, Unlock, Rattle, PhoneDock, PhoneHum, PhoneBeep, Walk };

inline float Loudness(NoiseKind sound) {
    switch (sound) {
    case NoiseKind::Glass: return 60.f;
    case NoiseKind::Device: return 45.f;
    case NoiseKind::Sprint:
    case NoiseKind::Slam: return 27.f;
    case NoiseKind::Barge: return 18.f;
    case NoiseKind::Pry: return 8.f;
    case NoiseKind::Ease:
    case NoiseKind::Unlock:
    case NoiseKind::Rattle:
    case NoiseKind::PhoneBeep: return 6.f;
    case NoiseKind::PhoneDock:
    case NoiseKind::PhoneHum: return 3.f;
    case NoiseKind::Walk: return 9.f;
    }
    return 0.f;
}

struct AcousticPassage final {
    EdgeKind kind = EdgeKind::Wall;
    float cost = Unreachable;
};

struct Distance final {
    float metres = Unreachable;
    float openingCost = Unreachable;
};

// FrontRoomsMapPathField. The host supplies only loaded cells and the current door and window costs.
class PathField final {
public:
    explicit PathField(float cap = SourceFieldCap)
        : cap_(std::max(0.f, cap)), radius_(static_cast<int>(std::ceil(cap_ / OrthogonalMetres)) + 1),
          side_(radius_ * 2 + 1), nodes_(side_ * side_) {}

    Distance At(GridCoord cell) const {
        const int index = Index(cell);
        return index >= 0 && nodes_[index].settled ? nodes_[index].distance : Distance{};
    }

    int Visited() const { return visited_; }

    template <class IsBuilt, class Passage>
    void Build(GridCoord root, std::optional<GridCoord> second, IsBuilt&& built, Passage&& passage) {
        root_ = root;
        visited_ = 0;
        std::fill(nodes_.begin(), nodes_.end(), Node{});
        heap_.clear();
        if (!built(root)) return;
        Reach(Index(root), 0.f, 0.f);
        if (second && *second != root && built(*second)) Reach(Index(*second), 0.f, 0.f);

        constexpr GridCoord offsets[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        while (!heap_.empty()) {
            const Pending head = Pop();
            Node& node = nodes_[head.index];
            if (node.settled || head.metres > node.distance.metres) continue;
            node.settled = true;
            ++visited_;
            const GridCoord cell{
                head.index % side_ - radius_ + root_.x, head.index / side_ - radius_ + root_.y,
            };
            bool plain[4]{};
            for (int i = 0; i < 4; ++i) {
                const GridCoord next{cell.x + offsets[i].x, cell.y + offsets[i].y};
                if (!built(next)) continue;
                const AcousticPassage edge = passage(cell, next);
                if (edge.kind == EdgeKind::Wall) continue;
                plain[i] = edge.kind == EdgeKind::Open;
                if (std::isinf(edge.cost)) continue;
                const int nextIndex = Index(next);
                if (nextIndex >= 0 && !nodes_[nextIndex].settled)
                    Reach(nextIndex, head.metres + OrthogonalMetres + edge.cost, node.distance.openingCost + edge.cost);
            }
            for (int corner = 0; corner < 4; ++corner) {
                const int dx = corner < 2 ? 1 : -1;
                const int dy = corner % 2 == 0 ? 1 : -1;
                if (!plain[dx > 0 ? 0 : 1] || !plain[dy > 0 ? 2 : 3]) continue;
                const GridCoord next{cell.x + dx, cell.y + dy};
                const int index = Index(next);
                if (index < 0 || nodes_[index].settled || !built(next)) continue;
                if (passage(GridCoord{cell.x + dx, cell.y}, next).kind != EdgeKind::Open ||
                    passage(GridCoord{cell.x, cell.y + dy}, next).kind != EdgeKind::Open) continue;
                Reach(index, head.metres + DiagonalMetres, node.distance.openingCost);
            }
        }
    }

private:
    struct Node final { Distance distance; bool settled = false; };
    struct Pending final { int index; float metres; };
    float cap_;
    int radius_, side_, visited_ = 0;
    GridCoord root_;
    std::vector<Node> nodes_;
    std::vector<Pending> heap_;

    int Index(GridCoord cell) const {
        const auto x = static_cast<std::int64_t>(cell.x) - root_.x + radius_;
        const auto y = static_cast<std::int64_t>(cell.y) - root_.y + radius_;
        if (x < 0 || y < 0 || x >= side_ || y >= side_) return -1;
        return static_cast<int>(x + y * side_);
    }

    void Reach(int index, float metres, float openingCost) {
        if (index < 0 || metres > cap_) return;
        Distance& prior = nodes_[index].distance;
        if (metres > prior.metres + 1e-4f ||
            (std::abs(metres - prior.metres) <= 1e-4f && openingCost >= prior.openingCost - 1e-4f)) return;
        prior = {metres, openingCost};

        std::size_t at = heap_.size();
        heap_.push_back({index, metres});
        while (at > 0) {
            const std::size_t parent = (at - 1) / 2;
            if (heap_[parent].metres <= metres) break;
            heap_[at] = heap_[parent];
            at = parent;
        }
        heap_[at] = {index, metres};
    }

    Pending Pop() {
        const Pending first = heap_.front();
        const Pending last = heap_.back();
        heap_.pop_back();
        if (heap_.empty()) return first;
        std::size_t at = 0;
        for (std::size_t child = 1; child < heap_.size(); child = at * 2 + 1) {
            if (child + 1 < heap_.size() && heap_[child + 1].metres < heap_[child].metres) ++child;
            if (heap_[child].metres >= last.metres) break;
            heap_[at] = heap_[child];
            at = child;
        }
        heap_[at] = last;
        return first;
    }
};

inline int EstimateErrorCells(float metres, float range, bool throughShut) {
    if (range <= 0.f) return 0;
    int cells = static_cast<int>(std::floor(2.f * metres / range + .5f));
    if (throughShut && metres > range * .5f) ++cells;
    return std::clamp(cells, 0, 3);
}

enum class Hearing : std::uint8_t { Deaf, OutOfRange, Heard };

struct HearingContext final {
    GridCoord sourceCell;
    GridCoord listener;
    std::optional<GridCoord> otherSideOfOpening;
    std::optional<GridCoord> exitFront;
    float metresFromOpening = Unreachable;
    float metresIntoExit = 0.f;
    float loudness = 0.f, hearing = 1.f;
    bool released = false, lockingOn = false, chasing = false, seesPlayer = false;
    bool breaking = false, withdrawing = false, fading = false, cautiousLookUsed = false;
};

struct HearingResult final {
    Hearing result = Hearing::Deaf;
    GridCoord sourceCell;
    std::optional<GridCoord> otherSideOfOpening;
    Distance route;
    float range = 0.f, margin = 0.f;
    int errorCells = 0;
};

template <class IsBuilt, class Passage>
HearingResult MeasureHearing(const HearingContext& input, PathField& field, IsBuilt&& built, Passage&& passage) {
    HearingResult output;
    if (!input.released || input.lockingOn || (input.chasing && input.seesPlayer)) return output;
    if (!input.chasing && !input.breaking && (input.withdrawing || input.fading) && input.cautiousLookUsed) return output;

    output.range = std::max(0.f, input.loudness * input.hearing) * (input.withdrawing ? .5f : 1.f);
    if (input.exitFront && input.metresIntoExit > ExitLineSlack) return output;
    output.sourceCell = input.exitFront.value_or(input.sourceCell);
    if (!input.exitFront && input.metresFromOpening <= HeardDoorMetres) output.otherSideOfOpening = input.otherSideOfOpening;

    if (output.range > SourceFieldCap) output.route = {0.f, 0.f};
    else {
        field.Build(output.sourceCell, output.otherSideOfOpening, built, passage);
        output.route = field.At(input.listener);
    }
    if (output.route.metres > output.range) {
        output.result = Hearing::OutOfRange;
        return output;
    }
    output.result = Hearing::Heard;
    output.margin = output.range - output.route.metres;
    output.errorCells = EstimateErrorCells(output.route.metres, output.range, output.route.openingCost >= ShutOpening);
    return output;
}

}  // namespace frontrooms::migration::relay
