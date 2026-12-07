#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <string>
#include <string_view>

namespace frontrooms::migration::terminalMemo
{
    // FrontRoomsTerminalContent renders a 1990 calendar with the local month/day and clock.
    struct Clock { int month, day, hour, minute; };

    namespace detail
    {
        using Months = std::array<std::u16string_view, 12>;
        struct LanguageWords
        {
            std::u16string_view code, tuesday;
            Months months;
        };

        inline constexpr LanguageWords Languages[] = {
            {u"en", u"Tuesday", {u"January", u"February", u"March", u"April", u"May", u"June",
                u"July", u"August", u"September", u"October", u"November", u"December"}},
            {u"zh-Hans", u"星期二", {}},
            {u"zh-Hant", u"星期二", {}},
            {u"ja", u"火曜日", {}},
            {u"ko", u"화요일", {}},
            {u"de", u"Dienstag", {u"Januar", u"Februar", u"März", u"April", u"Mai", u"Juni",
                u"Juli", u"August", u"September", u"Oktober", u"November", u"Dezember"}},
            {u"fr", u"mardi", {u"janvier", u"février", u"mars", u"avril", u"mai", u"juin",
                u"juillet", u"août", u"septembre", u"octobre", u"novembre", u"décembre"}},
            {u"es", u"martes", {u"enero", u"febrero", u"marzo", u"abril", u"mayo", u"junio",
                u"julio", u"agosto", u"septiembre", u"octubre", u"noviembre", u"diciembre"}},
            {u"pt-BR", u"terça-feira", {u"janeiro", u"fevereiro", u"março", u"abril", u"maio", u"junho",
                u"julho", u"agosto", u"setembro", u"outubro", u"novembro", u"dezembro"}},
            {u"ru", u"вторник", {u"января", u"февраля", u"марта", u"апреля", u"мая", u"июня",
                u"июля", u"августа", u"сентября", u"октября", u"ноября", u"декабря"}}
        };

        inline const LanguageWords& Words(std::u16string_view locale)
        {
            for (const auto& words : Languages)
                if (words.code == locale) return words;
            return Languages[0];
        }

        inline std::u16string Number(int value)
        {
            char digits[12];
            const auto converted = std::to_chars(digits, digits + sizeof digits, value);
            return std::u16string(digits, converted.ptr);
        }

        inline std::u16string TwoDigits(int value)
        {
            return value < 10 ? u"0" + Number(value) : Number(value);
        }

        inline std::u16string ShortDate(std::chrono::year_month_day date)
        {
            return Number(int(unsigned(date.month()))) + u'/' + TwoDigits(int(unsigned(date.day()))) +
                u'/' + TwoDigits(int(date.year()) % 100);
        }

        inline std::u16string MonthYear(std::chrono::year_month_day date)
        {
            return Number(int(unsigned(date.month()))) + u'/' + TwoDigits(int(date.year()) % 100);
        }

        // Invariant uppercase for the source's authored program name and drill vocabulary.
        // The program word in all authored sets is ASCII; calendar nouns use these scripts.
        inline char16_t Upper(char16_t ch)
        {
            if ((ch >= u'a' && ch <= u'z') || (ch >= 0x00e0 && ch <= 0x00f6) ||
                (ch >= 0x00f8 && ch <= 0x00fe) || (ch >= 0x0430 && ch <= 0x044f))
                return ch - 0x20;
            if (ch >= 0x0450 && ch <= 0x045f) return ch - 0x50;
            if (ch == 0x00ff) return 0x0178;
            return ch;
        }
    }

    inline bool HasLocalizedWords(std::u16string_view locale)
    {
        return detail::Words(locale).code != u"en";
    }

    class Tokens
    {
    public:
        Tokens(Clock clock, std::u16string_view language, std::u16string_view program,
            int unread = 0, int n = 0, int m = 0)
        {
            using namespace std::chrono;
            const month thisMonth{unsigned(clock.month)};
            const day thisDay{unsigned(clock.month == 2 && clock.day == 29 ? 28 : clock.day)};
            const auto game = year{1990} / thisMonth / thisDay;
            const auto previousMonth = year_month{game.year(), thisMonth} - months{4};
            const auto backLast = year_month_day_last{previousMonth / last}.day();
            const auto back = previousMonth / std::min(thisDay, backLast);
            const auto earliest = sys_days{game} + days{8};
            const auto drill = year_month_day{earliest + (Tuesday - weekday{earliest})};
            const auto& words = detail::Words(language);
            const int drillMonth = int(unsigned(drill.month()));
            const auto monthName = words.months[drillMonth - 1];
            auto clockText = detail::Number(clock.hour % 12 == 0 ? 12 : clock.hour % 12) + u':' +
                detail::TwoDigits(clock.minute) + (clock.hour < 12 ? u" AM" : u" PM");
            Values = {
                std::move(clockText), detail::ShortDate(game), detail::ShortDate(back), detail::MonthYear(game),
                detail::MonthYear(back), std::u16string(words.tuesday),
                monthName.empty() ? detail::Number(drillMonth) : std::u16string(monthName),
                detail::Number(int(unsigned(drill.day()))), detail::Number(unread), detail::Number(n), detail::Number(m),
                std::u16string(program)
            };
        }

        std::u16string Expand(std::u16string_view text) const
        {
            std::u16string output;
            while (!text.empty())
            {
                const auto open = text.find(u'{');
                const auto close = open == std::u16string_view::npos ? open : text.find(u'}', open + 1);
                if (close == std::u16string_view::npos)
                {
                    output += text;
                    break;
                }
                output += text.substr(0, open);
                auto key = text.substr(open + 1, close - open - 1);
                const bool upper = key.ends_with(u":U");
                if (upper) key.remove_suffix(2);
                const auto at = std::find(Keys.begin(), Keys.end(), key);
                if (at == Keys.end()) output += text.substr(open, close - open + 1);
                else if (const auto& value = Values[at - Keys.begin()]; upper)
                    for (const auto ch : value) output += detail::Upper(ch);
                else output += value;
                text.remove_prefix(close + 1);
            }
            return output;
        }

    private:
        inline static constexpr std::array<std::u16string_view, 12> Keys{
            u"CLOCK", u"DATE_NOW", u"DATE_BACK4", u"MONTH_NOW", u"MONTH_BACK4",
            u"DRILL_WEEKDAY", u"DRILL_MONTH", u"DRILL_DAY", u"UNREAD", u"N", u"M", u"PROGRAM"
        };
        std::array<std::u16string, Keys.size()> Values;
    };
}

