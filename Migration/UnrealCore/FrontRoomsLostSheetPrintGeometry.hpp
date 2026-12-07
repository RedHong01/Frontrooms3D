#pragma once

#include "FrontRoomsLostSheet.hpp"

#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace frontrooms::migration::lost_sheet_print
{
    constexpr double CellMetres = 3.0;
    constexpr double WallWidth = 1.1;
    constexpr double DoorWidth = 1.0;
    constexpr double WindowWidth = 1.4;
    constexpr double ArcWidth = 0.3;
    constexpr double LeafWidth = 0.5;
    constexpr double GlassWidth = 0.25;
    constexpr double RouteWidth = 0.9;
    constexpr double PointerLength = 4.5;
    constexpr double PointerHalfWidth = 2.6;

    struct Point
    {
        double x = 0, y = 0;

        constexpr Point operator+(Point p) const { return {x + p.x, y + p.y}; }
        constexpr Point operator-(Point p) const { return {x - p.x, y - p.y}; }
        constexpr Point operator*(double n) const { return {x * n, y * n}; }
        constexpr double Dot(Point p) const { return x * p.x + y * p.y; }
        double Length() const { return std::sqrt(Dot(*this)); }
    };

    struct Rect
    {
        Point min, max;
    };

    inline Rect Bounds(std::span<const Point> points)
    {
        Rect rect{points.front(), points.front()};
        for (Point p : points)
        {
            rect.min = {std::min(rect.min.x, p.x), std::min(rect.min.y, p.y)};
            rect.max = {std::max(rect.max.x, p.x), std::max(rect.max.y, p.y)};
        }
        return rect;
    }

    inline int RoundEven(double value)
    {
        const int floor = static_cast<int>(std::floor(value));
        const double fraction = value - floor;
        return floor + int(fraction > .5 || (fraction == .5 && floor % 2 != 0));
    }

    inline Rect Expand(Rect rect, double amount)
    {
        return {rect.min - Point{amount, amount}, rect.max + Point{amount, amount}};
    }

    inline int Sign(double value) { return (value > 0) - (value < 0); }
    inline Point Sign(Point p) { return {double(Sign(p.x)), double(Sign(p.y))}; }

    enum class Goal : std::uint8_t { None, Exit, Station };
    enum class RouteEnd : std::uint8_t { None, Exit, Desk, MatchLine, Inside };
    enum class MatchSide : std::int8_t { None = -1, Up, Right, Down, Left };

    struct Side
    {
        EdgeKind kind = EdgeKind::Wall;
        std::uint8_t doorBits = 0;
        float centre = 0.f;
        float span = 0.f;
    };

    struct Cell
    {
        bool shown = false;
        std::array<Side, 4> sides;
    };

    struct Plan
    {
        CellRect window;
        std::span<const Cell> cells;
        std::span<const GridCoord> route;
        GridCoord reader, target, exit;
        unsigned wall = 1;
        float along = 0.f;
        Goal goal = Goal::None;
        int floor = 1;
        int sheet = 0, matchSheet = 0;
        bool exitStair = false;
        bool exitLocked = false;
        bool stationFloor = false;

        bool Contains(GridCoord p) const { return window.Contains(p.x, p.y); }
        const Cell& At(GridCoord p) const { return cells[(p.x - window.x) + (p.y - window.y) * window.w]; }
        bool Shown(GridCoord p) const { return Contains(p) && At(p).shown; }
        bool IsValid() const
        {
            return window.w > 0 && window.w <= 64 && window.h > 0 && window.h <= 64 &&
                cells.size() == std::size_t(window.w * window.h) && wall < 4;
        }
    };

    struct Layout
    {
        static constexpr std::array<double, 4> Scales{1000. / 96., 1000. / 128., 1000. / 192., 1000. / 384.};
        static constexpr double MatchLineOff = 3.0;

        Point forward, right;
        Point mapCentre, paperCentre, reader;
        Rect box;
        unsigned scale = 0;
        int sheet = 0, matchSheet = 0;
        MatchSide match = MatchSide::None;

        double MillimetresPerMetre() const { return Scales[scale]; }

        Point Direction(Point mapDelta) const { return {mapDelta.Dot(right), -mapDelta.Dot(forward)}; }
        Point OnPaper(Point map) const { return paperCentre + Direction(map - mapCentre) * MillimetresPerMetre(); }
    };

    // FrontRoomsEgressSheetDraw.Layout, in paper millimetres.
    inline Layout MakeLayout(const Plan& plan)
    {
        constexpr std::array<Point, 4> direction{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
        constexpr double BubbleMargin = 10.8, MatchMargin = 8., BandTop = 45.2, BandBottom = 207.2;
        constexpr double BandLeft = 20., BandRight = 292.;
        Layout layout;
        layout.forward = direction[plan.wall];
        layout.right = {layout.forward.y, -layout.forward.x};
        const int across = layout.forward.x == 0 ? plan.window.w : plan.window.h;
        const int deep = layout.forward.x == 0 ? plan.window.h : plan.window.w;
        layout.mapCentre = {(plan.window.x + plan.window.w * .5) * CellMetres,
            (plan.window.y + plan.window.h * .5) * CellMetres};

        if (plan.route.size() >= 2 && !plan.Contains(plan.route.back()))
        {
            const auto last = plan.route.back();
            const auto previous = plan.route[plan.route.size() - 2];
            const Point side = layout.Direction({double(last.x) - previous.x, double(last.y) - previous.y});
            if (side.y < -.5) layout.match = MatchSide::Up;
            else if (side.x > .5) layout.match = MatchSide::Right;
            else if (side.y > .5) layout.match = MatchSide::Down;
            else layout.match = MatchSide::Left;
        }
        const bool bubbleTop = layout.match != MatchSide::Up;
        const bool bubbleLeft = layout.match != MatchSide::Left;
        const double top = (bubbleTop ? BubbleMargin : 0.) + (layout.match == MatchSide::Up ? MatchMargin : 0.);
        const double bottom = (bubbleTop ? 0. : BubbleMargin) + (layout.match == MatchSide::Down ? MatchMargin : 0.);
        const double left = (bubbleLeft ? BubbleMargin : 0.) + (layout.match == MatchSide::Left ? MatchMargin : 0.);
        const double right = (bubbleLeft ? 0. : BubbleMargin) + (layout.match == MatchSide::Right ? MatchMargin : 0.);

        layout.scale = static_cast<unsigned>(Layout::Scales.size() - 1);
        for (unsigned i = 0; i < Layout::Scales.size(); ++i)
        {
            const double cell = CellMetres * Layout::Scales[i];
            if (deep * cell + top + bottom <= BandBottom - BandTop && across * cell + left + right <= BandRight - BandLeft)
            {
                layout.scale = i;
                break;
            }
        }
        const double width = across * CellMetres * layout.MillimetresPerMetre();
        const double height = deep * CellMetres * layout.MillimetresPerMetre();
        layout.box.min = {BandLeft + left + (BandRight - BandLeft - left - right - width) * .5,
            BandTop + top + (BandBottom - BandTop - top - bottom - height) * .5};
        layout.box.max = layout.box.min + Point{width, height};
        layout.paperCentre = (layout.box.min + layout.box.max) * .5;
        layout.reader = layout.OnPaper(Point{plan.reader.x * CellMetres + 1.5, plan.reader.y * CellMetres + 1.5} + layout.right * plan.along);
        std::uint32_t hash = 2166136261u;
        for (int key : {plan.floor, plan.reader.x, plan.reader.y})
            hash = (hash ^ static_cast<std::uint32_t>(key)) * 16777619u;
        hash ^= hash >> 15;
        layout.sheet = plan.sheet > 0 ? plan.sheet : 4 + static_cast<int>((hash & 0x7fffffffu) % 95u);
        layout.matchSheet = plan.matchSheet > 0 ? plan.matchSheet : layout.sheet + 1;
        if (layout.matchSheet > 99) layout.matchSheet = 4;
        return layout;
    }

    struct Door
    {
        Point hinge, openTip, closedTip;
    };

    inline Door SwingDoor(const Layout& layout, Point start, bool east, std::uint8_t bits)
    {
        const double hinge = (bits & 1) != 0 ? 2.0 : 1.0;
        const double other = (bits & 1) != 0 ? 1.0 : 2.0;
        const int into = (bits & 2) != 0 ? 1 : -1;
        const Point along = east ? Point{0, 1} : Point{1, 0};
        const Point perpendicular = east ? Point{double(into), 0} : Point{0, double(into)};
        return {layout.OnPaper(start + along * hinge), layout.OnPaper(start + along * hinge + perpendicular * DoorWidth),
            layout.OnPaper(start + along * other)};
    }

    struct Route
    {
        std::vector<Point> points;
        RouteEnd end = RouteEnd::None;
    };

    namespace detail
    {
        inline void AddOrthogonal(std::vector<Point>& points, Point a, Point b, int entryVertical, int exitVertical, GridCoord cell)
        {
            if (std::abs(a.x - b.x) >= 1e-6 && std::abs(a.y - b.y) >= 1e-6)
            {
                if (exitVertical == -1)
                    points.push_back(entryVertical == 1 ? Point{b.x, a.y} : Point{a.x, b.y});
                else if (entryVertical == -1 || entryVertical != exitVertical)
                    points.push_back(exitVertical == 1 ? Point{a.x, b.y} : Point{b.x, a.y});
                else if (exitVertical == 1)
                {
                    const double x = cell.x * CellMetres + 1.5;
                    points.push_back({x, a.y});
                    points.push_back({x, b.y});
                }
                else
                {
                    const double y = cell.y * CellMetres + 1.5;
                    points.push_back({a.x, y});
                    points.push_back({b.x, y});
                }
            }
            points.push_back(b);
        }

        inline void ClipStart(std::vector<Point>& points, Point centre, double radius)
        {
            while (points.size() >= 2)
            {
                const Point a = points[0], b = points[1];
                if ((b - centre).Length() <= radius)
                {
                    points.erase(points.begin());
                    continue;
                }
                if ((a - centre).Length() >= radius) return;
                double lo = 0., hi = 1.;
                for (int i = 0; i < 40; ++i)
                {
                    const double middle = (lo + hi) * .5;
                    const Point point = a + (b - a) * middle;
                    if ((point - centre).Length() < radius) lo = middle;
                    else hi = middle;
                }
                points[0] = a + (b - a) * hi;
                return;
            }
            points.clear();
        }
    }

    inline Rect DeskBounds(const Plan& plan, const Layout& layout)
    {
        const Point centre = layout.OnPaper({plan.target.x * CellMetres + 1.5, plan.target.y * CellMetres + 1.5});
        return {centre - Point{7, 4.375}, centre + Point{7, 4.375}};
    }

    // FrontRoomsEgressSheetDraw.Route, before generating the individual dashes.
    inline Route BuildRoute(const Plan& plan, const Layout& layout, bool deskDrawn)
    {
        Route route;
        if (plan.route.empty()) return route;
        const Point start = Point{plan.reader.x * CellMetres + 1.5, plan.reader.y * CellMetres + 1.5} + layout.right * plan.along;
        std::vector<Point> mapPoints{start};
        int entryVertical = -1;
        Point previous = start;
        std::size_t last = 0;
        for (std::size_t step = 0; step + 1 < plan.route.size(); ++step)
        {
            const auto a = plan.route[step], b = plan.route[step + 1];
            const int dx = b.x - a.x, dy = b.y - a.y;
            if (std::abs(dx) + std::abs(dy) != 1 || !plan.Contains(a)) break;
            const auto& side = plan.At(a).sides[dx == 1 ? 0 : dy == 1 ? 1 : dx == -1 ? 2 : 3];
            const double c = side.kind == EdgeKind::Arch && side.span > .05f &&
                std::abs(side.centre - 1.5) > side.span * .5 - .25 ? side.centre : 1.5;
            const Point crossing = dx != 0 ? Point{(dx > 0 ? a.x + 1 : a.x) * CellMetres, a.y * CellMetres + c}
                : Point{a.x * CellMetres + c, (dy > 0 ? a.y + 1 : a.y) * CellMetres};
            const int exitVertical = dx != 0 ? 1 : 0;
            detail::AddOrthogonal(mapPoints, previous, crossing, entryVertical, exitVertical, a);
            previous = crossing;
            entryVertical = exitVertical;
            last = step + 1;
        }

        const auto end = plan.route[last];
        double tipBack = .8;
        if (!plan.Contains(end)) route.end = RouteEnd::MatchLine;
        else if (plan.goal == Goal::Exit && end.x == plan.exit.x && end.y == plan.exit.y - 1)
        {
            detail::AddOrthogonal(mapPoints, previous, {end.x * CellMetres + 1.5, (end.y + 1) * CellMetres},
                entryVertical, 0, end);
            route.end = RouteEnd::Exit;
            tipBack = WallWidth * .5 + 1;
        }
        else if (plan.goal == Goal::Station && end == plan.target) route.end = RouteEnd::Desk;
        else if (last > 0)
        {
            detail::AddOrthogonal(mapPoints, previous, {end.x * CellMetres + 1.5, end.y * CellMetres + 1.5}, entryVertical, -1, end);
            route.end = RouteEnd::Inside;
        }

        const auto near = [](double a, double b) { return std::abs(a - b) < 1e-6; };
        for (const Point map : mapPoints)
        {
            const Point p = layout.OnPaper(map);
            if (route.points.empty() || !near(route.points.back().x, p.x) || !near(route.points.back().y, p.y))
                route.points.push_back(p);
        }
        for (int i = static_cast<int>(route.points.size()) - 2; i >= 1; --i)
        {
            const Point a = route.points[i - 1], b = route.points[i], c = route.points[i + 1];
            if ((near(a.x, b.x) && near(b.x, c.x)) || (near(a.y, b.y) && near(b.y, c.y)))
                route.points.erase(route.points.begin() + i);
        }
        if (route.points.size() < 2) return route;

        Point& tip = route.points.back();
        const Point step = Sign(tip - route.points[route.points.size() - 2]);
        if (route.end == RouteEnd::MatchLine) tip = tip + step * Layout::MatchLineOff;
        else if (route.end == RouteEnd::Desk && deskDrawn)
        {
            const Rect desk = DeskBounds(plan, layout);
            if (step.x != 0.) tip.x = step.x > 0. ? desk.min.x - .8 : desk.max.x + .8;
            if (step.y != 0.) tip.y = step.y > 0. ? desk.min.y - .8 : desk.max.y + .8;
        }
        else tip = tip - step * tipBack;
        detail::ClipStart(route.points, layout.reader, 5.3 + .6);
        return route;
    }

    struct RouteInk
    {
        std::vector<Rect> dashes, labelKeepouts;
        std::array<Point, 3> arrow;
        Rect bounds;
    };

    inline RouteInk DashRoute(const Route& route)
    {
        constexpr double dash = 3.5, period = dash + 2.0, half = RouteWidth * .5;
        RouteInk ink;
        if (route.points.size() < 2) return ink;
        const Point tip = route.points.back();
        const Point direction = Sign(tip - route.points[route.points.size() - 2]);
        auto points = route.points;
        points.back() = tip - direction * 3.;
        ink.bounds = Bounds(points);
        ink.bounds.min = ink.bounds.min - Point{3, 3};
        ink.bounds.max = ink.bounds.max + Point{3, 3};

        double phase = 0;
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            const Point a = points[i], b = points[i + 1];
            const double length = std::abs(b.x - a.x) + std::abs(b.y - a.y);
            if (length < 1e-9) continue;
            const Point step = Sign(b - a);
            if (i > 0 && std::fmod(phase, period) < dash) ink.dashes.push_back({a - Point{half, half}, a + Point{half, half}});
            for (double walked = 0; walked < length - 1e-9;)
            {
                const double inPeriod = std::fmod(phase, period);
                const bool drawing = inPeriod < dash;
                const double advance = std::min((drawing ? dash : period) - inPeriod, length - walked);
                if (drawing)
                {
                    const Point from = a + step * walked, to = a + step * (walked + advance);
                    const Point width{step.x == 0 ? half : 0., step.y == 0 ? half : 0.};
                    const Rect rect{{std::min(from.x, to.x) - width.x, std::min(from.y, to.y) - width.y},
                        {std::max(from.x, to.x) + width.x, std::max(from.y, to.y) + width.y}};
                    ink.dashes.push_back(rect);
                    ink.labelKeepouts.push_back(Expand(rect, .6));
                }
                walked += advance;
                phase += advance;
            }
        }
        const Point unit = direction * (1. / direction.Length());
        const Point cross{-unit.y, unit.x};
        ink.arrow = {tip, tip - unit * PointerLength + cross * PointerHalfWidth,
            tip - unit * PointerLength - cross * PointerHalfWidth};
        return ink;
    }
}
