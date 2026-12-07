#pragma once

#include "FrontRoomsLostSheetPrintGeometry.hpp"

#include <limits>
#include <numbers>
#include <optional>
#include <utility>
#include <string_view>

namespace frontrooms::migration::lost_sheet_print
{
    struct Rgb
    {
        int r, g, b;
    };

    constexpr Rgb Paper{244, 241, 232};
    constexpr Rgb Black{23, 23, 23};
    constexpr Rgb Red{199, 15, 46};

    struct TexelRect
    {
        int left, top, right, bottom;
    };

    struct AtlasBand
    {
        std::string_view block;
        Rgb ink = Black;
        int x = 0, y = 0, width = 0, height = 0;
        int tx = 0, ty = 0;
    };

    struct AtlasWord
    {
        std::string_view key, style;
        AtlasBand pixels;
        Point origin;
        double advance = 0.;
    };

    struct Atlas
    {
        int wordsWidth = 0, swatchWidth = 0;
        std::span<const std::uint8_t> words, swatches;
        std::span<const AtlasBand> bands, swatchBands;
        std::span<const AtlasWord> letters;

        const AtlasWord* FindWord(std::string_view key, std::string_view style) const
        {
            for (const auto& word : letters)
                if (word.key == key && word.style == style) return &word;
            return nullptr;
        }
    };

    struct GlowCircle { Point centre; double radius; };

    struct Marks
    {
        std::vector<Rect> structure, keepouts, glowRects;
        std::vector<GlowCircle> glowCircles;
        std::vector<std::array<Point, 3>> glowPolygons;
        std::optional<Point> exitDoor;
    };

    inline double PolygonDistance(std::span<const Point> points, Point p, Point& normal)
    {
        double closest = std::numeric_limits<double>::max();
        normal = {1., 0.};
        bool inside = false;
        for (std::size_t i = 0, j = points.size() - 1; i < points.size(); j = i++)
        {
            const Point a = points[j], b = points[i], edge = b - a, q = p - a;
            const double t = std::clamp(q.Dot(edge) / edge.Dot(edge), 0., 1.);
            const Point residual = q - edge * t;
            const double squared = residual.Dot(residual);
            if (squared < closest)
            {
                closest = squared;
                const double distance = std::sqrt(squared);
                if (distance > 1e-12) normal = {residual.x / distance, residual.y / distance};
            }
            if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) * edge.x / edge.y)
                inside = !inside;
        }
        const double distance = std::sqrt(closest);
        return inside ? -distance : distance;
    }

    class Raster
    {
    public:
        static constexpr double TexelsX = 4096.0 / 432.;
        static constexpr double TexelsY = 2048.0 * 6. / 1676.;
        static constexpr double TopRows = 2048.0 / 1676.;

        explicit Raster(int tier)
            : divisor_(1 << std::clamp(tier, 0, 2)), width_(4096 / divisor_), height_(2048 / divisor_),
              sx_(TexelsX / divisor_), sy_(TexelsY / divisor_), oy_(TopRows / divisor_),
              pixels_(std::size_t(width_) * height_ * 4)
        {
            for (std::size_t i = 0; i < pixels_.size(); i += 4)
            {
                pixels_[i] = static_cast<std::uint8_t>(Paper.r);
                pixels_[i + 1] = static_cast<std::uint8_t>(Paper.g);
                pixels_[i + 2] = static_cast<std::uint8_t>(Paper.b);
                pixels_[i + 3] = 255;
            }
        }

        std::span<const std::uint8_t> Pixels() const { return pixels_; }
        std::vector<std::uint8_t> TakePixels() && { return std::move(pixels_); }
        int Width() const { return width_; }
        int Height() const { return height_; }
        int Divisor() const { return divisor_; }

        void RectFill(Rect rect, Rgb ink)
        {
            CoverRect(rect, {0, 0, width_, height_}, [&](int x, int y, double amount) { Blend(x, y, ink, amount); });
        }

        void AxisStroke(Point a, Point b, double width, Rgb ink)
        {
            const double half = width * .5;
            if (std::abs(a.x - b.x) < 1e-9)
                RectFill({{a.x - half, std::min(a.y, b.y)}, {a.x + half, std::max(a.y, b.y)}}, ink);
            else
                RectFill({{std::min(a.x, b.x), a.y - half}, {std::max(a.x, b.x), a.y + half}}, ink);
        }

        void Outline(Rect rect, double width, Rgb ink)
        {
            const double half = width * .5;
            const auto [a, b] = rect;
            RectFill({{a.x - half, a.y - half}, {b.x + half, a.y + half}}, ink);
            RectFill({{a.x - half, b.y - half}, {b.x + half, b.y + half}}, ink);
            RectFill({{a.x - half, a.y + half}, {a.x + half, b.y - half}}, ink);
            RectFill({{b.x - half, a.y + half}, {b.x + half, b.y - half}}, ink);
        }

        void DashLine(Point a, Point b, double width, std::span<const double> pattern, Rgb ink)
        {
            const double length = std::abs(b.x - a.x) + std::abs(b.y - a.y);
            const Point step = Sign(b - a);
            double t = 0.;
            for (std::size_t i = 0; t < length; ++i)
            {
                const double dash = pattern[i % pattern.size()];
                const double segment = std::min(dash, length - t);
                if (i % 2 == 0) AxisStroke(a + step * t, a + step * (t + segment), width, ink);
                t += dash;
            }
        }

        void Circle(Point centre, double rad, double outline, Rgb ink)
        {
            const double span = rad + outline + 1.;
            const TexelRect box = Texels({centre - Point{span, span}, centre + Point{span, span}});
            for (int y = box.top; y < box.bottom; ++y)
            {
                const double py = ((y + .5) - oy_) / sy_;
                for (int x = box.left; x < box.right; ++x)
                {
                    const Point delta{(x + .5) / sx_ - centre.x, py - centre.y};
                    const double distance = delta.Length();
                    const double foot = distance > 1e-9 ? Footprint({delta.x / distance, delta.y / distance}) : 1. / sx_;
                    const double coverage = outline > 0. ? Band(distance - rad, outline, foot) : Clamp01(.5 - (distance - rad) / foot);
                    Blend(x, y, ink, coverage);
                }
            }
        }

        void Arrow(Point tip, Point direction, double length, double half, Rgb ink)
        {
            const double n = direction.Length();
            const Point u{direction.x / n, direction.y / n};
            const Point p{u.y * half, u.x * half};
            const std::array vertices{tip, Point{tip.x - u.x * length - p.x, tip.y - u.y * length + p.y},
                Point{tip.x - u.x * length + p.x, tip.y - u.y * length - p.y}};
            Polygon(vertices, ink);
        }

        // Footprint-filtered quarter arc with the same butt-cap half-planes as ArcBetween.
        void Arc(Point centre, double radius, double openAngle, double closedAngle, double width, Rgb ink)
        {
            constexpr double pi = std::numbers::pi_v<double>;
            double sweep = closedAngle - openAngle;
            while (sweep > 180.) sweep -= 360.;
            while (sweep < -180.) sweep += 360.;
            const double start = sweep >= 0. ? openAngle : openAngle + sweep;
            const double s0 = start * pi / 180., s1 = (start + std::abs(sweep)) * pi / 180.;
            const Point n0{std::cos(s0 - pi / 2.), std::sin(s0 - pi / 2.)};
            const Point n1{std::cos(s1 + pi / 2.), std::sin(s1 + pi / 2.)};
            const double radiusWithPadding = radius + width + 1.;
            const Point extent{radiusWithPadding, radiusWithPadding};
            const TexelRect box = Texels({centre - extent, centre + extent});
            for (int y = box.top; y < box.bottom; ++y)
            {
                const double py = ((y + .5) - oy_) / sy_;
                for (int x = box.left; x < box.right; ++x)
                {
                    const Point sample{(x + .5) / sx_ - centre.x, py - centre.y};
                    const double distance = sample.Length();
                    if (distance < 1e-9) continue;
                    const double foot = Footprint({sample.x / distance, sample.y / distance});
                    double alpha = Band(distance - radius, width, foot);
                    if (alpha <= 0.) continue;
                    alpha *= Clamp01(.5 - sample.Dot(n0) / Footprint(n0)) * Clamp01(.5 - sample.Dot(n1) / Footprint(n1));
                    Blend(x, y, ink, alpha);
                }
            }
        }

        void Polygon(std::span<const Point> points, Rgb ink)
        {
            Rect bounds = Bounds(points);
            bounds.min = bounds.min - Point{.5, .5};
            bounds.max = bounds.max + Point{.5, .5};
            const TexelRect box = Texels(bounds);
            for (int y = box.top; y < box.bottom; ++y)
            {
                const double py = ((y + .5) - oy_) / sy_;
                for (int x = box.left; x < box.right; ++x)
                {
                    const Point p{(x + .5) / sx_, py};
                    Point normal;
                    const double distance = PolygonDistance(points, p, normal);
                    Blend(x, y, ink, Clamp01(.5 - distance / Footprint(normal)));
                }
            }
        }

        void DrawRoute(const Route& route, Marks* marks = nullptr)
        {
            if (route.points.size() < 2) return;
            const RouteInk ink = DashRoute(route);
            const TexelRect box = Texels(ink.bounds);
            const int pitch = std::max(0, box.right - box.left), rows = std::max(0, box.bottom - box.top);
            std::vector<float> coverage(std::size_t(pitch) * rows);
            for (const Rect& dash : ink.dashes)
            {
                CoverRect(dash, box, [&](int x, int y, double value)
                {
                    float& current = coverage[(y - box.top) * pitch + (x - box.left)];
                    current = std::max(current, static_cast<float>(value));
                });
            }
            for (int y = 0; y < rows; ++y)
                for (int x = 0; x < pitch; ++x)
                    Blend(box.left + x, box.top + y, Red, coverage[y * pitch + x]);
            Polygon(ink.arrow, Red);
            if (marks)
            {
                marks->glowRects.insert(marks->glowRects.end(), ink.dashes.begin(), ink.dashes.end());
                marks->keepouts.insert(marks->keepouts.end(), ink.labelKeepouts.begin(), ink.labelKeepouts.end());
                marks->glowPolygons.push_back(ink.arrow);
                const Point tip = route.points.back();
                marks->keepouts.push_back({{tip.x - PointerHalfWidth - PointerLength, tip.y - PointerHalfWidth - PointerLength},
                    {tip.x + PointerHalfWidth + PointerLength, tip.y + PointerHalfWidth + PointerLength}});
            }
        }

        void DrawBand(const Atlas& atlas, const AtlasBand& band)
        {
            VisitBand(band, [&](int x, int y, int firstX, int firstY)
            {
                int coverage = 0;
                for (int dy = 0; dy < divisor_; ++dy)
                    for (int dx = 0; dx < divisor_; ++dx)
                    {
                        const int i = firstX + dx, j = firstY + dy;
                        if (i >= 0 && i < band.width && j >= 0 && j < band.height)
                            coverage += atlas.words[(band.y + j) * atlas.wordsWidth + band.x + i];
                    }
                Blend(x, y, band.ink, coverage / (divisor_ * divisor_ * 255.));
            });
        }

        void DrawBandAt(const Atlas& atlas, AtlasBand band, Point position)
        {
            band.tx += RoundEven(position.x * TexelsX);
            band.ty += RoundEven(position.y * TexelsY);
            DrawBand(atlas, band);
        }

        static AtlasBand WordBand(const AtlasWord& word, Point at, Rgb ink)
        {
            auto band = word.pixels;
            band.tx = RoundEven(at.x * TexelsX - word.origin.x);
            band.ty = RoundEven(TopRows + at.y * TexelsY - word.origin.y);
            band.ink = ink;
            return band;
        }

        static Rect WordBox(const AtlasWord& word, Point at)
        {
            const auto band = WordBand(word, at, Black);
            return {{(band.tx + 3) / TexelsX, (band.ty + 3 - TopRows) / TexelsY},
                {(band.tx + band.width - 3) / TexelsX, (band.ty + band.height - 3 - TopRows) / TexelsY}};
        }

        void DrawWord(const Atlas& atlas, const AtlasWord& word, Point at, Rgb ink)
        {
            DrawBand(atlas, WordBand(word, at, ink));
        }

        void DrawWordHalo(const Atlas& atlas, const AtlasWord& word, Point at, double radius)
        {
            const auto band = WordBand(word, at, Black);
            const int rx = static_cast<int>(std::ceil(radius * TexelsX));
            const int ry = static_cast<int>(std::ceil(radius * TexelsY));
            const int width = band.width + 2 * rx;
            const int height = band.height + 2 * ry;
            std::vector<std::uint8_t> coverage(std::size_t(width) * height);
            for (int y = -ry; y <= ry; ++y)
                for (int x = -rx; x <= rx; ++x)
                {
                    const double dx = x / (radius * TexelsX), dy = y / (radius * TexelsY);
                    if (dx * dx + dy * dy > 1.) continue;
                    for (int j = 0; j < band.height; ++j)
                        for (int i = 0; i < band.width; ++i)
                        {
                            auto& destination = coverage[(j + ry + y) * width + rx + x + i];
                            destination = std::max(destination, atlas.words[(band.y + j) * atlas.wordsWidth + band.x + i]);
                        }
                }
            Atlas mask;
            mask.wordsWidth = width;
            mask.words = coverage;
            DrawBand(mask, {{}, Paper, 0, 0, width, height, band.tx - rx, band.ty - ry});
        }

        void DrawSwatch(const Atlas& atlas, const AtlasBand& band)
        {
            VisitBand(band, [&](int x, int y, int firstX, int firstY)
            {
                double r = 0., g = 0., b = 0., alpha = 0.;
                for (int dy = 0; dy < divisor_; ++dy)
                    for (int dx = 0; dx < divisor_; ++dx)
                    {
                        const int i = firstX + dx, j = firstY + dy;
                        if (i < 0 || i >= band.width || j < 0 || j >= band.height) continue;
                        const int p = ((band.y + j) * atlas.swatchWidth + band.x + i) * 4;
                        const double a = atlas.swatches[p + 3] / 255.;
                        r += atlas.swatches[p] * a;
                        g += atlas.swatches[p + 1] * a;
                        b += atlas.swatches[p + 2] * a;
                        alpha += a;
                    }
                if (alpha > 0.)
                    Blend(x, y, {RoundEven(r / alpha), RoundEven(g / alpha), RoundEven(b / alpha)}, alpha / (divisor_ * divisor_));
            });
        }

    private:
        static double Clamp01(double v) { return std::clamp(v, 0., 1.); }

        static double Band(double offset, double width, double footprint)
        {
            const double low = std::max(offset - width * .5, -footprint * .5);
            const double high = std::min(offset + width * .5, footprint * .5);
            return high > low ? (high - low) / footprint : 0.;
        }

        double Footprint(Point normal) const { return std::abs(normal.x) / sx_ + std::abs(normal.y) / sy_; }

        TexelRect Texels(Rect rect) const
        {
            return {std::max(0, int(std::floor(rect.min.x * sx_))), std::max(0, int(std::floor(oy_ + rect.min.y * sy_))),
                std::min(width_, int(std::ceil(rect.max.x * sx_))), std::min(height_, int(std::ceil(oy_ + rect.max.y * sy_)))};
        }

        void Blend(int x, int y, Rgb ink, double amount)
        {
            if (amount <= 0.) return;
            if (amount > 1.) amount = 1.;
            const auto channel = [amount](int base, int target)
            {
                return static_cast<std::uint8_t>(base + (target - base) * amount + (target >= base ? .5 : -.5));
            };
            const std::size_t i = (std::size_t(y) * width_ + x) * 4;
            pixels_[i] = channel(pixels_[i], ink.r);
            pixels_[i + 1] = channel(pixels_[i + 1], ink.g);
            pixels_[i + 2] = channel(pixels_[i + 2], ink.b);
        }

        template<typename Function>
        void CoverRect(Rect rect, TexelRect bounds, Function visit)
        {
            if (rect.max.x <= rect.min.x || rect.max.y <= rect.min.y) return;
            const double x0 = rect.min.x * sx_, x1 = rect.max.x * sx_;
            const double y0 = oy_ + rect.min.y * sy_, y1 = oy_ + rect.max.y * sy_;
            const int left = std::max(bounds.left, int(std::floor(x0))), right = std::min(bounds.right, int(std::ceil(x1)));
            const int top = std::max(bounds.top, int(std::floor(y0))), bottom = std::min(bounds.bottom, int(std::ceil(y1)));
            for (int y = top; y < bottom; ++y)
            {
                const double cy = std::min(y + 1., y1) - std::max(double(y), y0);
                if (cy <= 0.) continue;
                for (int x = left; x < right; ++x)
                {
                    const double cx = std::min(x + 1., x1) - std::max(double(x), x0);
                    if (cx > 0.) visit(x, y, cx * cy);
                }
            }
        }


        static int FloorDiv(int value, int divisor)
        {
            return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
        }

        template<typename Function>
        void VisitBand(const AtlasBand& band, Function visit)
        {
            const int left = std::max(0, FloorDiv(band.tx, divisor_));
            const int right = std::min(width_ - 1, FloorDiv(band.tx + band.width - 1, divisor_));
            const int top = std::max(0, FloorDiv(band.ty, divisor_));
            const int bottom = std::min(height_ - 1, FloorDiv(band.ty + band.height - 1, divisor_));
            for (int y = top; y <= bottom; ++y)
                for (int x = left; x <= right; ++x)
                    visit(x, y, x * divisor_ - band.tx, y * divisor_ - band.ty);
        }

        int divisor_, width_, height_;
        double sx_, sy_, oy_;
        std::vector<std::uint8_t> pixels_;
    };

    inline void WallPiece(Raster& raster, const Layout& layout, Point start, Point along, double from, double to,
        bool capStart, bool capEnd, Marks* marks = nullptr)
    {
        if (to - from < .02) return;
        const Point a = layout.OnPaper(start + along * from), b = layout.OnPaper(start + along * to);
        const double half = WallWidth * .5;
        const double extA = capStart ? half : 0., extB = capEnd ? half : 0.;
        Rect rect;
        if (std::abs(a.x - b.x) < 1e-6)
        {
            const double dir = b.y > a.y ? 1. : -1.;
            rect = {{a.x - half, std::min(a.y - dir * extA, b.y + dir * extB)},
                {a.x + half, std::max(a.y - dir * extA, b.y + dir * extB)}};
        }
        else
        {
            const double dir = b.x > a.x ? 1. : -1.;
            rect = {{std::min(a.x - dir * extA, b.x + dir * extB), a.y - half},
                {std::max(a.x - dir * extA, b.x + dir * extB), a.y + half}};
        }
        raster.RectFill(rect, Black);
        if (marks) marks->structure.push_back(rect);
    }

    inline void DrawEdge(Raster& raster, const Plan& plan, const Layout& layout, GridCoord a, GridCoord b, const Atlas* atlas, Marks* marks = nullptr)
    {
        const bool aShown = plan.Shown(a), bShown = plan.Shown(b);
        if (!aShown && !bShown) return;
        const bool east = b.x != a.x;
        const Side& side = aShown ? plan.At(a).sides[east ? 0 : 1] : plan.At(b).sides[east ? 2 : 3];
        const bool exit = plan.goal == Goal::Exit && !east && a.x == plan.exit.x && a.y == plan.exit.y - 1 && b == plan.exit;
        const Point start{(east ? b.x : a.x) * CellMetres, (east ? a.y : b.y) * CellMetres};
        const Point along = east ? Point{0, 1} : Point{1, 0};

        switch (exit ? EdgeKind::Door : side.kind)
        {
        case EdgeKind::Open:
            return;
        case EdgeKind::Wall:
            WallPiece(raster, layout, start, along, 0., CellMetres, true, true, marks);
            return;
        case EdgeKind::Arch:
        {
            const double width = side.span > .05f ? side.span : 1.4;
            const double centre = side.span > .05f ? side.centre : 1.5;
            WallPiece(raster, layout, start, along, 0., centre - width * .5, true, false, marks);
            WallPiece(raster, layout, start, along, centre + width * .5, CellMetres, false, true, marks);
            return;
        }
        case EdgeKind::Window:
        {
            const double left = 1.5 - WindowWidth * .5, right = 1.5 + WindowWidth * .5;
            WallPiece(raster, layout, start, along, 0., left, true, false, marks);
            WallPiece(raster, layout, start, along, right, CellMetres, false, true, marks);
            for (int i = -1; i <= 1; ++i)
            {
                const double off = i * (WallWidth * .5 - GlassWidth * .5);
                const double metres = off / layout.MillimetresPerMetre();
                const Point shift{along.y * metres, -along.x * metres};
                raster.AxisStroke(layout.OnPaper(start + along * left + shift),
                    layout.OnPaper(start + along * right + shift), GlassWidth, Black);
            }
            return;
        }
        case EdgeKind::Door:
        {
            const double left = 1.5 - DoorWidth * .5, right = 1.5 + DoorWidth * .5;
            WallPiece(raster, layout, start, along, 0., left, true, false, marks);
            WallPiece(raster, layout, start, along, right, CellMetres, false, true, marks);
            if (exit)
            {
                const Point at = layout.OnPaper(start + along * 1.5);
                const Point from = layout.OnPaper(start + along * left), to = layout.OnPaper(start + along * right);
                raster.AxisStroke(from, to, .9, Black);
                if (marks)
                {
                    marks->exitDoor = at;
                    const std::array extent{from, to};
                    marks->glowRects.push_back(Expand(Bounds(extent), .45));
                    marks->keepouts.push_back(Expand({at, at}, 3.));
                }
                if (plan.exitLocked && atlas)
                    for (const auto& band : atlas->bands)
                        if (band.block == "padlock") raster.DrawBandAt(*atlas, band, at);
                return;
            }
            const Door door = SwingDoor(layout, start, east, side.doorBits);
            raster.AxisStroke(door.hinge, door.openTip, LeafWidth, Black);
            const Point open = door.openTip - door.hinge, closed = door.closedTip - door.hinge;
            constexpr double pi = std::numbers::pi_v<double>;
            raster.Arc(door.hinge, DoorWidth * layout.MillimetresPerMetre(),
                std::atan2(open.y, open.x) * 180. / pi, std::atan2(closed.y, closed.x) * 180. / pi, ArcWidth, Black);
            if (marks)
            {
                const std::array extent{door.hinge, door.openTip, door.closedTip};
                marks->structure.push_back(Expand(Bounds(extent), .3));
            }
            return;
        }
        }
    }

    inline void DrawEdges(Raster& raster, const Plan& plan, const Layout& layout, const Atlas* atlas, Marks* marks = nullptr)
    {
        for (int j = -1; j < plan.window.h; ++j)
            for (int i = -1; i < plan.window.w; ++i)
            {
                const GridCoord cell{plan.window.x + i, plan.window.y + j};
                if (j >= 0) DrawEdge(raster, plan, layout, cell, {cell.x + 1, cell.y}, atlas, marks);
                if (i >= 0) DrawEdge(raster, plan, layout, cell, {cell.x, cell.y + 1}, atlas, marks);
            }
    }

    inline void DrawLegend(Raster& raster, const Atlas& atlas, bool stationFloor)
    {
        const auto legend = stationFloor ? "legend_full" : "legend_phase0";
        for (const auto& band : atlas.bands)
            if (band.block == legend) raster.DrawBand(atlas, band);
        for (const auto& swatch : atlas.swatchBands)
            if (swatch.block == legend) raster.DrawSwatch(atlas, swatch);
    }

    inline void DrawAlarm(Raster& raster, const Atlas& atlas, bool stationFloor)
    {
        const auto alarm = stationFloor ? "alarm_full" : "alarm_phase0";
        raster.RectFill({{20., 208.}, {288., 259.}}, Red);
        for (const auto& band : atlas.bands)
            if (band.block == alarm) raster.DrawBand(atlas, band);
    }

    inline void DrawLegendAndAlarm(Raster& raster, const Atlas& atlas, bool stationFloor)
    {
        DrawLegend(raster, atlas, stationFloor);
        DrawAlarm(raster, atlas, stationFloor);
    }

    inline bool DrawDesk(Raster& raster, const Plan& plan, const Layout& layout, const Atlas& atlas, Marks* marks = nullptr)
    {
        if (plan.goal != Goal::Station || !plan.Contains(plan.target)) return false;
        bool drawn = false;
        const Rect desk = DeskBounds(plan, layout);
        for (const auto& band : atlas.bands)
        {
            if (band.block != "station_icon") continue;
            raster.DrawBandAt(atlas, band, desk.min);
            drawn = true;
        }
        if (drawn && marks) marks->keepouts.push_back(desk);
        return drawn;
    }
}
