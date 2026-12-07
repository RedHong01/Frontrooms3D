#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace frontrooms::migration::phoneCjk
{
    inline constexpr int Width = 144, Height = 192;
    inline constexpr int SlotWidth = 8, SlotHeight = 16;
    inline constexpr char16_t SoftHyphen = u'\u00ad', MissingCharacter = u'\ufffd';

    inline int DensityFor(std::u16string_view language)
    {
        return language == u"ja" || language == u"ko" || language == u"zh-Hans" || language == u"zh-Hant" ? 2 : 1;
    }

    struct Glyph
    {
        int slot = -1;
        bool wide = false;
    };

    // FrontRoomsPhoneAssets.LoadCjk and FrontRoomsPhoneCanvas.Type. Coordinates in an LCD run are
    // logical dots; the face data and draw operation work in half-dots.
    class Face
    {
    public:
        static Face Decode(std::u16string_view half, std::u16string_view wide,
            int slotsPerRow, int atlasWidth, int atlasHeight, std::span<const std::uint8_t> ink)
        {
            if (slotsPerRow <= 0 || atlasWidth <= 0 || atlasHeight <= 0 || atlasWidth % SlotWidth != 0 ||
                atlasWidth / SlotWidth != slotsPerRow || atlasHeight % SlotHeight != 0 ||
                ink.size() != std::size_t(atlasWidth) * atlasHeight)
                return {};
            const auto wideStart = half.size() + (half.size() & 1u);
            const auto slots = wideStart + 2 * wide.size();
            const auto rows = (slots + slotsPerRow - 1) / slotsPerRow;
            if (slots == 0 || rows != std::size_t(atlasHeight / SlotHeight)) return {};

            Face face;
            face.Bits.resize(slots * SlotHeight);
            for (std::size_t slot = 0; slot < slots; ++slot)
            {
                const auto x = slot % slotsPerRow * SlotWidth;
                const auto y = slot / slotsPerRow * SlotHeight;
                for (int row = 0; row < SlotHeight; ++row)
                {
                    std::uint8_t value = 0;
                    for (int col = 0; col < SlotWidth; ++col)
                        if (ink[(y + row) * atlasWidth + x + col] > 127) value |= std::uint8_t(1u << col);
                    face.Bits[slot * SlotHeight + row] = value;
                }
            }
            for (std::size_t i = 0; i < wide.size(); ++i)
                face.Glyphs.try_emplace(wide[i], Glyph{int(wideStart + 2 * i), true});
            for (std::size_t i = 0; i < half.size(); ++i)
            {
                face.Glyphs.try_emplace(half[i], Glyph{int(i), false});
                if (half[i] == u'?' && face.Fallback < 0) face.Fallback = int(i);
            }
            return face;
        }

        bool Ready() const { return !Bits.empty(); }

        Glyph GlyphFor(char16_t ch) const
        {
            if (ch == u'\u00a0') ch = u' ';
            if (const auto at = Glyphs.find(ch); at != Glyphs.end()) return at->second;
            return {Fallback, false};
        }

        std::uint16_t Row(Glyph glyph, int row) const
        {
            if (glyph.slot < 0 || row < 0 || row >= SlotHeight) return 0;
            const auto offset = std::size_t(glyph.slot) * SlotHeight + row;
            if (offset >= Bits.size()) return 0;
            const std::uint16_t low = Bits[offset];
            return glyph.wide && offset + SlotHeight < Bits.size()
                ? low | (std::uint16_t(Bits[offset + SlotHeight]) << SlotWidth) : low;
        }

        int WidthHalfDots(std::u16string_view text) const
        {
            int width = 0;
            for (std::size_t index = 0; index < text.size();)
            {
                const char16_t ch = NextUnit(text, index);
                if (ch == SoftHyphen) continue;
                const bool wide = Ready() ? GlyphFor(ch).wide : ch >= 0x80;
                width += wide ? 2 * SlotWidth : SlotWidth;
            }
            return width;
        }

        int WidthDots(std::u16string_view text, int typeScale) const
        {
            return WidthHalfDots(text) * typeScale / 2;
        }

        // Call in original text run order after the dot graphics. This clips only to the screen
        // itself, matching FinishText, including inverse text and a note's half-dot strike.
        void DrawRun(std::span<std::uint8_t> mask, int density, std::u16string_view text, int x, int y,
            int typeScale, std::uint8_t ink, bool struck = false) const
        {
            if (!Ready() || (density != 1 && density != 2) || typeScale <= 0 || typeScale > 2 ||
                mask.size() != std::size_t(Width * density) * (Height * density))
                return;
            const int start = x * 2;
            const int top = 2 * (y - typeScale) + 6 * typeScale;
            int column = start, lastInk = start;
            for (std::size_t index = 0; index < text.size();)
            {
                const char16_t ch = NextUnit(text, index);
                if (ch == SoftHyphen) continue;
                const Glyph glyph = GlyphFor(ch);
                const int extent = glyph.wide ? 2 * SlotWidth : SlotWidth;
                int right = -1;
                for (int row = 0; row < SlotHeight; ++row)
                {
                    const auto bits = Row(glyph, row);
                    for (int col = 0; col < extent; ++col)
                    {
                        if ((bits & (1u << col)) == 0) continue;
                        Plot(mask, density, column + col * typeScale, top + row * typeScale, typeScale, ink);
                        if (col > right) right = col;
                    }
                }
                constexpr std::u16string_view StrikeSkips = u"\u3002\u3001\uff0e.,";
                if (right >= 0 && StrikeSkips.find(ch) == std::u16string_view::npos)
                    lastInk = column + (right + 1) * typeScale;
                column += extent * typeScale;
            }
            if (struck)
            {
                for (int row = top + 7 * typeScale; row < top + 9 * typeScale; ++row)
                    for (int col = start; col < lastInk; ++col)
                        Plot(mask, density, col, row, 1, ink);
            }
        }

    private:
        std::vector<std::uint8_t> Bits;
        std::unordered_map<char16_t, Glyph> Glyphs;
        int Fallback = -1;

        static char16_t NextUnit(std::u16string_view text, std::size_t& index)
        {
            const char16_t ch = text[index++];
            if (ch < 0xd800 || ch > 0xdfff) return ch;
            if (ch <= 0xdbff && index < text.size() && text[index] >= 0xdc00 && text[index] <= 0xdfff)
                ++index;
            return MissingCharacter;
        }

        static void Plot(std::span<std::uint8_t> mask, int density, int x, int y, int size, std::uint8_t ink)
        {
            for (int row = y; row < y + size; ++row)
            {
                if (row < 0 || row >= 2 * Height) continue;
                for (int col = x; col < x + size; ++col)
                {
                    if (col < 0 || col >= 2 * Width) continue;
                    if (density == 2) mask[row * 2 * Width + col] = ink;
                    else mask[(row / 2) * Width + col / 2] = ink;
                }
            }
        }
    };
}
