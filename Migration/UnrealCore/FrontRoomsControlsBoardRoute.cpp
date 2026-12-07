#include "FrontRoomsControlsBoardRoute.hpp"

#include <limits>

namespace frontrooms::migration::controls_board
{
    namespace
    {
        constexpr float Cell = 2.f;
        constexpr int Columns = int(Width / Cell);
        constexpr int Rows = int(Height / Cell);
        constexpr int Cells = Columns * Rows;
        constexpr float Tolerance = .01f;

        bool IsPath(const Part& part, Text control)
        {
            return !control.empty() && (SameControl(part.control, control) || SameControl(part.alternate, control));
        }

        Point CentreAt(int x, int y) { return {x * Cell + Cell * .5f, y * Cell + Cell * .5f}; }

        Rect SegmentRect(Leader segment)
        {
            return {std::min(segment.from.x, segment.to.x), std::min(segment.from.y, segment.to.y),
                std::max(1.f, std::abs(segment.from.x - segment.to.x)),
                std::max(1.f, std::abs(segment.from.y - segment.to.y))};
        }

        void AddOrthogonal(std::vector<Leader>& path, std::span<const Point> points)
        {
            for (std::size_t i = 1; i < points.size(); ++i)
            {
                const Point from = points[i - 1];
                const Point to = points[i];
                if (std::abs(from.x - to.x) > 1.5f && std::abs(from.y - to.y) > 1.5f)
                {
                    const Point corner{from.x, to.y};
                    path.push_back({from, corner});
                    path.push_back({corner, to});
                }
                else path.push_back({from, to});
            }
        }

        struct Candidate { float score; int location; };

        // The Unity board takes equal-priority nodes in this binary heap's order. Maintaining
        // its comparisons keeps the selected side of a gutter stable for tied paths.
        class OpenSet
        {
        public:
            bool Empty() const { return heap.empty(); }
            void Push(Candidate node)
            {
                heap.push_back(node);
                for (std::size_t i = heap.size() - 1; i > 0;)
                {
                    const auto parent = (i - 1) / 2;
                    if (heap[parent].score <= heap[i].score) break;
                    std::swap(heap[parent], heap[i]);
                    i = parent;
                }
            }
            Candidate Pop()
            {
                const auto top = heap.front();
                heap.front() = heap.back();
                heap.pop_back();
                for (std::size_t i = 0; i < heap.size();)
                {
                    const std::size_t left = i * 2 + 1, right = left + 1;
                    std::size_t next = i;
                    if (left < heap.size() && heap[left].score < heap[next].score) next = left;
                    if (right < heap.size() && heap[right].score < heap[next].score) next = right;
                    if (next == i) break;
                    std::swap(heap[next], heap[i]);
                    i = next;
                }
                return top;
            }

        private:
            std::vector<Candidate> heap;
        };

        class Router
        {
        public:
            Router(const Rect& target, Point from) : goal(target), source(from), blocked(Cells, false) {}

            void Block(Rect rect, float clearance)
            {
                const auto start = [clearance](float min) { return std::max(0, int(std::ceil((min - clearance - Cell * .5f) / Cell))); };
                const auto end = [clearance](float max, int limit) { return std::min(limit - 1, int(std::floor((max + clearance - Cell * .5f) / Cell))); };
                const int x0 = start(rect.x), x1 = end(rect.Right(), Columns);
                for (int y = start(rect.y); y <= end(rect.Bottom(), Rows); ++y)
                    for (int x = x0; x <= x1; ++x)
                        blocked[y * Columns + x] = true;
            }

            std::vector<Point> Find(Deck deck) const
            {
                const int sx = std::clamp(int(std::floor(source.x / Cell)), 0, Columns - 1);
                const int sy = std::clamp(int(std::floor(source.y / Cell)), 0, Rows - 1);
                const Point middle{std::floor(goal.Centre().x), std::floor(goal.Centre().y)};
                const auto at = [](int x, int y, int direction) { return (y * Columns + x) * 4 + direction; };
                const auto midpoint = [](int state) { const int cell = state / 4; return CentreAt(cell % Columns, cell / Columns); };
                const auto heuristic = [this](Point p)
                {
                    return (std::max({goal.x - p.x, 0.f, p.x - goal.Right()}) +
                        std::max({goal.y - p.y, 0.f, p.y - goal.Bottom()})) / Cell;
                };
                const auto endCell = [this, middle](Point p)
                {
                    const float dx = std::max({goal.x - p.x, 0.f, p.x - goal.Right()});
                    const float dy = std::max({goal.y - p.y, 0.f, p.y - goal.Bottom()});
                    if (dx < Tolerance && dy >= 1.f && dy <= 4.f) return std::abs(p.x - middle.x) <= 1.f;
                    if (dy < Tolerance && dx >= 1.f && dx <= 4.f) return std::abs(p.y - middle.y) <= 1.f;
                    return false;
                };

                OpenSet open;
                std::vector<int> cost(Cells * 4, std::numeric_limits<int>::max());
                std::vector<int> came(Cells * 4, -1);
                for (int direction = 0; direction < 4; ++direction)
                {
                    const int state = at(sx, sy, direction);
                    cost[state] = 0;
                    open.Push({heuristic(CentreAt(sx, sy)), state});
                }

                constexpr int dx[]{1, -1, 0, 0};
                constexpr int dy[]{0, 0, 1, -1};
                int found = -1;
                for (int guard = 0; !open.Empty() && guard < 400000; ++guard)
                {
                    const int state = open.Pop().location;
                    const int cell = state / 4, direction = state % 4;
                    const int cx = cell % Columns, cy = cell / Columns;
                    if ((cx != sx || cy != sy) && endCell(CentreAt(cx, cy)))
                    {
                        found = state;
                        break;
                    }
                    for (int nextDirection = 0; nextDirection < 4; ++nextDirection)
                    {
                        const int x = cx + dx[nextDirection], y = cy + dy[nextDirection];
                        if (x < 0 || x >= Columns || y < 0 || y >= Rows || blocked[y * Columns + x]) continue;
                        const int next = at(x, y, nextDirection);
                        const int nextCost = cost[state] + 1 + (nextDirection != direction ? 12 : 0);
                        if (cost[next] <= nextCost) continue;
                        cost[next] = nextCost;
                        came[next] = state;
                        open.Push({nextCost + heuristic(CentreAt(x, y)), next});
                    }
                }
                if (found < 0) return {source, goal.Centre()};

                std::vector<Point> cells;
                for (int state = found; state >= 0; state = came[state]) cells.push_back(midpoint(state));
                std::reverse(cells.begin(), cells.end());
                cells.insert(cells.begin(), source);

                const Point end = cells.back();
                const bool vertical = end.x >= goal.x && end.x <= goal.Right();
                for (std::size_t i = cells.size() - 1; i > 0; --i)
                {
                    auto& point = cells[i];
                    if (std::abs(vertical ? point.x - end.x : point.y - end.y) > Tolerance) break;
                    if (vertical) point.x = middle.x;
                    else point.y = middle.y;
                }
                if (vertical) cells.push_back({cells.back().x, end.y < goal.y ? goal.y : goal.Bottom()});
                else cells.push_back({end.x < goal.x ? goal.x : goal.Right(), cells.back().y});

                std::vector<Point> corners{source};
                for (std::size_t i = 1; i + 1 < cells.size(); ++i)
                {
                    const Point a = corners.back(), b = cells[i], c = cells[i + 1];
                    const bool verticalLine = std::abs(a.x - b.x) < Tolerance && std::abs(b.x - c.x) < Tolerance;
                    const bool horizontalLine = std::abs(a.y - b.y) < Tolerance && std::abs(b.y - c.y) < Tolerance;
                    if (!verticalLine && !horizontalLine) corners.push_back(b);
                }
                corners.push_back(cells.back());

                if (deck == Deck::KeyboardMouse)
                {
                    const float gapTop = KeyY[0] + KeySize;
                    const float gapMid = gapTop + std::floor((KeyY[1] - gapTop) * .5f);
                    for (std::size_t i = 1; i + 2 < corners.size(); ++i)
                    {
                        auto& a = corners[i];
                        auto& b = corners[i + 1];
                        if (std::abs(a.y - b.y) > Tolerance || a.y <= gapTop || a.y >= KeyY[1]) continue;
                        a.y = b.y = gapMid;
                    }
                }
                return corners;
            }

        private:
            Rect goal;
            Point source;
            std::vector<bool> blocked;
        };
    }

    std::vector<std::vector<Leader>> RouteLeaders(Deck deck, std::span<const PlacedCallout> rows,
        std::span<const Rect> labels)
    {
        std::vector<std::vector<Leader>> leaders(rows.size());
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (const auto straight = rows[i].StraightLeader()) leaders[i].push_back(*straight);

        const auto parts = Parts(deck);
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            if (!row.NeedsReroute()) continue;
            const auto target = std::find_if(parts.begin(), parts.end(),
                [&](const Part& part) { return IsPath(part, row.target); });
            if (target == parts.end()) continue;

            Router router(target->bounds, row.slot->leader.from);
            for (const auto& part : parts)
                if (!part.control.empty() && !IsPath(part, row.target))
                    router.Block(part.bounds, part.shape == Shape::Keycap ? 1.f : 2.f);
            for (std::size_t other = 0; other < rows.size(); ++other)
            {
                if (other == i) continue;
                if (other < labels.size()) router.Block(labels[other], 2.f);
                for (const auto& leader : leaders[other]) router.Block(SegmentRect(leader), 2.f);
            }
            AddOrthogonal(leaders[i], router.Find(deck));
        }
        return leaders;
    }
}
