#pragma once

#include "FrontRoomsLostSheetPrintTextures.hpp"

namespace frontrooms::migration::lost_sheet_print
{
    struct Bc1Chain
    {
        int width = 0, height = 0;
        std::vector<std::size_t> offsets;
        std::vector<std::uint8_t> blocks;
    };

    namespace bc1
    {
        inline int Expand(int value, int maximum)
        {
            return maximum == 31 ? (value << 3) | (value >> 2) : (value << 2) | (value >> 4);
        }

        struct SolidColours
        {
            std::array<std::uint8_t, 512> five{}, six{};

            static void Fill(std::span<std::uint8_t> table, int limit)
            {
                for (int sample = 0; sample < 256; ++sample)
                {
                    int best = std::numeric_limits<int>::max();
                    for (int a = 0; a <= limit; ++a)
                        for (int b = 0; b <= limit; ++b)
                        {
                            const int value = (2 * Expand(a, limit) + Expand(b, limit)) / 3;
                            const int loss = std::abs(value - sample) * 100 + std::abs(a - b);
                            if (loss >= best) continue;
                            best = loss;
                            table[sample * 2] = static_cast<std::uint8_t>(a);
                            table[sample * 2 + 1] = static_cast<std::uint8_t>(b);
                        }
                }
            }

            SolidColours()
            {
                Fill(five, 31);
                Fill(six, 63);
            }
        };

        struct Block
        {
            int first = 0, second = 0;
            std::uint32_t selectors = 0;
        };

        using Colours = std::array<Rgb, 16>;

        inline std::array<Rgb, 4> Palette(int first, int second)
        {
            const auto expand = [](int v)
            {
                return Rgb{Expand((v >> 11) & 31, 31), Expand((v >> 5) & 63, 63), Expand(v & 31, 31)};
            };
            const auto a = expand(first), b = expand(second);
            return {a, b, Rgb{(2 * a.r + b.r) / 3, (2 * a.g + b.g) / 3, (2 * a.b + b.b) / 3},
                Rgb{(a.r + 2 * b.r) / 3, (a.g + 2 * b.g) / 3, (a.b + 2 * b.b) / 3}};
        }

        inline int Error(Rgb pixel, Rgb target)
        {
            const int r = pixel.r - target.r, g = pixel.g - target.g, b = pixel.b - target.b;
            return r * r + g * g + b * b;
        }

        inline int Error(const Colours& pixels, Block block)
        {
            const auto palette = Palette(block.first, block.second);
            int error = 0;
            for (std::size_t i = 0; i < pixels.size(); ++i)
                error += Error(pixels[i], palette[(block.selectors >> (2 * i)) & 3]);
            return error;
        }

        inline Block Fit(const Colours& pixels, double r0, double g0, double b0, double r1, double g1, double b1)
        {
            const auto pick = [](double v, int maximum) { return std::clamp(RoundEven(v * maximum / 255.0), 0, maximum); };
            Block block{(pick(r0, 31) << 11) | (pick(g0, 63) << 5) | pick(b0, 31),
                (pick(r1, 31) << 11) | (pick(g1, 63) << 5) | pick(b1, 31)};
            if (block.first < block.second) std::swap(block.first, block.second);
            if (block.first == block.second)
            {
                if (block.second > 0) --block.second;
                else ++block.first;
            }
            const auto palette = Palette(block.first, block.second);
            for (std::size_t i = 0; i < pixels.size(); ++i)
            {
                std::uint32_t best = 0;
                int error = std::numeric_limits<int>::max();
                for (std::uint32_t k = 0; k < palette.size(); ++k)
                {
                    const int next = Error(pixels[i], palette[k]);
                    if (next < error) { error = next; best = k; }
                }
                block.selectors |= best << (2 * i);
            }
            return block;
        }

        inline Block Encode(const Colours& pixels)
        {
            const auto first = pixels.front();
            const bool flat = std::all_of(pixels.begin() + 1, pixels.end(), [&](Rgb pixel)
            {
                return pixel.r == first.r && pixel.g == first.g && pixel.b == first.b;
            });
            if (flat)
            {
                static const SolidColours table;
                int a = (table.five[first.r * 2] << 11) | (table.six[first.g * 2] << 5) | table.five[first.b * 2];
                int b = (table.five[first.r * 2 + 1] << 11) | (table.six[first.g * 2 + 1] << 5) | table.five[first.b * 2 + 1];
                if (a == b) return {a, b, 0};
                if (a > b) return {a, b, 0xaaaaaaaau};
                return {b, a, 0xffffffffu};
            }

            double mr = 0., mg = 0., mb = 0.;
            for (const auto pixel : pixels) { mr += pixel.r; mg += pixel.g; mb += pixel.b; }
            mr /= 16.;
            mg /= 16.;
            mb /= 16.;
            double rr = 0., rg = 0., rb = 0., gg = 0., gb = 0., bb = 0.;
            for (const auto pixel : pixels)
            {
                const double r = pixel.r - mr, g = pixel.g - mg, b = pixel.b - mb;
                rr += r * r; rg += r * g; rb += r * b; gg += g * g; gb += g * b; bb += b * b;
            }
            double vr = 1., vg = 1., vb = 1.;
            for (int it = 0; it < 8; ++it)
            {
                const double nr = rr * vr + rg * vg + rb * vb;
                const double ng = rg * vr + gg * vg + gb * vb;
                const double nb = rb * vr + gb * vg + bb * vb;
                const double l = std::max(std::abs(nr), std::max(std::abs(ng), std::abs(nb)));
                if (l < 1e-9) break;
                vr = nr / l; vg = ng / l; vb = nb / l;
            }
            double lo = std::numeric_limits<double>::max(), hi = std::numeric_limits<double>::lowest();
            for (const auto pixel : pixels)
            {
                const double t = (pixel.r - mr) * vr + (pixel.g - mg) * vg + (pixel.b - mb) * vb;
                lo = std::min(lo, t);
                hi = std::max(hi, t);
            }
            double vv = vr * vr + vg * vg + vb * vb;
            if (vv < 1e-12) vv = 1.;
            const Block initial = Fit(pixels, mr + vr * hi / vv, mg + vg * hi / vv, mb + vb * hi / vv,
                mr + vr * lo / vv, mg + vg * lo / vv, mb + vb * lo / vv);

            double a2 = 0., b2 = 0., ab = 0., ar = 0., ag = 0., az = 0., br = 0., bg = 0., bz = 0.;
            constexpr std::array alphaBySelector{1., 0., 2. / 3., 1. / 3.};
            for (std::size_t i = 0; i < pixels.size(); ++i)
            {
                const double alpha = alphaBySelector[(initial.selectors >> (2 * i)) & 3];
                const double beta = 1. - alpha;
                const auto p = pixels[i];
                a2 += alpha * alpha; b2 += beta * beta; ab += alpha * beta;
                ar += alpha * p.r; ag += alpha * p.g; az += alpha * p.b;
                br += beta * p.r; bg += beta * p.g; bz += beta * p.b;
            }
            const double den = a2 * b2 - ab * ab;
            if (std::abs(den) <= 1e-9) return initial;
            const double f = 1. / den;
            const Block next = Fit(pixels, (ar * b2 - br * ab) * f, (ag * b2 - bg * ab) * f, (az * b2 - bz * ab) * f,
                (br * a2 - ar * ab) * f, (bg * a2 - ag * ab) * f, (bz * a2 - az * ab) * f);
            return Error(pixels, next) < Error(pixels, initial) ? next : initial;
        }

        inline void Write(std::uint8_t* image, Block block)
        {
            image[0] = static_cast<std::uint8_t>(block.first & 255);
            image[1] = static_cast<std::uint8_t>(block.first >> 8);
            image[2] = static_cast<std::uint8_t>(block.second & 255);
            image[3] = static_cast<std::uint8_t>(block.second >> 8);
            for (int i = 0; i < 4; ++i)
                image[4 + i] = static_cast<std::uint8_t>((block.selectors >> (8 * i)) & 255u);
        }
    }

    // Native equivalent of the project’s FrontRoomsBc1 for the desktop print.
    // The transfer function belongs to the texture metadata, not the blocks.
    inline Bc1Chain EncodeBc1(const TextureChain& image)
    {
        Bc1Chain out;
        out.width = image.width;
        out.height = image.height;
        int w = image.width, h = image.height;
        for (const auto src : image.offsets)
        {
            const int bw = std::max(1, (w + 3) / 4), bh = std::max(1, (h + 3) / 4);
            const auto first = out.blocks.size();
            out.offsets.push_back(first);
            out.blocks.resize(first + std::size_t(bw) * bh * 8);
            for (int by = 0; by < bh; ++by)
                for (int bx = 0; bx < bw; ++bx)
                {
                    bc1::Colours block;
                    for (int j = 0; j < 4; ++j)
                        for (int i = 0; i < 4; ++i)
                        {
                            const int x = std::min(w - 1, bx * 4 + i), y = std::min(h - 1, by * 4 + j);
                            const auto at = src + (y * w + x) * 4;
                            block[j * 4 + i] = {image.rgba[at], image.rgba[at + 1], image.rgba[at + 2]};
                        }
                    bc1::Write(out.blocks.data() + first + (by * bw + bx) * 8, bc1::Encode(block));
                }
            w = std::max(1, w / 2);
            h = std::max(1, h / 2);
        }
        return out;
    }
}
