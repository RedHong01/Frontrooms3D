#include "FrontRoomsRunRecords.h"

#include "FrontRoomsPhoneText.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

namespace FrontRoomsRunRecords
{
    namespace
    {
        constexpr TCHAR Section[] = TEXT("FrontRooms.RunRecords");
        constexpr TCHAR LearnedKey[] = TEXT("Learned");
        constexpr TCHAR UnreadKey[] = TEXT("Unread");
        constexpr TCHAR WordsKey[] = TEXT("Words");
        constexpr TCHAR DeepestKey[] = TEXT("Deepest");

        bool Keeps() { return GConfig && !FApp::IsUnattended(); }

        FString FloorToken(int32 Floor) { return Floor <= 1 ? FString(TEXT("0")) : FString::Printf(TEXT("B%d"), Floor - 1); }

        FString RecordOf(int32 Floor, FStringView Language)
        {
            return FrontRoomsPhoneText::Format(TEXTVIEW("RECORD {0}"), FloorToken(Floor), Language);
        }

        FString Words(Core::Rule Rule, FStringView Language)
        {
            return FrontRoomsPhoneText::Translate(FString(UTF8_TO_TCHAR(Core::Words(Rule))), Language);
        }
    }

    Core::Saved Load()
    {
        Core::Saved Records;
        if (!Keeps()) return Records;
        FString Learned;
        GConfig->GetString(Section, LearnedKey, Learned, GGameUserSettingsIni);
        Records.learned = TCHAR_TO_UTF8(*Learned);
        GConfig->GetInt(Section, UnreadKey, Records.unread, GGameUserSettingsIni);
        GConfig->GetInt(Section, WordsKey, Records.words, GGameUserSettingsIni);
        GConfig->GetInt(Section, DeepestKey, Records.deepest, GGameUserSettingsIni);
        return Records;
    }

    void Save(const Core::Saved& Records)
    {
        if (!Keeps()) return;
        GConfig->SetString(Section, LearnedKey, UTF8_TO_TCHAR(Records.learned.c_str()), GGameUserSettingsIni);
        GConfig->SetInt(Section, UnreadKey, Records.unread, GGameUserSettingsIni);
        GConfig->SetInt(Section, WordsKey, Records.words, GGameUserSettingsIni);
        GConfig->SetInt(Section, DeepestKey, Records.deepest, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }

    FString DeepestLine(FStringView Language)
    {
        int32 Deepest = 0;
        if (Keeps()) GConfig->GetInt(Section, DeepestKey, Deepest, GGameUserSettingsIni);
        return Deepest >= 2 ? RecordOf(Deepest, Language) : FString();
    }

    FString LandingLine(const Core::Line& Line, FStringView Language)
    {
        using EKind = Core::Line::Kind;
        if (Line.kind == EKind::Rule)
            return FrontRoomsPhoneText::Format(TEXTVIEW("RULE \u00b7 {0}"), Words(Line.rule, Language), Language);
        return FloorToken(Line.floor) + TEXT(" \u00b7 ") + (Line.kind == EKind::NewRecord ?
            FrontRoomsPhoneText::Translate(TEXTVIEW("NEW RECORD"), Language) : RecordOf(Line.record, Language));
    }

    FString CaughtLine(Core::Rule Rule, FStringView Language)
    {
        return FrontRoomsPhoneText::Format(TEXTVIEW("RULE: {0}"), Words(Rule, Language), Language);
    }

    FString PageTitle(FStringView Language) { return FrontRoomsPhoneText::Translate(TEXTVIEW("RULES"), Language); }

    FString PagePlace(const Core::RunRecords& Records, FStringView Language)
    {
        FString Place = FrontRoomsPhoneText::Format(TEXTVIEW("{0} OF {1}"), LexToString(Records.ShownCount()), Language);
        Place.ReplaceInline(TEXT("{1}"), *LexToString(Core::RuleCount), ESearchCase::CaseSensitive);
        if (Records.HasRecord()) Place += TEXT(" \u00b7 ") + RecordOf(Records.Deepest(), Language);
        return Place;
    }

    FString PageBody(const Core::RunRecords& Records, FStringView Language)
    {
        FString Body;
        for (int32 Index = 0; Index < Core::RuleCount; ++Index)
        {
            if (Index > 0) Body += TEXT("\n");
            Body += LexToString(Index + 1) + TEXT(" ") +
                (Index < Records.ShownCount() ? Words(Records.Learned()[Index], Language) : FString(TEXT("? ? ?")));
        }
        return Body;
    }
}
