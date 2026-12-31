#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace frontrooms::migration::stair_exit_plate
{
    using Byte = std::uint8_t;
    using Rgba = std::array<Byte, 4>;

    struct Face
    {
        std::u16string name, chars;
        float trackingMm = 0;
        std::vector<float> advanceMm, inkMm, kernMm;
        std::vector<std::u16string> kernPairs;
    };
    struct Sprite
    {
        std::u16string face;
        char16_t character;
        int phase, x, y, width, height, left, bottom;
    };
    struct Slot
    {
        std::u16string textTemplate;
        Rgba ink{};
        float centreXMm = 0, baselineMm = 0, measureMm = 0;
        float pixelsPerMmX = 0, pixelsPerMmY = 0;
        int phases = 0, atlasWidth = 0, atlasHeight = 0;
        std::vector<Face> faces;
        std::vector<Sprite> sprites;
    };
    struct Glyph
    {
        const Sprite* sprite;
        int x, y;
    };
    struct Run
    {
        std::u16string text, face;
        std::vector<Glyph> glyphs;
    };
    // One text of a plate, with the glyph sheet it is set from.
    struct Text
    {
        const Slot* slot;
        std::span<const Byte> atlas;
    };
    struct Art
    {
        int width, height;
        std::span<const Rgba> albedo;
        std::span<const Byte> heightMap, engraving;
        float pixelsPerMm = 0; // of a plate with no text of its own; the last text's otherwise
        std::vector<Text> texts;
    };
    struct Maps
    {
        int width, height;
        std::vector<Rgba> albedo, normal, mask;
    };

    namespace detail
    {
        inline bool LayoutFace(const Face& face, std::u16string_view text, std::vector<float>& pens,
                        float& width, float& inkMin, float& inkMax)
        {
            const auto count = face.chars.size();
            if (face.advanceMm.size() != count || face.inkMm.size() != count * 4 ||
                face.kernMm.size() != face.kernPairs.size()) return false;
            inkMin = std::numeric_limits<float>::infinity();
            inkMax = -inkMin;
            float pen = 0.f;
            for (std::size_t index = 0; index < text.size(); ++index)
            {
                const auto position = face.chars.find(text[index]);
                if (position == std::u16string::npos) return false;
                pens[index] = pen;
                float kern = 0.f;
                if (index + 1 < text.size())
                    for (std::size_t pair = 0; pair < face.kernPairs.size(); ++pair)
                    {
                        const auto& key = face.kernPairs[pair];
                        if (key.size() == 2 && key[0] == text[index] && key[1] == text[index + 1])
                        {
                            kern = face.kernMm[pair];
                            break;
                        }
                    }
                const float lo = face.inkMm[position * 4], hi = face.inkMm[position * 4 + 2];
                if (hi > lo)
                {
                    inkMin = std::min(inkMin, pen + lo);
                    inkMax = std::max(inkMax, pen + hi);
                }
                pen += face.advanceMm[position] + face.trackingMm + kern;
            }
            width = pen - face.trackingMm;
            return std::isfinite(width) && std::isfinite(inkMin) && std::isfinite(inkMax);
        }

        inline Byte Round(float value)
        {
            const float integral = std::floor(value);
            const float part = value - integral;
            const int lower = static_cast<int>(integral);
            return static_cast<Byte>(std::clamp(lower + (part > .5f || (part == .5f && lower % 2 != 0)), 0, 255));
        }

        inline Rgba Mask(Byte engraving)
        {
            const float e = engraving / 255.f;
            return {Round((1.f + (.25f / .55f - 1.f) * e) * 255.f),
                    Round((1.f + (.82f - 1.f) * e) * 255.f), 255, 255};
        }

        inline Rgba Normal(int dxi, int dyi, float scale)
        {
            const float dx = dxi * scale, dy = dyi * scale;
            const float length = std::sqrt(dx * dx + dy * dy + 1.f);
            return {Round((-dx / length * .5f + .5f) * 255.f),
                    Round((-dy / length * .5f + .5f) * 255.f),
                    Round((1.f / length * .5f + .5f) * 255.f), 255};
        }

        inline bool InBounds(const Sprite& sprite, int width, int height)
        {
            return sprite.x >= 0 && sprite.y >= 0 && sprite.width >= 0 && sprite.height >= 0 &&
                sprite.width <= width - sprite.x && sprite.height <= height - sprite.y;
        }

        inline void Add(std::array<int, 4>& sum, const Rgba& pixel)
        {
            for (std::size_t channel = 0; channel < sum.size(); ++channel) sum[channel] += pixel[channel];
        }

        inline Rgba Average(const std::array<int, 4>& sum, int count)
        {
            return {static_cast<Byte>(sum[0] / count), static_cast<Byte>(sum[1] / count),
                    static_cast<Byte>(sum[2] / count), static_cast<Byte>(sum[3] / count)};
        }
    }

    // Unity's stair number: the floor it leaves is Token(k) with k=max(0,floor-1), the floor it reaches Token(k+1).
    // {floor} is the landing the plate hangs on.
    inline std::u16string Fill(int departingFloor, bool lowerLanding, std::u16string textTemplate)
    {
        const auto token = [](int k)
        {
            const auto digits = std::to_string(k);
            std::u16string name;
            if (k > 0) name.push_back(u'B');
            name.append(digits.begin(), digits.end());
            return name;
        };
        const auto put = [&](std::u16string_view field, const std::u16string& value)
        {
            std::size_t position = 0;
            while ((position = textTemplate.find(field, position)) != std::u16string::npos)
            {
                textTemplate.replace(position, field.size(), value);
                position += value.size();
            }
        };
        const int k = std::max(1, departingFloor) - 1;
        put(u"{to}", token(k + 1));
        put(u"{from}", token(k));
        put(u"{floor}", token(lowerLanding ? k + 1 : k));
        return textTemplate;
    }

    // Unity atlas coordinates are bottom-up. Run glyph pointers borrow from the slot.
    inline std::optional<Run> Layout(const Slot& slot, int departingFloor, bool lowerLanding = false)
    {
        if (slot.phases < 1 || slot.atlasWidth < 1 || slot.atlasHeight < 1 ||
            !(slot.pixelsPerMmX > 0.f) || !(slot.pixelsPerMmY > 0.f)) return std::nullopt;

        Run run;
        run.text = Fill(departingFloor, lowerLanding, slot.textTemplate);
        if (run.text.empty()) return std::nullopt;
        std::vector<float> pens(run.text.size()), candidate(run.text.size());
        float selectedMin = 0.f, selectedMax = 0.f;
        for (const Face& face : slot.faces)
        {
            float width, lo, hi;
            if (!detail::LayoutFace(face, run.text, candidate, width, lo, hi)) continue;
            run.face = face.name;
            pens = candidate;
            selectedMin = lo;
            selectedMax = hi;
            if (width <= slot.measureMm) break;
        }
        if (run.face.empty()) return std::nullopt;

        const float left = slot.centreXMm - (selectedMin + (selectedMax - selectedMin) * .5f);
        const int base = static_cast<int>(std::floor(slot.baselineMm * slot.pixelsPerMmY));
        for (std::size_t i = 0; i < run.text.size(); ++i)
        {
            if (run.text[i] == u' ') continue;
            const double x = static_cast<double>(left + pens[i]) * slot.pixelsPerMmX;
            int x0 = static_cast<int>(std::floor(x));
            int phase = static_cast<int>(std::floor((x - x0) * slot.phases));
            if (phase >= slot.phases)
            {
                ++x0;
                phase = 0;
            }
            const auto sprite = std::find_if(slot.sprites.begin(), slot.sprites.end(), [&](const Sprite& s)
                { return s.face == run.face && s.character == run.text[i] && s.phase == phase; });
            if (sprite == slot.sprites.end()) continue;
            if (!detail::InBounds(*sprite, slot.atlasWidth, slot.atlasHeight)) return std::nullopt;
            run.glyphs.push_back({&*sprite, x0 + sprite->left, base + sprite->bottom});
        }
        return run;
    }

    // Unity desktop box filter f=2, reduced f=4. Returns bottom-up authored RGBA bytes.
    inline std::optional<Maps> Bake(const Art& art, int departingFloor, bool lowerLanding, int boxFilter)
    {
        if (art.width < 1 || art.height < 1 || (boxFilter != 2 && boxFilter != 4) ||
            art.width % boxFilter || art.height % boxFilter) return std::nullopt;
        const auto count = static_cast<std::size_t>(art.width) * art.height;
        if (art.albedo.size() != count || art.heightMap.size() != count || art.engraving.size() != count ||
            (art.texts.empty() && !(art.pixelsPerMm > 0.f))) return std::nullopt;

        const auto at = [&](int x, int y) { return static_cast<std::size_t>(y) * art.width + x; };
        std::vector<float> coverage(count);
        for (const Text& text : art.texts)
        {
            const Slot& slot = *text.slot;
            const auto run = Layout(slot, departingFloor, lowerLanding);
            if (!run || text.atlas.size() != static_cast<std::size_t>(slot.atlasWidth) * slot.atlasHeight)
                return std::nullopt;
            for (const Glyph glyph : run->glyphs)
            {
                const Sprite& s = *glyph.sprite;
                for (int y = 0; y < s.height; ++y)
                {
                    const int targetY = glyph.y + y;
                    if (targetY < 0 || targetY >= art.height) continue;
                    for (int x = 0; x < s.width; ++x)
                    {
                        const int targetX = glyph.x + x;
                        if (targetX < 0 || targetX >= art.width) continue;
                        const Byte opacity = text.atlas[static_cast<std::size_t>(s.y + y) * slot.atlasWidth + s.x + x];
                        if (!opacity) continue;
                        float& v = coverage[at(targetX, targetY)];
                        v = std::min(1.f, v + opacity / 255.f);
                    }
                }
            }
        }
        // Unity takes the ink and the scale of the last text.
        const Rgba ink = art.texts.empty() ? Rgba{} : art.texts.back().slot->ink;
        const float pixelsPerMm = art.texts.empty() ? art.pixelsPerMm : art.texts.back().slot->pixelsPerMmX;

        constexpr float Sigma = .75f;
        constexpr int Radius = 3;
        std::array<float, Radius * 2 + 1> kernel{};
        float kernelTotal = 0.f;
        for (int i = -Radius; i <= Radius; ++i)
        {
            const float v = std::exp(-(i * i) / (2.f * Sigma * Sigma));
            kernel[i + Radius] = v;
            kernelTotal += v;
        }
        for (auto& value : kernel) value /= kernelTotal;
        std::vector<float> horizontal(count), blurred(count);
        for (int y = 0; y < art.height; ++y)
            for (int x = 0; x < art.width; ++x)
            {
                const float value = coverage[at(x, y)];
                if (value <= 0.f) continue;
                for (int d = -Radius; d <= Radius; ++d)
                    if (x + d >= 0 && x + d < art.width)
                        horizontal[at(x + d, y)] += value * kernel[d + Radius];
            }
        for (int y = 0; y < art.height; ++y)
            for (int x = 0; x < art.width; ++x)
            {
                const float value = horizontal[at(x, y)];
                if (value <= 0.f) continue;
                for (int d = -Radius; d <= Radius; ++d)
                    if (y + d >= 0 && y + d < art.height)
                        blurred[at(x, y + d)] += value * kernel[d + Radius];
            }

        std::vector<Byte> height(art.heightMap.begin(), art.heightMap.end());
        for (std::size_t i = 0; i < count; ++i)
            if (blurred[i] > 0.f) height[i] = detail::Round(height[i] - 5.f * blurred[i]);
        std::array<Rgba, 256> maskLut;
        for (int i = 0; i < static_cast<int>(maskLut.size()); ++i) maskLut[i] = detail::Mask(static_cast<Byte>(i));

        const float mmPerPixel = 1.f / std::max(.1f, pixelsPerMm);
        const float scale = 3.2f / 255.f / (2.f * mmPerPixel);
        Maps maps{art.width / boxFilter, art.height / boxFilter, {}, {}, {}};
        const int filtered = boxFilter * boxFilter;
        const auto pixels = static_cast<std::size_t>(maps.width) * maps.height;
        maps.albedo.reserve(pixels);
        maps.normal.reserve(pixels);
        maps.mask.reserve(pixels);
        for (int y = 0; y < art.height; y += boxFilter)
            for (int x = 0; x < art.width; x += boxFilter)
            {
                std::array<int, 4> a{}, n{}, m{};
                for (int py = y; py < y + boxFilter; ++py)
                    for (int px = x; px < x + boxFilter; ++px)
                    {
                        const auto index = at(px, py);
                        const float opacity = coverage[index];
                        Rgba albedo = art.albedo[index];
                        for (int c = 0; c < 3; ++c)
                            albedo[c] = detail::Round(albedo[c] + (static_cast<int>(ink[c]) - albedo[c]) * opacity);
                        detail::Add(a, albedo);
                        const int dx = height[at(std::min(px + 1, art.width - 1), py)] - height[at(std::max(px - 1, 0), py)];
                        const int dy = height[at(px, std::min(py + 1, art.height - 1))] - height[at(px, std::max(py - 1, 0))];
                        detail::Add(n, detail::Normal(dx, dy, scale));
                        detail::Add(m, maskLut[std::max(art.engraving[index], detail::Round(opacity * 255.f))]);
                    }
                maps.albedo.push_back(detail::Average(a, filtered));
                maps.normal.push_back(detail::Average(n, filtered));
                maps.mask.push_back(detail::Average(m, filtered));
            }
        return maps;
    }
}
