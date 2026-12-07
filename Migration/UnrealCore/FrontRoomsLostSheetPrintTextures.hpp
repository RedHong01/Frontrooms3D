#pragma once

#include "FrontRoomsLostSheetPrintArtwork.hpp"

namespace frontrooms::migration::lost_sheet_print
{
    struct TextureChain
    {
        int width = 0, height = 0;
        std::vector<std::size_t> offsets;
        std::vector<std::uint8_t> rgba;
    };

    struct Textures
    {
        TextureChain print;
        TextureChain glow;
    };

    namespace detail
    {
        inline double Luminance(double r, double g, double b) { return .2126 * r + .7152 * g + .0722 * b; }

        inline int FloorTexel(double value) { return static_cast<int>(std::floor(value)); }
        inline int CeilTexel(double value) { return static_cast<int>(std::ceil(value)); }
        inline std::uint8_t ByteEven(double value) { return static_cast<std::uint8_t>(RoundEven(value)); }

        // Drawn top-down. Process only the original band containing the marks and EXIT label,
        // aligned to whole 2 x 2 groups, before either texture is flipped or filtered.
        inline void Underprint(Textures& textures, const Marks& marks, int divisor)
        {
            constexpr double halo = 1.5;
            const auto w = textures.print.width, h = textures.print.height;
            const auto gw = textures.glow.width, gh = textures.glow.height;
            const double sx = Raster::TexelsX / divisor, sy = Raster::TexelsY / divisor, oy = Raster::TopRows / divisor;
            const TexelRect bounds{
                std::max(0, FloorTexel(16. * sx)) & ~1,
                std::max(0, FloorTexel(oy + 41. * sy)) & ~1,
                std::min(w, (CeilTexel(296. * sx) + 1) & ~1),
                std::min(h, (CeilTexel(oy + 211. * sy) + 1) & ~1)
            };
            const auto pitch = bounds.right - bounds.left, rows = bounds.bottom - bounds.top;
            if (pitch <= 0 || rows <= 0) return;
            std::vector<std::uint8_t> coverage(std::size_t(pitch) * rows);
            const double foot = .5 * (1. / sx + 1. / sy);
            const auto stamp = [&](Rect box, auto sdf)
            {
                const int left = std::max(bounds.left, FloorTexel(box.min.x * sx));
                const int top = std::max(bounds.top, FloorTexel(oy + box.min.y * sy));
                const int right = std::min(bounds.right, CeilTexel(box.max.x * sx));
                const int bottom = std::min(bounds.bottom, CeilTexel(oy + box.max.y * sy));
                for (int y = top; y < bottom; ++y)
                {
                    const double py = ((y + .5) - oy) / sy;
                    for (int x = left; x < right; ++x)
                    {
                        const double px = (x + .5) / sx;
                        const double d = sdf({px, py});
                        const auto a = ByteEven(std::clamp((halo - d) / foot + .5, 0., 1.) * 255.);
                        auto& old = coverage[(y - bounds.top) * pitch + (x - bounds.left)];
                        old = std::max(old, a);
                    }
                }
            };
            for (const Rect rect : marks.glowRects)
                stamp(Expand(rect, halo), [&](Point p)
                {
                    const double dx = std::max(rect.min.x - p.x, p.x - rect.max.x);
                    const double dy = std::max(rect.min.y - p.y, p.y - rect.max.y);
                    const Point outside{std::max(dx, 0.), std::max(dy, 0.)};
                    return outside.Length() + std::min(std::max(dx, dy), 0.);
                });
            for (const auto circle : marks.glowCircles)
            {
                const auto c = circle.centre;
                const auto r = circle.radius;
                stamp({{c.x - r - halo, c.y - r - halo}, {c.x + r + halo, c.y + r + halo}},
                    [&](Point p) { return (p - c).Length() - r; });
            }
            for (const auto& triangle : marks.glowPolygons)
                stamp(Expand(Bounds(triangle), halo), [&](Point p)
                {
                    Point normal;
                    return PolygonDistance(triangle, p, normal);
                });

            constexpr double pr = 221. / 255., pg = 229. / 255., pb = 195. / 255.;
            constexpr double kr = pr / (Paper.r / 255.), kg = pg / (Paper.g / 255.), kb = pb / (Paper.b / 255.);
            const double lp = Luminance(pr, pg, pb);
            auto& paper = textures.print.rgba;
            std::vector<std::uint8_t> emission(coverage.size());
            for (int j = 0; j < rows; ++j)
                for (int i = 0; i < pitch; ++i)
                {
                    const int index = j * pitch + i;
                    const auto coverageByte = coverage[index];
                    if (coverageByte == 0) continue;
                    const double a = coverageByte / 255.;
                    const int o = ((bounds.top + j) * w + bounds.left + i) * 4;
                    const double r = paper[o] / 255. * (1. - a + a * kr);
                    const double g = paper[o + 1] / 255. * (1. - a + a * kg);
                    const double b = paper[o + 2] / 255. * (1. - a + a * kb);
                    paper[o] = ByteEven(r * 255.);
                    paper[o + 1] = ByteEven(g * 255.);
                    paper[o + 2] = ByteEven(b * 255.);
                    emission[index] = ByteEven(a * std::clamp((Luminance(r, g, b) / lp - .25) / .6, 0., 1.) * 255.);
                }

            auto& glow = textures.glow.rgba;
            glow.resize(std::size_t(gw) * gh * 4);
            for (std::size_t k = 3; k < glow.size(); k += 4) glow[k] = 255;
            for (int j = 0; j < rows; j += 2)
                for (int i = 0; i < pitch; i += 2)
                {
                    const int index = j * pitch + i;
                    const auto value = static_cast<std::uint8_t>(
                        (emission[index] + emission[index + 1] + emission[index + pitch] + emission[index + pitch + 1] + 2) >> 2);
                    const int gx = (bounds.left + i) / 2, gy = (bounds.top + j) / 2;
                    if (value == 0 || gx >= gw || gy >= gh) continue;
                    const int o = (gy * gw + gx) * 4;
                    glow[o] = value;
                    glow[o + 1] = value;
                    glow[o + 2] = value;
                }
        }

        struct ColourLuts
        {
            std::array<float, 256> toLinear{};
            std::array<std::uint8_t, 4096> toSrgb{};

            ColourLuts()
            {
                for (int i = 0; i < int(toLinear.size()); ++i)
                {
                    const double c = i / 255.;
                    toLinear[i] = static_cast<float>(c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4));
                }
                for (int i = 0; i < int(toSrgb.size()); ++i)
                {
                    const double l = i / 4095.;
                    const double s = l <= .0031308 ? l * 12.92 : 1.055 * std::pow(l, 1 / 2.4) - .055;
                    toSrgb[i] = static_cast<std::uint8_t>(std::clamp(RoundEven(s * 255.), 0, 255));
                }
            }
        };

        inline void FlipAndMakeMips(TextureChain& image, bool srgb)
        {
            int w = image.width, h = image.height;
            const int row = w * 4;
            auto& bytes = image.rgba;
            for (int top = 0, bottom = h - 1; top < bottom; ++top, --bottom)
            {
                auto first = bytes.begin() + top * row;
                std::swap_ranges(first, first + row, bytes.begin() + bottom * row);
            }

            std::size_t total = 0;
            for (int lw = w, lh = h;; lw = std::max(1, lw / 2), lh = std::max(1, lh / 2))
            {
                image.offsets.push_back(total);
                total += std::size_t(lw) * lh * 4;
                if (lw == 1 && lh == 1) break;
            }
            bytes.resize(total);
            static const ColourLuts luts;
            for (std::size_t i = 1; i < image.offsets.size(); ++i)
            {
                const int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
                const std::size_t src = image.offsets[i - 1], dst = image.offsets[i];
                for (int y = 0; y < nh; ++y)
                    for (int x = 0; x < nw; ++x)
                    {
                        const int x0 = std::min(w - 1, x * 2), x1 = std::min(w - 1, x * 2 + 1);
                        const int y0 = std::min(h - 1, y * 2), y1 = std::min(h - 1, y * 2 + 1);
                        const auto a = src + (y0 * w + x0) * 4, b = src + (y0 * w + x1) * 4;
                        const auto c = src + (y1 * w + x0) * 4, d = src + (y1 * w + x1) * 4;
                        const auto at = dst + (y * nw + x) * 4;
                        if (srgb)
                        {
                            for (int ch = 0; ch < 3; ++ch)
                            {
                                const float linear = (luts.toLinear[bytes[a + ch]] + luts.toLinear[bytes[b + ch]] +
                                    luts.toLinear[bytes[c + ch]] + luts.toLinear[bytes[d + ch]]) * .25f;
                                bytes[at + ch] = luts.toSrgb[static_cast<int>(linear * 4095.f + .5f)];
                            }
                        }
                        else
                        {
                            const auto value = static_cast<std::uint8_t>((bytes[a] + bytes[b] + bytes[c] + bytes[d] + 2) >> 2);
                            bytes[at] = value;
                            bytes[at + 1] = value;
                            bytes[at + 2] = value;
                        }
                        bytes[at + 3] = 255;
                    }
                w = nw;
                h = nh;
            }
        }
    }

    // The paper is sRGB; its glow mask is linear. Each returned mip is in
    // the source uploader's bottom-up order; callers adapt orientation once.
    inline Textures FinishTextures(Raster&& raster, const Marks& marks)
    {
        Textures textures;
        textures.print.width = raster.Width();
        textures.print.height = raster.Height();
        textures.glow.width = std::max(1, raster.Width() / 2);
        textures.glow.height = std::max(1, raster.Height() / 2);
        const int divisor = raster.Divisor();
        textures.print.rgba = std::move(raster).TakePixels();
        detail::Underprint(textures, marks, divisor);
        detail::FlipAndMakeMips(textures.print, true);
        detail::FlipAndMakeMips(textures.glow, false);
        return textures;
    }
}
