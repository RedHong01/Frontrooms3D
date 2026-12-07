#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace frontrooms::migration::phoneVisitor
{
    inline constexpr int Advance = 6, CellHeight = 12, GlyphRows = 11;
    inline constexpr char16_t SoftHyphen = u'\u00ad', MissingCharacter = u'\ufffd';

    inline char16_t NextUnit(std::u16string_view text, std::size_t& index)
    {
        const char16_t ch = text[index++];
        if (ch < 0xd800 || ch > 0xdfff) return ch;
        if (ch <= 0xdbff && index < text.size() && text[index] >= 0xdc00 && text[index] <= 0xdfff)
            ++index;
        return MissingCharacter;
    }

    // FrontRoomsPhoneCanvas.Type.Tw: one cell per Unicode character, less the last column.
    inline int WidthDots(std::u16string_view text, int typeScale)
    {
        int cells = 0;
        for (std::size_t index = 0; index < text.size();)
            if (NextUnit(text, index) != SoftHyphen) ++cells;
        return cells > 0 ? (cells * Advance - 1) * typeScale : 0;
    }

    class Face
    {
    public:
        // FrontRoomsPhoneAssets.LoadVisitor: top-down PNG ink, first slot for duplicate characters.
        static Face Decode(std::u16string_view characters, std::u16string_view fallback,
            int slotsPerRow, int width, int height, std::span<const std::uint8_t> ink)
        {
            if (characters.empty() || slotsPerRow <= 0 || width <= 0 || height <= 0 || width % Advance != 0 ||
                width / Advance != slotsPerRow || height % CellHeight != 0 ||
                ink.size() != std::size_t(width) * height ||
                std::size_t(height / CellHeight) != (characters.size() + slotsPerRow - 1) / slotsPerRow)
                return {};

            Face face;
            face.Bits.resize(characters.size() * GlyphRows);
            for (std::size_t slot = 0; slot < characters.size(); ++slot)
            {
                const auto x = slot % slotsPerRow * Advance;
                const auto y = slot / slotsPerRow * CellHeight;
                for (int row = 0; row < GlyphRows; ++row)
                {
                    std::uint8_t bits = 0;
                    for (int col = 0; col < Advance; ++col)
                        if (ink[(y + row) * width + x + col] > 127) bits |= std::uint8_t(1u << col);
                    face.Bits[slot * GlyphRows + row] = bits;
                }
                face.Slots.try_emplace(characters[slot], static_cast<int>(slot));
            }
            if (!fallback.empty())
                if (const auto at = face.Slots.find(fallback.front()); at != face.Slots.end())
                    face.Fallback = at->second;
            if (face.Fallback < 0)
                if (const auto question = face.Slots.find(u'?'); question != face.Slots.end())
                    face.Fallback = question->second;
            return face;
        }

        bool Ready() const { return !Bits.empty(); }
        bool HasGlyph(char16_t ch) const { return Slots.contains(SpaceAlias(ch)); }

        int SlotFor(char16_t ch) const
        {
            if (const auto at = Slots.find(SpaceAlias(ch)); at != Slots.end()) return at->second;
            return Fallback;
        }

        std::uint8_t Row(int slot, int row) const
        {
            if (slot < 0 || row < 0 || row >= GlyphRows) return 0;
            const auto offset = std::size_t(slot) * GlyphRows + row;
            return offset < Bits.size() ? Bits[offset] : 0;
        }

        // Emit original Latin/Cyrillic glyph rectangles in logical dots. The caller supplies the
        // clip and ink/field write, as well as any separate note strikethrough.
        template<class InkRect>
        void DrawRun(std::u16string_view text, int x, int y, int typeScale, InkRect&& plot) const
        {
            if (!Ready() || typeScale < 1 || typeScale > 2) return;
            for (std::size_t index = 0; index < text.size();)
            {
                const char16_t ch = NextUnit(text, index);
                if (ch == SoftHyphen) continue;
                const int slot = SlotFor(ch);
                for (int row = 0; slot >= 0 && row < GlyphRows; ++row)
                {
                    const auto bits = Row(slot, row);
                    for (int col = 0; bits != 0 && col < Advance; ++col)
                        if ((bits & (1u << col)) != 0)
                            plot(x + col * typeScale, y + row * typeScale, typeScale, typeScale);
                }
                x += Advance * typeScale;
            }
        }

    private:
        std::vector<std::uint8_t> Bits;
        std::unordered_map<char16_t, int> Slots;
        int Fallback = -1;

        static char16_t SpaceAlias(char16_t ch) { return ch == u'\u00a0' ? u' ' : ch; }
    };
}
