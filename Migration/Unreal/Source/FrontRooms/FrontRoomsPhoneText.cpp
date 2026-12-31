#include "FrontRoomsPhoneText.h"

#include "HAL/PlatformMisc.h"
#include "Internationalization/Text.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace FrontRoomsPhoneText
{
    namespace
    {
        const TCHAR* KnownLanguage(FStringView Code)
        {
            static constexpr const TCHAR* Codes[] = {
                TEXT("en"), TEXT("zh-Hans"), TEXT("zh-Hant"), TEXT("ru"), TEXT("es"),
                TEXT("pt-BR"), TEXT("de"), TEXT("fr"), TEXT("ja"), TEXT("ko")
            };
            for (const TCHAR* Candidate : Codes)
                if (Code.Equals(Candidate, ESearchCase::CaseSensitive)) return Candidate;
            return nullptr;
        }

        struct FExactLabels : TDefaultMapKeyFuncs<FString, FString, false>
        {
            static bool Matches(const FString& A, const FString& B) { return A.Equals(B, ESearchCase::CaseSensitive); }
            static uint32 GetKeyHash(const FString& Key) { return FCrc::StrCrc32Len(*Key, Key.Len()); }
        };
        using FTable = TMap<FString, FString, FDefaultSetAllocator, FExactLabels>;

        // FrontRoomsLanguage.Parse uses the first two tab fields and keeps whitespace in both.
        void ReadTable(const FString& Path, FTable& Table)
        {
            FString Text;
            if (!FFileHelper::LoadFileToString(Text, *Path)) return;

            TArray<FString> Lines;
            Text.ParseIntoArray(Lines, TEXT("\n"));
            for (const FStringView Line : Lines)
            {
                if (Line.IsEmpty() || Line[0] == TEXT('#')) continue;
                int32 Tab = INDEX_NONE;
                if (!Line.FindChar(TEXT('\t'), Tab) || Tab <= 0) continue;
                auto Value = Line.Mid(Tab + 1);
                int32 Comment = INDEX_NONE;
                if (Value.FindChar(TEXT('\t'), Comment)) Value = Value.Left(Comment);
                if (Value.IsEmpty()) continue;
                Table.Add(FString(Line.Left(Tab)).Replace(TEXT("\\n"), TEXT("\n"), ESearchCase::CaseSensitive),
                    FString(Value).Replace(TEXT("\\n"), TEXT("\n"), ESearchCase::CaseSensitive));
            }
        }

        // The port's own table holds the words that the original does not have yet. Once it has them, the original's win.
        FTable ReadTables(const FString& Code)
        {
            FTable Table;
            const FString Folder = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Language");
            ReadTable(Folder / TEXT("Port") / (Code + TEXT(".txt")), Table);
            ReadTable(Folder / (Code + TEXT(".txt")), Table);
            return Table;
        }
    }

    bool IsTakeChargerPrompt(const FText& Prompt)
    {
        static const FTextId Id(TEXT("FrontRoomsPlayerPhone"), TEXT("TakeCharger"));
        return FTextInspector::GetTextId(Prompt) == Id;
    }

    FString FromDevice(FStringView Tag)
    {
        const int32 Cut = Tag.Find(TEXTVIEW("-"));
        const FStringView Primary = Cut == INDEX_NONE ? Tag : Tag.Left(Cut);
        if (Primary == TEXTVIEW("zh"))
        {
            for (const FStringView Mark : {TEXTVIEW("-Hant"), TEXTVIEW("-TW"), TEXTVIEW("-HK"), TEXTVIEW("-MO")})
                if (Tag.Contains(Mark)) return TEXT("zh-Hant");
            return TEXT("zh-Hans");
        }
        if (Primary == TEXTVIEW("pt")) return TEXT("pt-BR");
        const TCHAR* Known = KnownLanguage(Primary);
        return Known ? Known : TEXT("en");
    }

    FString Language()
    {
        // Command-line selection is immutable while the saved settings can change during play.
        static const TCHAR* Explicit = []() -> const TCHAR*
        {
            constexpr FStringView Prefix = TEXTVIEW("-frLanguage=");
            const TCHAR* Rest = FCommandLine::Get();
            const TCHAR* Selected = nullptr;
            FString Token;
            while (FParse::Token(Rest, Token, false))
            {
                FString Code;
                if (Token.Equals(TEXT("-frLanguage"), ESearchCase::CaseSensitive))
                    FParse::Token(Rest, Code, false);
                else if (FStringView(Token).StartsWith(Prefix, ESearchCase::CaseSensitive))
                    Code = FStringView(Token).Mid(Prefix.Len());
                if (const TCHAR* Known = KnownLanguage(Code)) Selected = Known;
            }
            return Selected;
        }();
        if (Explicit) return Explicit;
        FString Configured;
        if (GConfig) GConfig->GetString(TEXT("FrontRooms"), TEXT("Language"), Configured, GGameUserSettingsIni);
        if (const TCHAR* Selected = KnownLanguage(Configured)) return Selected;
        // Until the player picks, the game follows the device at each launch. Unattended runs do not follow the machine.
        static const FString Device = FApp::IsUnattended() ? FString(TEXT("en")) : FromDevice(FPlatformMisc::GetDefaultLanguage());
        return Device;
    }

    FString Translate(FStringView English, FStringView Language)
    {
        FString Key(English);
        const TCHAR* Code = KnownLanguage(Language);
        if (Key.IsEmpty() || !Code || FStringView(Code).Equals(TEXT("en"), ESearchCase::CaseSensitive)) return Key;

        static TMap<FString, FTable> Tables;
        FTable* Table = Tables.Find(Code);
        if (!Table) Table = &Tables.Add(Code, ReadTables(Code));
        if (const auto* Word = Table->Find(Key)) return *Word;
        return Key;
    }

    FString Format(FStringView English, FStringView Value, FStringView Language)
    {
        FString Result = Translate(English, Language);
        Result.ReplaceInline(TEXT("{0}"), *FString(Value), ESearchCase::CaseSensitive);
        return Result;
    }

    FString FloorLabel(int32 Floor, FStringView Language)
    {
        return Floor <= 1 ? Translate(TEXT("LEVEL 0"), Language)
            : Format(TEXT("LEVEL B{0}"), LexToString(Floor - 1), Language);
    }
}
