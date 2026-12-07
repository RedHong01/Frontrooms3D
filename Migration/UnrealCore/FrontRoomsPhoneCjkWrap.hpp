#pragma once

#include "FrontRoomsPhoneCjk.hpp"
#include <algorithm>
#include <string>
#include <utility>

namespace frontrooms::migration::phoneCjk
{
    namespace cjkWrapDetail
    {
        constexpr char16_t MiddleDot = u'\u00b7';
        constexpr std::u16string_view MiddleJoin = u" \u00b7 ";
        constexpr std::u16string_view NoStart =
            u"\uff0c\u3002\u3001\uff1a\uff1b\uff01\uff1f\uff09\u300d\u300f\u300b\u3009,.:;!?)\u30fc\u30fb"
            u"\u3041\u3043\u3045\u3047\u3049\u3063\u3083\u3085\u3087\u308e"
            u"\u30a1\u30a3\u30a5\u30a7\u30a9\u30c3\u30e3\u30e5\u30e7\u30ee\u30f5\u30f6\uff05";

        // Python str.isspace(), as made explicit in the Unity canvas.
        inline bool Space(char16_t ch)
        {
            return (ch >= 0x09 && ch <= 0x0d) || (ch >= 0x1c && ch <= 0x20) ||
                ch == 0x85 || ch == 0xa0 || ch == 0x1680 || (ch >= 0x2000 && ch <= 0x200a) ||
                ch == 0x2028 || ch == 0x2029 || ch == 0x202f || ch == 0x205f || ch == 0x3000;
        }

        inline bool AllSpace(std::u16string_view value)
        {
            return !value.empty() && std::all_of(value.begin(),value.end(),[](char16_t ch) { return Space(ch); });
        }

        inline std::u16string_view RightStrip(std::u16string_view value)
        {
            while (!value.empty() && Space(value.back())) value.remove_suffix(1);
            return value;
        }

        inline bool Latin(char16_t ch)
        {
            return (ch >= u'A' && ch <= u'Z') || (ch >= u'a' && ch <= u'z') || (ch >= u'0' && ch <= u'9') ||
                std::u16string_view(u".,:'\"()-/").find(ch) != std::u16string_view::npos;
        }

        inline bool LatinToken(std::u16string_view value)
        {
            return !value.empty() && std::all_of(value.begin(),value.end(),Latin);
        }

        inline bool CannotStart(std::u16string_view value)
        {
            return value.size() == 1 && NoStart.find(value.front()) != std::u16string_view::npos;
        }

        inline std::u16string CharacterUnits(std::u16string_view text)
        {
            std::u16string units;
            units.reserve(text.size());
            for (std::size_t index = 0; index < text.size(); ++index)
            {
                const char16_t ch = text[index];
                if (ch < 0xd800 || ch > 0xdfff)
                {
                    units.push_back(ch);
                    continue;
                }
                if (ch <= 0xdbff && index + 1 < text.size() && text[index + 1] >= 0xdc00 && text[index + 1] <= 0xdfff)
                    ++index;
                units.push_back(MissingCharacter);
            }
            return units;
        }

        inline std::vector<std::u16string> Tokens(std::u16string_view text, int width, int scale,
            bool korean, const Face& face)
        {
            std::vector<std::u16string> result;
            for (std::size_t i = 0; i < text.size();)
            {
                const bool white = Space(text[i]);
                auto end = i + 1;
                if (korean)
                    while (end < text.size() && Space(text[end]) == white) ++end;
                else if (Latin(text[i]))
                    while (end < text.size() && Latin(text[end])) ++end;
                else if (white)
                    while (end < text.size() && Space(text[end])) ++end;
                const auto token = text.substr(i,end-i);
                if (korean && !white && face.WidthDots(token,scale) > width && !LatinToken(token))
                    for (const char16_t ch : token) result.emplace_back(1,ch);
                else result.emplace_back(token);
                i = end;
            }
            return result;
        }

        inline std::int64_t FloorDiv(std::int64_t value, std::int64_t divisor)
        {
            return value / divisor - (value % divisor < 0 ? 1 : 0);
        }

        inline std::size_t HyphenBreak(std::u16string_view token, std::int64_t columns)
        {
            // This is invoked only for LATIN_RUN tokens. U+00ad is a separate CJK token.
            if (columns <= 0 || token.size() < 2) return std::u16string_view::npos;
            const auto end = std::min(token.size()-1,static_cast<std::size_t>(columns));
            return token.substr(0,end).rfind(u'-');
        }

        inline std::vector<std::u16string> Lines(std::u16string_view text, int width, int scale,
            bool korean, const Face& face)
        {
            auto tokens = Tokens(text,width,scale,korean,face);
            std::vector<std::u16string> lines;
            std::u16string line;
            std::size_t held = 0;
            std::int64_t lineWidth = 0;
            const std::int64_t limit = 2ll*width;
            const std::int64_t unit = std::int64_t(scale)*face.WidthHalfDots(u"M");
            const auto emit = [&]
            {
                lines.emplace_back(RightStrip(line));
                line.clear();
                held = 0;
                lineWidth = 0;
            };
            for (std::size_t index = 0; index < tokens.size();)
            {
                const auto& token = tokens[index];
                const std::int64_t tokenWidth = std::int64_t(scale)*face.WidthHalfDots(token);
                const bool white = AllSpace(token);
                if (line.empty() && white)
                {
                    ++index;
                    continue;
                }
                if (tokenWidth > limit && LatinToken(token))
                {
                    const auto full = FloorDiv(limit,unit);
                    auto room = FloorDiv(limit-lineWidth,unit);
                    auto hyphen = HyphenBreak(token,room);
                    if (!line.empty() && (room < 3 ||
                        (hyphen == std::u16string_view::npos && HyphenBreak(token,full) != std::u16string_view::npos)))
                    {
                        emit();
                        room = full;
                        hyphen = HyphenBreak(token,room);
                    }
                    const bool force = hyphen == std::u16string_view::npos;
                    const auto cut = force ? std::min(token.size(),static_cast<std::size_t>(std::max<std::int64_t>(1,room-1))) : hyphen+1;
                    line.append(token,0,cut);
                    if (force) line += u'-';
                    emit();
                    tokens[index].erase(0,cut);
                    continue;
                }
                if (!line.empty() && lineWidth+tokenWidth > limit)
                {
                    if (!CannotStart(token))
                    {
                        emit();
                        if (white || token == u"\u00b7")
                        {
                            ++index;
                            continue;
                        }
                    }
                    else
                    {
                        // Move the preceding token with the punctuation when the new line can hold the run
                        // and at least one useful token remains on the original line.
                        auto retained = held;
                        while (retained > 0 && CannotStart(tokens[index-held+retained-1])) --retained;
                        if (retained > 1)
                        {
                            const auto first = index-held+retained-1;
                            if (!AllSpace(tokens[first]))
                            {
                                std::int64_t runWidth = tokenWidth;
                                std::size_t runLength = 0;
                                for (auto j = first; j < index; ++j)
                                {
                                    runWidth += std::int64_t(scale)*face.WidthHalfDots(tokens[j]);
                                    runLength += tokens[j].size();
                                }
                                if (runWidth <= limit)
                                {
                                    const auto keep = line.size()-runLength;
                                    lines.emplace_back(RightStrip(std::u16string_view(line).substr(0,keep)));
                                    line.erase(0,keep);
                                    line += token;
                                    lineWidth = runWidth;
                                    held = index-first+1;
                                    ++index;
                                    continue;
                                }
                            }
                        }
                    }
                }
                line += token;
                lineWidth += tokenWidth;
                ++held;
                ++index;
            }
            if (!RightStrip(line).empty()) lines.emplace_back(RightStrip(line));
            return lines;
        }
    }

    inline std::vector<std::u16string> WrapCjkLines(std::u16string_view text, int widthDots, int typeScale,
        std::u16string_view language, const Face& face)
    {
        if (typeScale <= 0) return {};
        return cjkWrapDetail::Lines(cjkWrapDetail::CharacterUnits(text),widthDots,typeScale,language == u"ko",face);
    }

    inline std::vector<std::u16string> WrapCjkLabel(std::u16string_view text, int widthDots, int typeScale,
        std::u16string_view language, const Face& face)
    {
        using namespace cjkWrapDetail;
        if (typeScale <= 0) return {};
        const std::u16string units = CharacterUnits(text);
        const std::u16string_view input = units;
        const int joinWidth = face.WidthHalfDots(MiddleJoin);
        const std::int64_t limit = 2ll*widthDots;
        std::vector<std::u16string> output;
        std::u16string line;
        for (std::size_t start = 0; start <= input.size();)
        {
            const auto end = input.find(MiddleJoin,start);
            const auto part = input.substr(start,end == std::u16string_view::npos ? end : end-start);
            if (line.empty()) line = part;
            else if (std::int64_t(typeScale)*(face.WidthHalfDots(line)+joinWidth+face.WidthHalfDots(part)) <= limit)
            {
                line += MiddleJoin;
                line += part;
            }
            else
            {
                output.push_back(std::move(line));
                line = part;
            }
            if (std::int64_t(typeScale)*face.WidthHalfDots(line) > limit)
            {
                auto wrapped = Lines(line,widthDots,typeScale,language == u"ko",face);
                line.clear();
                if (!wrapped.empty())
                {
                    line = std::move(wrapped.back());
                    for (std::size_t i = 0; i+1 < wrapped.size(); ++i) output.push_back(std::move(wrapped[i]));
                }
            }
            if (end == std::u16string_view::npos) break;
            start = end+MiddleJoin.size();
        }
        if (!line.empty()) output.push_back(std::move(line));
        return output;
    }
}
