#pragma once

#include "FrontRoomsLostSheetPrintRaster.hpp"

#include <string>

namespace frontrooms::migration::lost_sheet_print
{
    namespace detail
    {
        enum class Align { Left, Centre, Right };

        inline double WordsWidth(const Atlas& atlas, std::string_view style, std::span<const std::string_view> keys, double track)
        {
            double sum = 0.;
            for (const auto key : keys)
                if (const auto* word = atlas.FindWord(key, style)) sum += word->advance + track;
            return std::max(0., sum - track);
        }

        inline void DrawWords(Raster& raster, const Atlas& atlas, std::string_view style, std::span<const std::string_view> keys,
            double track, Point at, Align align, Rgb ink = Black)
        {
            const double total = WordsWidth(atlas, style, keys, track);
            if (align != Align::Left) at.x -= align == Align::Centre ? total * .5 : total;
            for (const auto key : keys)
            {
                const auto* word = atlas.FindWord(key, style);
                if (!word) continue;
                raster.DrawWord(atlas, *word, at, ink);
                at.x += word->advance + track;
            }
        }

        inline std::vector<std::string_view> NumberKeys(std::string_view prefix, int n)
        {
            constexpr std::array<std::string_view, 10> digits{"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
            std::vector<std::string_view> keys;
            if (!prefix.empty()) keys.push_back(prefix);
            for (char d : std::to_string(n))
                if (d >= '0' && d <= '9') keys.push_back(digits[d - '0']);
            return keys;
        }

        inline std::vector<std::string_view> LevelKeys(int floor)
        {
            if (floor <= 1) return {"LEVEL 0"};
            if (floor > 10) return {"LEVEL B", "1", "0", "+"};
            return NumberKeys("LEVEL B", floor - 1);
        }
    }

    inline void DrawTitle(Raster& raster, const Plan& plan, const Layout& layout, const Atlas& atlas)
    {
        using detail::Align;
        const std::array<std::string_view, 1> title{"EVACUATION PLAN"};
        const auto level = detail::LevelKeys(plan.floor);
        raster.Outline({{12., 12.}, {420., 267.}}, .7, Black);
        detail::DrawWords(raster, atlas, "head", title, .6, {20., 37.}, Align::Left);
        detail::DrawWords(raster, atlas, "head", level, .6, {412., 37.}, Align::Right);
        raster.RectFill({{20., 44. - .3}, {412., 44. + .3}}, Black);

        const auto style = plan.floor > 10 ? "tb32" : "tb36";
        const double cap = plan.floor > 10 ? 3.2f : 3.6f;
        const std::array<std::vector<std::string_view>, 3> cells{level, detail::NumberKeys("SHEET A-", layout.sheet), {"PRINTED 11/89"}};
        std::array<double, 3> widths{};
        double sum = 0.;
        for (std::size_t i = 0; i < cells.size(); ++i)
        {
            widths[i] = detail::WordsWidth(atlas, style, cells[i], .15) + .15 + 6.;
            sum += widths[i];
        }
        const double scale = 112. / sum;
        constexpr double top = 243., height = 16.;
        raster.Outline({{300., top}, {412., top + height}}, .6, Black);
        double x = 300.;
        for (std::size_t i = 0; i < cells.size(); ++i)
        {
            const double width = widths[i] * scale;
            if (i > 0) raster.RectFill({{x - .3, top}, {x + .3, top + height}}, Black);
            detail::DrawWords(raster, atlas, style, cells[i], .15, {x + width / 2., top + height / 2. + cap / 2.}, Align::Centre);
            x += width;
        }
    }

    inline void DrawGrid(Raster& raster, const Plan& plan, const Layout& layout, const Atlas& atlas)
    {
        constexpr std::string_view letters = "ABCDEFGHJKLMNPQRSTUVWXYZ";
        constexpr std::array pattern{6., 2., 1., 2.};
        const auto number = [](int value, int period) { return ((value % period) + period) % period; };
        const auto draw = [&](Point start, Point end, std::span<const std::string_view> key)
        {
            const Point a = layout.OnPaper(start), b = layout.OnPaper(end);
            Point bubble;
            if (std::abs(a.x - b.x) < 1e-6)
            {
                const bool top = layout.match != MatchSide::Up;
                bubble = {a.x, top ? layout.box.min.y - 7.2 : layout.box.max.y + 7.2};
                const double from = top ? bubble.y + 3.4 + .4 : bubble.y - 3.4 - .4;
                const double to = top ? layout.box.max.y + 3. : layout.box.min.y - 3.;
                raster.DashLine({a.x, from}, {a.x, to}, .25, pattern, Black);
            }
            else
            {
                const bool left = layout.match != MatchSide::Left;
                bubble = {left ? layout.box.min.x - 7.2 : layout.box.max.x + 7.2, a.y};
                const double from = left ? bubble.x + 3.4 + .4 : bubble.x - 3.4 - .4;
                const double to = left ? layout.box.max.x + 3. : layout.box.min.x - 3.;
                raster.DashLine({from, a.y}, {to, a.y}, .25, pattern, Black);
            }
            raster.Circle(bubble, 3.4, .35, Black);
            detail::DrawWords(raster, atlas, "bub", key, 0., bubble + Point{0, 1.5}, detail::Align::Centre);
        };
        const double x0 = plan.window.x * CellMetres, x1 = (plan.window.x + plan.window.w) * CellMetres;
        const double y0 = plan.window.y * CellMetres, y1 = (plan.window.y + plan.window.h) * CellMetres;
        for (int gx = static_cast<int>(std::ceil(x0 / 6.)); gx * 6. <= x1 + 1e-6; ++gx)
        {
            const std::array key{letters.substr(number(gx, static_cast<int>(letters.size())), 1)};
            draw({gx * 6., y0}, {gx * 6., y1}, key);
        }
        for (int gy = static_cast<int>(std::ceil(y0 / 6.)); gy * 6. <= y1 + 1e-6; ++gy)
            draw({x0, gy * 6.}, {x1, gy * 6.}, detail::NumberKeys({}, number(gy, 99) + 1));
    }

    inline void DrawStair(Raster& raster, const Plan& plan, const Layout& layout, const Atlas& atlas, Marks& marks)
    {
        if (plan.goal != Goal::Exit || !plan.Contains(plan.exit)) return;
        const int cells = plan.exitStair ? 2 : 1;
        const std::array corners{layout.OnPaper({plan.exit.x * CellMetres, plan.exit.y * CellMetres}),
            layout.OnPaper({plan.exit.x * CellMetres + CellMetres, (plan.exit.y + cells) * CellMetres})};
        Rect clip = Bounds(corners);
        clip.min = {std::max(clip.min.x, layout.box.min.x), std::max(clip.min.y, layout.box.min.y)};
        clip.max = {std::min(clip.max.x, layout.box.max.x), std::min(clip.max.y, layout.box.max.y)};
        raster.RectFill(Expand(clip, -WallWidth * .5), Paper);
        marks.glowRects.push_back(clip);
        marks.keepouts.push_back(clip);

        const Point north = layout.Direction({0, 1});
        Rect inner = Expand(clip, -2.);
        if (north.y > .5) { inner.min.y = clip.min.y + 2.6; inner.max.y = clip.max.y - 1.6; }
        else if (north.y < -.5) { inner.min.y = clip.min.y + 1.6; inner.max.y = clip.max.y - 2.6; }
        else if (north.x > .5) { inner.min.x = clip.min.x + 2.6; inner.max.x = clip.max.x - 1.6; }
        else { inner.min.x = clip.min.x + 1.6; inner.max.x = clip.max.x - 2.6; }
        raster.Outline(inner, .6, Black);

        const bool vertical = std::abs(north.y) > .5;
        const double length = vertical ? inner.max.y - inner.min.y : inner.max.x - inner.min.x;
        const int treadCount = std::max(4, RoundEven(length / 1.9));
        for (int i = 1; i < treadCount; ++i)
        {
            const double t = double(i) / treadCount;
            if (vertical)
            {
                const double y = inner.min.y + length * t;
                raster.RectFill({{inner.min.x, y - .175}, {inner.max.x, y + .175}}, Black);
            }
            else
            {
                const double x = inner.min.x + length * t;
                raster.RectFill({{x - .175, inner.min.y}, {x + .175, inner.max.y}}, Black);
            }
        }
        const Point centre = (inner.min + inner.max) * .5;
        Point start, end;
        if (vertical)
        {
            const auto* dn = atlas.FindWord("DN", "dn");
            const double dnWidth = dn ? dn->advance : 4.5;
            const double shift = std::max(0., (centre.x + 1.2 + dnWidth) - (inner.max.x - 1.4));
            start = {centre.x - shift, north.y > 0. ? inner.min.y : inner.max.y};
            end = {start.x, north.y > 0. ? inner.max.y : inner.min.y};
        }
        else
        {
            start = {north.x > 0. ? inner.min.x : inner.max.x, centre.y + 1.};
            end = {north.x > 0. ? inner.max.x : inner.min.x, start.y};
        }
        raster.AxisStroke(start + north * 2.2, end - north * 4.6, .8, Black);
        raster.Circle(start + north * 2.2, .9, 0., Black);
        raster.Arrow(end - north * 1.2, north, 3.6, 2., Black);
        const auto label = start + (end - start) * .42;
        constexpr std::array<std::string_view, 1> dn{"DN"};
        if (vertical) detail::DrawWords(raster, atlas, "dn", dn, 0., label + Point{1.2, 1.4}, detail::Align::Left);
        else detail::DrawWords(raster, atlas, "dn", dn, 0., label - Point{0, 1.4}, detail::Align::Centre);
    }

    inline void DrawReaderMark(Raster& raster, const Plan& plan, const Layout& layout, Marks& marks)
    {
        const Point wall{plan.reader.x * CellMetres + (layout.forward.x > 0 ? 3. : 0.),
            plan.reader.y * CellMetres + (layout.forward.y > 0 ? 3. : 0.)};
        const std::array endpoints{layout.OnPaper(wall),
            layout.OnPaper(wall + Point{layout.forward.x != 0 ? 0. : 3., layout.forward.y != 0 ? 0. : 3.})};
        marks.keepouts.push_back(Expand(Bounds(endpoints), 1.));
        raster.Circle(layout.reader, 3.4, 0., Red);
        raster.Circle(layout.reader, 5.3, .6, Red);
        marks.glowCircles.push_back({layout.reader, 5.3 + .6 * .5});
        marks.keepouts.push_back({{layout.reader.x - 5.3 - .4, layout.reader.y - 5.3 - .4},
            {layout.reader.x + 5.3 + .4, layout.reader.y + 5.3 + .4}});
    }

    class Occupancy
    {
    public:
        explicit Occupancy(std::span<const Rect> rectangles) : grid_(Width * Height), sums_((Width + 1) * (Height + 1))
        {
            for (const Rect rect : rectangles) Mark(rect);
            Update();
        }

        void Mark(Rect rect)
        {
            const int x0 = std::max(0, int(rect.min.x / CellSize)), x1 = std::min(Width - 1, int(rect.max.x / CellSize));
            const int y0 = std::max(0, int(rect.min.y / CellSize)), y1 = std::min(Height - 1, int(rect.max.y / CellSize));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) grid_[y * Width + x] = true;
        }

        void Update()
        {
            for (int y = 0; y < Height; ++y)
            {
                int row = 0;
                for (int x = 0; x < Width; ++x)
                {
                    row += grid_[y * Width + x] ? 1 : 0;
                    sums_[(y + 1) * Pitch + x + 1] = sums_[y * Pitch + x + 1] + row;
                }
            }
        }

        int Count(Rect rect) const
        {
            const int a = std::clamp(int(rect.min.x / CellSize), 0, Width);
            const int b = std::clamp(int(std::ceil(rect.max.x / CellSize)), 0, Width);
            const int c = std::clamp(int(rect.min.y / CellSize), 0, Height);
            const int e = std::clamp(int(std::ceil(rect.max.y / CellSize)), 0, Height);
            if (b <= a || e <= c) return 0;
            return sums_[e * Pitch + b] - sums_[c * Pitch + b] - sums_[e * Pitch + a] + sums_[c * Pitch + a];
        }

    private:
        static constexpr double CellSize = .5;
        static constexpr int Width = int(432. / CellSize) + 1, Height = int(279. / CellSize) + 1, Pitch = Width + 1;
        std::vector<std::uint8_t> grid_;
        std::vector<int> sums_;
    };

    inline void DrawLabels(Raster& raster, const Plan& plan, const Layout& layout, const Atlas& atlas, bool deskDrawn, Marks& marks)
    {
        const Occupancy structure(marks.structure);
        Occupancy keepouts(marks.keepouts);
        const auto place = [&](const AtlasWord& word, Point mark, double keepOut, Point preferred, Rgb ink, bool glow)
        {
            const Rect origin = Raster::WordBox(word, {});
            double bestScore = std::numeric_limits<double>::max();
            Point best = mark + preferred;
            for (double dy = -16.; dy <= 18.; dy += 1.)
                for (double dx = -word.advance - 20.; dx <= 20.; dx += 1.)
                {
                    const Point at = mark + Point{dx, dy};
                    const Rect cover{at + origin.min - Point{.4, .4}, at + origin.max + Point{.4, .4}};
                    if (cover.min.x < layout.box.min.x - .5 || cover.max.x > layout.box.max.x + .5 ||
                        cover.min.y < layout.box.min.y - .5 || cover.max.y > layout.box.max.y + .5) continue;
                    const Point near{std::max(cover.min.x, std::min(mark.x, cover.max.x)),
                        std::max(cover.min.y, std::min(mark.y, cover.max.y))};
                    const double gap = (near - mark).Length();
                    if (gap < keepOut || gap > keepOut + 10.) continue;
                    const int overlaps = 2 * structure.Count(cover) + 25 * keepouts.Count(cover);
                    const double pref = std::abs(dx - preferred.x) + std::abs(dy - preferred.y);
                    const double score = overlaps * 1. + (gap - keepOut) * 12. + pref * .3;
                    if (score < bestScore) { bestScore = score; best = at; }
                }

            raster.DrawWordHalo(atlas, word, best, .35);
            raster.DrawWord(atlas, word, best, ink);
            const Rect box = Raster::WordBox(word, best);
            keepouts.Mark(Expand(box, 3.));
            keepouts.Update();
            if (glow) marks.glowRects.push_back(Expand(box, -.3));
        };
        if (marks.exitDoor)
            if (const auto* word = atlas.FindWord("EXIT", "exit"))
            {
                const double radius = DoorWidth * layout.MillimetresPerMetre() * .5;
                const double normalsY = layout.Direction({0, -1}).y;
                place(*word, *marks.exitDoor, radius + .6, {radius + 2., normalsY < 0. ? -2.4 : 7.4}, Red, true);
            }
        if (deskDrawn)
            if (const auto* word = atlas.FindWord("SECURITY DESK", "desk"))
            {
                const Rect desk = DeskBounds(plan, layout);
                place(*word, (desk.min + desk.max) * .5, 0., {-word->advance * .5, (desk.max.y - desk.min.y) * .5 + 5.}, Black, false);
            }
        if (const auto* word = atlas.FindWord("YOU ARE HERE", "yah"))
            place(*word, layout.reader, 5.3 + .8, {7.5, 1.9}, Red, false);
    }

    inline void DrawMatchLine(Raster& raster, const Layout& layout, const Route& route, const Atlas& atlas)
    {
        if (layout.match == MatchSide::None || route.end != RouteEnd::MatchLine) return;
        constexpr std::array pattern{9., 2.5, 2., 2.5};
        const auto keys = detail::NumberKeys("MATCH LINE \u2014 SEE SHEET A-", layout.matchSheet);
        const Point tip = route.points.empty() ? layout.paperCentre : route.points.back();
        if (layout.match == MatchSide::Up || layout.match == MatchSide::Down)
        {
            const bool up = layout.match == MatchSide::Up;
            const double y = up ? layout.box.min.y - 3. : layout.box.max.y + 3.;
            raster.DashLine({layout.box.min.x - 3., y}, {layout.box.max.x + 3., y}, 1., pattern, Black);
            const double width = detail::WordsWidth(atlas, "ml", keys, .3);
            const double x = tip.x > layout.paperCentre.x ? layout.box.min.x : layout.box.max.x - width;
            detail::DrawWords(raster, atlas, "ml", keys, .3, {x, up ? y - 1.2 : y + 1.2 + 3.}, detail::Align::Left);
        }
        else
        {
            const bool left = layout.match == MatchSide::Left;
            const double x = left ? layout.box.min.x - 3. : layout.box.max.x + 3.;
            raster.DashLine({x, layout.box.min.y - 3.}, {x, layout.box.max.y + 3.}, 1., pattern, Black);
            const double width = detail::WordsWidth(atlas, "mlv", keys, .3);
            double y = tip.y < layout.paperCentre.y ? layout.box.max.y : layout.box.min.y + width;
            const double baseX = left ? x - 1.2 : x + 1.2 + 3.;
            for (auto key : keys)
                if (const auto* word = atlas.FindWord(key, "mlv"))
                {
                    raster.DrawWord(atlas, *word, {baseX, y}, Black);
                    y -= word->advance + .3;
                }
        }
    }

    inline void DrawNotes(Raster& raster, const Layout& layout, const Atlas& atlas)
    {
        constexpr std::array<std::string_view, 4> scaleNotes{
            "SCALE: 1/8\" = 1'-0\"", "SCALE: 3/32\" = 1'-0\"", "SCALE: 1/16\" = 1'-0\"", "SCALE: 1/32\" = 1'-0\""};
        constexpr Point at{306., 182.};
        const Point north = layout.Direction({0, 1});
        raster.Circle(at, 6., .35, Black);
        const std::array polygon{at + north * 6.,
            Point{at.x - 2. * north.x - 2.6 * -north.y, at.y - 2. * north.y - 2.6 * north.x}, at,
            Point{at.x - 2. * north.x + 2.6 * -north.y, at.y - 2. * north.y + 2.6 * north.x}};
        raster.Polygon(polygon, Black);
        constexpr std::array<std::string_view, 1> n{"N"}, warning{"THIS FLOOR MAY DIFFER FROM PLAN"};
        const double baseline = std::abs(north.y) > .5 ? at.y + 10.6 * north.y + 1.6 : at.y - 8.2;
        detail::DrawWords(raster, atlas, "north", n, 0., {at.x, baseline}, detail::Align::Centre);
        const std::array scale{scaleNotes[layout.scale]};
        detail::DrawWords(raster, atlas, "note", scale, .2, {318., 180.}, detail::Align::Left);
        detail::DrawWords(raster, atlas, "note", warning, .2, {318., 185.5}, detail::Align::Left);
    }

    inline Marks DrawArtwork(Raster& raster, const Plan& plan, const Atlas& atlas)
    {
        const auto layout = MakeLayout(plan);
        Marks marks;
        DrawTitle(raster, plan, layout, atlas);
        DrawGrid(raster, plan, layout, atlas);
        DrawEdges(raster, plan, layout, &atlas, &marks);
        const bool desk = DrawDesk(raster, plan, layout, atlas, &marks);
        DrawStair(raster, plan, layout, atlas, marks);
        const auto route = BuildRoute(plan, layout, desk);
        raster.DrawRoute(route, &marks);
        DrawReaderMark(raster, plan, layout, marks);
        DrawLabels(raster, plan, layout, atlas, desk, marks);
        DrawMatchLine(raster, layout, route, atlas);
        DrawLegend(raster, atlas, plan.stationFloor);
        DrawNotes(raster, layout, atlas);
        DrawAlarm(raster, atlas, plan.stationFloor);
        return marks;
    }
}
