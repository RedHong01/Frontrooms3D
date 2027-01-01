#include "FrontRoomsOfficeTerminalProgram.h"

#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneText.h"
#include "../../../UnrealCore/FrontRoomsTerminalMemoTokens.hpp"
#include "Containers/StringConv.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

struct FFrontRoomsOfficeTerminalLocaleFace
{
    struct FBand
    {
        FIntPoint CellSize = FIntPoint::ZeroValue;
        TMap<TCHAR, FIntPoint> Origins;
    };

    TArray<uint8> Pixels;
    TMap<TCHAR, int32> Slots;
    TSet<TCHAR> Wide;       // these take two cells, their right half in the slot after the left one
    FBand Headline, Second;
};

namespace
{
    using namespace frontrooms::migration::terminal;
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    constexpr int32 Cols = FFrontRoomsOfficeTerminalProgram::Columns, Rows = FFrontRoomsOfficeTerminalProgram::Rows;
    constexpr int32 TextCol = 2, ValueCol = 9, RuleWidth = 76, BodyTop = 3, BodyBottom = 21;
    constexpr int32 BoxRight = 77, TableTop = 4, MaxJobs = 13;
    constexpr int32 AtlasWidth = 128, AtlasHeight = 320;
    constexpr uint8 Field = 0x17, Bright = 0x1F, Bar = 0x71, Title = 0x30;
    const FColor Vga[] = {
        {0,0,0}, {0,0,170}, {0,170,0}, {0,170,170}, {170,0,0}, {170,0,170}, {170,85,0}, {170,170,170},
        {85,85,85}, {85,85,255}, {85,255,85}, {85,255,255}, {255,85,85}, {255,85,255}, {255,255,85}, {255,255,255}
    };

    FObject Object(const FObject& Parent, const TCHAR* Key)
    {
        const FObject* Match = nullptr;
        return Parent && Parent->TryGetObjectField(Key, Match) ? *Match : FObject{};
    }

    const FArray& Array(const FObject& Parent, const TCHAR* Key)
    {
        static const FArray Empty;
        const FArray* Match = nullptr;
        return Parent && Parent->TryGetArrayField(Key, Match) ? *Match : Empty;
    }

    FString Text(const FObject& Parent, const TCHAR* Key)
    {
        FString Result;
        if (Parent) Parent->TryGetStringField(Key, Result);
        return Result;
    }

    FString Clock(FDateTime Now)
    {
        const int32 Hour = Now.GetHour() % 12;
        return FString::Printf(TEXT("%d:%02d %s"), Hour == 0 ? 12 : Hour, Now.GetMinute(), Now.GetHour() < 12 ? TEXT("AM") : TEXT("PM"));
    }

    using frontrooms::migration::terminalMemo::Tokens;

    FString ExpandTokens(const Tokens& TokenValues, FString Value)
    {
        if (!Value.Contains(TEXT("{"), ESearchCase::CaseSensitive)) return Value;
        const auto Expanded = TokenValues.Expand(FrontRoomsPhoneCjk::ToUtf16(Value));
        const std::basic_string<UTF16CHAR> Utf16(Expanded.begin(), Expanded.end());
        const auto Native = StringCast<TCHAR>(Utf16.data(), static_cast<int32>(Utf16.size()));
        return FString(Native.Length(), Native.Get());
    }

    /** The cells a character takes: two for what East Asian type sets full width. */
    int32 CellWidth(TCHAR C)
    {
        static constexpr uint16 Ranges[][2] = {{0x1100, 0x115f}, {0x2e80, 0x303e}, {0x3041, 0x33ff}, {0x3400, 0x4dbf}, {0x4e00, 0x9fff}, {0xa000, 0xa4cf},
            {0xac00, 0xd7a3}, {0xf900, 0xfaff}, {0xfe10, 0xfe19}, {0xfe30, 0xfe6f}, {0xff00, 0xff60}, {0xffe0, 0xffe6}};
        if (C < 0x1100) return 1;
        for (const auto& Range : Ranges)
            if (C >= Range[0] && C <= Range[1]) return 2;
        return 1;
    }

    int32 CellWidth(FStringView Words)
    {
        int32 Sum = 0;
        for (const TCHAR C : Words) Sum += CellWidth(C);
        return Sum;
    }

    FString PutGameWords(FString Value, const TMap<FString, FString>& GameWords, FStringView Language)
    {
        for (const auto& Word : GameWords)
            if (const FString Token = TEXT("{") + Word.Key + TEXT("}"); Value.Contains(Token, ESearchCase::CaseSensitive))
                Value.ReplaceInline(*Token, *FrontRoomsPhoneText::Translate(Word.Value, Language), ESearchCase::CaseSensitive);
        return Value;
    }

    struct FExpand
    {
        FExpand(FDateTime Now, FStringView Language, FString Name, const TMap<FString, FString>& InGameWords, int32 Unread = 0, int32 N = 0, int32 M = 0)
            : GameWords(InGameWords), Locale(Language), Program(MoveTemp(Name)), Values({Now.GetMonth(), Now.GetDay(), Now.GetHour(), Now.GetMinute()},
                FrontRoomsPhoneCjk::ToUtf16(Language), FrontRoomsPhoneCjk::ToUtf16(Program), Unread, N, M)
        {
        }

        FString operator()(FString Value) const { return PutGameWords(ExpandTokens(Values, MoveTemp(Value)), GameWords, Locale); }

        const TMap<FString, FString>& GameWords;
        FString Locale;
        FString Program;
        Tokens Values;
    };

    FObject LoadLocaleContent(const FString& Set, FStringView Language)
    {
        static TMap<FString, FObject> ByLanguageAndSet;
        const FString Key = FString(Language) / Set;
        if (const FObject* Cached = ByLanguageAndSet.Find(Key)) return *Cached;

        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Terminal/WorldText") / (Key + TEXT(".json"));
        FObject Data;
        FString Json;
        if (!FFileHelper::LoadFileToString(Json, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Data) || !Data)
        {
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms terminal text '%s' is unavailable; using English."), *Key);
            Data.Reset();
        }
        ByLanguageAndSet.Add(Key, Data);
        return Data;
    }

    bool LoadBlockBand(const FObject& Data, int32 Height, FFrontRoomsOfficeTerminalLocaleFace::FBand& Band)
    {
        const FString Letters = Text(Data, TEXT("chars"));
        int32 Width = 0, PixelsHigh = 0, Top = 0, PerRow = 0;
        if (!Band.Origins.IsEmpty() || Letters.IsEmpty() || Text(Data, TEXT("mode")) != TEXT("halfblock") ||
            !Data->TryGetNumberField(TEXT("w"), Width) || !Data->TryGetNumberField(TEXT("h"), PixelsHigh) ||
            !Data->TryGetNumberField(TEXT("top"), Top) || !Data->TryGetNumberField(TEXT("perRow"), PerRow) ||
            Width < 1 || Width > AtlasWidth || PixelsHigh < 1 || PixelsHigh > Height || Top < 0 || Top >= Height ||
            PerRow < 1 || PerRow > AtlasWidth / Width || (Letters.Len() - 1) / PerRow + 1 > (Height - Top) / PixelsHigh)
            return false;
        Band.CellSize = {Width, PixelsHigh};
        for (int32 Index = 0; Index < Letters.Len(); ++Index)
            Band.Origins.Add(Letters[Index], {(Index % PerRow) * Width, Top + (Index / PerRow) * PixelsHigh});
        return Band.Origins.Num() == Letters.Len();
    }

    TSharedPtr<const FFrontRoomsOfficeTerminalLocaleFace> ReadLocaleFace(FStringView Language)
    {
        static TMap<FString, TSharedPtr<const FFrontRoomsOfficeTerminalLocaleFace>> Cached;
        const FString Code(Language);
        if (const auto* Previous = Cached.Find(Code)) return *Previous;
        const FString Stem = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Terminal/Faces") / Code;
        FString Json;
        FObject Data;
        auto Face = MakeShared<FFrontRoomsOfficeTerminalLocaleFace>();
        const bool bLoaded = FFileHelper::LoadFileToString(Json, *(Stem + TEXT(".json"))) &&
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Data) && Data &&
            FFileHelper::LoadFileToArray(Face->Pixels, *(Stem + TEXT(".bin"))) &&
            Face->Pixels.Num() % AtlasWidth == 0 && Face->Pixels.Num() <= AtlasWidth * 1024;
        if (!bLoaded)
        {
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms terminal face '%s' is unavailable; using English."), *Code);
            return Cached.Add(Code, nullptr);
        }

        // The half-width characters first, then the full-width ones, each on the next even pair of slots.
        const FString Half = Text(Data, TEXT("half")), Wide = Text(Data, TEXT("wide"));
        const int32 Height = Face->Pixels.Num() / AtlasWidth;
        const int32 FirstWide = Half.Len() + Half.Len() % 2;
        bool bValid = Half.Len() + Wide.Len() > 0 && FMath::DivideAndRoundUp(FirstWide + 2 * Wide.Len(), 16) <= Height / 16;
        for (int32 Index = 0; Index < Half.Len(); ++Index)
            Face->Slots.Add(Half[Index], Index + 256);
        for (int32 Index = 0; Index < Wide.Len(); ++Index)
        {
            Face->Slots.Add(Wide[Index], FirstWide + 2 * Index + 256);
            Face->Wide.Add(Wide[Index]);
        }
        bValid &= Face->Slots.Num() == Half.Len() + Wide.Len();
        for (const auto& Value : Array(Data, TEXT("big")))
        {
            const auto Entry = Value->AsObject();
            if (!Entry) { bValid = false; break; }
            const FString Role = Text(Entry, TEXT("role"));
            bValid &= Role == TEXT("headline") ? LoadBlockBand(Entry, Height, Face->Headline) :
                Role == TEXT("second") && LoadBlockBand(Entry, Height, Face->Second);
        }
        bValid &= !Face->Second.Origins.IsEmpty();
        if (!bValid)
        {
            UE_LOG(LogTemp, Warning, TEXT("FrontRooms terminal face '%s' is invalid; using English."), *Code);
            return Cached.Add(Code, nullptr);
        }
        return Cached.Add(Code, MoveTemp(Face));
    }

    FStringView DisplayLocale(FStringView Language)
    {
        static constexpr FStringView Authored[] = {
            TEXTVIEW("de"), TEXTVIEW("es"), TEXTVIEW("fr"), TEXTVIEW("ja"), TEXTVIEW("ko"), TEXTVIEW("pt-BR"), TEXTVIEW("ru"),
            TEXTVIEW("zh-Hans"), TEXTVIEW("zh-Hant")
        };
        for (FStringView Locale : Authored)
            if (Language.Equals(Locale, ESearchCase::CaseSensitive)) return Locale;
        return TEXTVIEW("en");
    }

    int32 Glyph(TCHAR C, const FFrontRoomsOfficeTerminalLocaleFace* Face)
    {
        if (C >= 0x20 && C <= 0x7e) return C;
        switch (C)
        {
        case 0x2500: return 0xc4; // Horizontal box edge.
        case 0x2502: return 0xb3;
        case 0x250c: return 0xda;
        case 0x2510: return 0xbf;
        case 0x2514: return 0xc0;
        case 0x2518: return 0xd9;
        case 0x251c: return 0xc3;
        case 0x2524: return 0xb4;
        case 0x2588: return 0xdb;
        case 0x2580: return 0xdf;
        case 0x2584: return 0xdc;
        case 0x2191: return 0x18;
        case 0x2193: return 0x19;
        case 0x2192: return 0x1a;
        case 0x2190: return 0x1b;
        case 0x25a0: return 0xfe;
        }
        if (Face)
            if (const auto* Slot = Face->Slots.Find(C)) return *Slot;
        return C == 0xb7 ? 0xfa : '?';
    }

    struct FCell { int32 Glyph = ' '; uint8 Attr = Field; bool bWideLeft = false; };
    struct FGrid
    {
        explicit FGrid(const FFrontRoomsOfficeTerminalLocaleFace* InLocaleFace) : LocaleFace(InLocaleFace) {}

        const FFrontRoomsOfficeTerminalLocaleFace* LocaleFace;
        FCell Cells[Rows][Cols];

        void At(int32 Col, int32 Row, int32 C, uint8 Attr)
        {
            if (Row >= 0 && Row < Rows && Col >= 0 && Col < Cols) Cells[Row][Col] = {C, Attr};
        }

        void Fill(int32 Col, int32 Row, int32 Count, int32 C, uint8 Attr)
        {
            for (int32 Index = 0; Index < Count; ++Index) At(Col + Index, Row, C, Attr);
        }

        /** Count is in cells; a full-width character that does not fit whole ends the line before it. */
        void Put(int32 Col, int32 Row, FStringView Words, uint8 Attr, int32 Count = Cols)
        {
            int32 Used = 0;
            for (const TCHAR C : Words)
            {
                const int32 Width = CellWidth(C);
                if (Used + Width > Count || Col + Used + Width > Cols) break;
                const bool bWide = LocaleFace && LocaleFace->Wide.Contains(C);
                const int32 Slot = Glyph(C, LocaleFace);
                At(Col + Used, Row, Slot, Attr);
                if (Width == 2) At(Col + Used + 1, Row, bWide ? Slot + 1 : ' ', Attr);
                Cells[Row][Col + Used].bWideLeft = bWide;
                Used += Width;
            }
        }

        void Right(int32 Last, int32 Row, const FString& Words, uint8 Attr) { Put(Last - CellWidth(Words) + 1, Row, Words, Attr); }

        void Box(int32 Left, int32 Right, int32 Top, int32 Bottom)
        {
            Fill(Left + 1, Top, Right - Left - 1, 0xc4, Field);
            Fill(Left + 1, Bottom, Right - Left - 1, 0xc4, Field);
            At(Left, Top, 0xda, Field); At(Right, Top, 0xbf, Field);
            At(Left, Bottom, 0xc0, Field); At(Right, Bottom, 0xd9, Field);
            for (int32 Y = Top + 1; Y < Bottom; ++Y)
            {
                At(Left, Y, 0xb3, Field);
                At(Right, Y, 0xb3, Field);
            }
        }
    };

    struct FBlockFace { int32 Band, Width, Height; };
    bool BlockPixel(const TArray<uint8>& Face, int32 Top, TCHAR C, int32 X, int32 Y)
    {
        const int32 Index = FChar::ToUpper(C) - ' ';
        return Index >= 0 && Index < 64 &&
            Face[(Top + (Index / 16) * 8 + Y) * AtlasWidth + (Index % 16) * 8 + X] != 0;
    }

    FBlockFace BlockFace(const TArray<uint8>& Face, int32 Top)
    {
        FBlockFace Result{Top, 1, 1};
        for (TCHAR C = '!'; C <= '_'; ++C)
            for (int32 Y = 0; Y < 8; ++Y)
                for (int32 X = 0; X < 8; ++X)
                    if (BlockPixel(Face, Top, C, X, Y))
                    {
                        Result.Width = FMath::Max(Result.Width, X + 1);
                        Result.Height = FMath::Max(Result.Height, Y + 1);
                    }
        return Result;
    }

    void BlockText(FGrid& Grid, const TArray<uint8>& Face, const FBlockFace& Block,
        const FFrontRoomsOfficeTerminalLocaleFace* Local, const FFrontRoomsOfficeTerminalLocaleFace::FBand* Band,
        const FString& Text, int32 Row, uint8 Attr)
    {
        const auto FindHalf = [Band](TCHAR Character) -> const FIntPoint*
        {
            if (!Band) return nullptr;
            if (const auto* Origin = Band->Origins.Find(Character)) return Origin;
            const auto Upper = frontrooms::migration::terminalMemo::detail::Upper(static_cast<char16_t>(Character));
            return Band->Origins.Find(static_cast<TCHAR>(Upper));
        };
        // In half-block type a space advances half a letter.
        const auto Advance = [&](TCHAR Character)
        {
            return !FindHalf(Character) ? 2 * Block.Width : Character == ' ' ? (Band->CellSize.X + 1) / 2 : Band->CellSize.X;
        };
        int32 Width = 0, Fit = 0, Gap = 0;
        for (TCHAR Character : Text)
        {
            const bool bHalf = FindHalf(Character) != nullptr;
            const int32 Next = Width + Gap + Advance(Character);
            if (Next > Cols) break;
            Width = Next;
            Gap = bHalf ? 1 : 2;
            ++Fit;
        }
        // Words too long for the block type stand whole in plain type.
        if (Fit < Text.Len())
        {
            Grid.Put(FMath::Max(0, (Cols - CellWidth(Text)) / 2), Row + (FMath::Max(1, Block.Height) - 1) / 2, Text, Attr);
            return;
        }

        int32 Left = (Cols - Width) / 2;
        for (int32 Index = 0; Index < Fit; ++Index)
        {
            const TCHAR Character = Text[Index];
            if (const auto* Origin = FindHalf(Character))
            {
                for (int32 Y = 0; Y < Band->CellSize.Y; Y += 2)
                    for (int32 X = 0; X < Band->CellSize.X; ++X)
                    {
                        const int32 Pixel = (Origin->Y + Y) * AtlasWidth + Origin->X + X;
                        const bool bUpper = Local->Pixels[Pixel] != 0;
                        const bool bLower = Y + 1 < Band->CellSize.Y && Local->Pixels[Pixel + AtlasWidth] != 0;
                        if (bUpper || bLower)
                            Grid.At(Left + X, Row + Y / 2, bUpper && bLower ? 0xdb : bUpper ? 0xdf : 0xdc, Attr);
                    }
                Left += Advance(Character) + 1;
            }
            else
            {
                for (int32 Y = 0; Y < Block.Height; ++Y)
                    for (int32 X = 0; X < Block.Width; ++X)
                        if (BlockPixel(Face, Block.Band, Character, X, Y))
                            Grid.Fill(Left + X * 2, Row + Y, 2, 0xdb, Attr);
                Left += Block.Width * 2 + 2;
            }
        }
    }

    enum class ELine { Rule, Blank, Label, Body };
    struct FLine { ELine Kind; FString Label, Value; };
    TArray<FLine> MemoLines(const FObject& Memo, const FExpand& Expand)
    {
        TArray<FLine> Result;
        Result.Add({ELine::Rule, {}, {}});
        for (const auto& Value : Array(Memo, TEXT("head")))
        {
            const auto Row = Value->AsObject();
            Result.Add({ELine::Label, Expand(Text(Row, TEXT("label"))), Expand(Text(Row, TEXT("value")))});
        }
        Result.Add({ELine::Rule, {}, {}});
        Result.Add({ELine::Blank, {}, {}});
        for (const auto& Value : Array(Memo, TEXT("body")))
        {
            FString Sentence = Expand(Value->AsString());
            if (Sentence.IsEmpty()) Result.Add({ELine::Blank, {}, {}});
            while (!Sentence.IsEmpty())
            {
                // At its last space within the width; a line without one after the last character that fits.
                int32 Cut = 0;
                for (int32 Used = 0; Cut < Sentence.Len(); ++Cut)
                    if (Used += CellWidth(Sentence[Cut]); Used > RuleWidth) break;
                if (Cut < Sentence.Len())
                    for (int32 Space = Cut; Space > 0; --Space)
                        if (Sentence[Space] == ' ') { Cut = Space; break; }
                Result.Add({ELine::Body, {}, Sentence.Left(Cut).TrimEnd()});
                Sentence = Sentence.Mid(Cut).TrimStart();
            }
        }
        if (const FString Sign = Expand(Text(Memo, TEXT("sign"))); !Sign.IsEmpty())
        {
            Result.Add({ELine::Blank, {}, {}});
            Result.Add({ELine::Body, {}, Sign});
        }
        return Result;
    }

    FString KeyName(EFrontRoomsTerminalKeys Keys, const FString& UseKey, const FString& Action)
    {
        const bool bMac = Keys == EFrontRoomsTerminalKeys::Mac, bPlayStation = Keys == EFrontRoomsTerminalKeys::PlayStation;
        const bool bPad = bPlayStation || Keys == EFrontRoomsTerminalKeys::Pad;
        // Neither a Mac's keyboard nor a tablet's is sure to have PgUp, PgDn and a plain row of F keys, and the tablet's may lack Esc too.
        const bool bHandheld = Keys == EFrontRoomsTerminalKeys::Handheld, bShort = bMac || bHandheld;
        if (Action == TEXT("Move")) return bPad ? TEXT("D-pad \u2191\u2193") : TEXT("\u2191 \u2193");
        if (Action == TEXT("Side")) return bPad ? TEXT("D-pad \u2190\u2192") : TEXT("\u2190 \u2192");
        if (Action == TEXT("Select")) return bPlayStation ? TEXT("CROSS") : bPad ? TEXT("A") : bMac ? TEXT("Return") : TEXT("Enter");
        if (Action == TEXT("Page")) return bPlayStation ? TEXT("L1/R1") : bPad ? TEXT("LB/RB") : bShort ? TEXT("\u2190/\u2192") : TEXT("PgUp/PgDn");
        if (Action == TEXT("Cancel")) return bPlayStation ? TEXT("CIRCLE") : bPad ? TEXT("B") : bHandheld ? TEXT("Bksp") : TEXT("Esc");
        if (Action == TEXT("Exit")) return bPlayStation ? FString(TEXT("SQUARE")) : bPad ? FString(TEXT("X")) : bShort ? UseKey : FString(TEXT("F3"));
        return Action == TEXT("Help") && !bPad && !bShort ? TEXT("F1") : TEXT("");
    }

    /** What an action is called here: by the period's keyboard, or on a touch screen by the gesture or the key that does it. */
    struct FNames
    {
        FNames(EFrontRoomsTerminalKeys InKeys, const FString& InUseKey, const FObject& InWords, FStringView Language,
            const FFrontRoomsOfficeTerminalLocaleFace* Face) : Keys(InKeys), UseKey(InUseKey), Words(InWords)
        {
            if (Keys != EFrontRoomsTerminalKeys::Touch) return;
            // The way out is the button beside the picture, in its own word where the face has the letters.
            Back = FrontRoomsPhoneText::Translate(TEXTVIEW("BACK"), Language);
            for (const TCHAR C : Back)
                if (Glyph(C, Face) == '?')
                {
                    Back = Word(TEXT("back"), TEXT("BACK"));
                    break;
                }
        }

        FString operator()(const FString& Action) const
        {
            if (Keys != EFrontRoomsTerminalKeys::Touch) return KeyName(Keys, UseKey, Action);
            if (Action == TEXT("Move")) return Word(TEXT("tapItem"), TEXT("Tap an item"));
            if (Action == TEXT("Select")) return Word(TEXT("tapAgain"), TEXT("Tap it again"));
            if (Action == TEXT("Page")) return Word(TEXT("swipe"), TEXT("Swipe"));
            if (Action == TEXT("Cancel")) return Word(TEXT("softCancel"), TEXT("Cancel"));
            if (Action == TEXT("Help")) return Word(TEXT("softHelp"), TEXT("Help"));
            return Action == TEXT("Exit") ? Back : FString();
        }

    private:
        EFrontRoomsTerminalKeys Keys;
        FString UseKey;
        FObject Words;
        FString Back;

        FString Word(const TCHAR* Name, const TCHAR* English) const
        {
            const FString Own = Text(Words, Name);
            return Own.IsEmpty() ? FString(English) : Own;
        }
    };

    struct FSoftKey { FString Label; int32 Col; Verb Pressed; };
    TArray<FSoftKey, TInlineAllocator<3>> SoftKeys(Panel Current, const FObject& Words)
    {
        struct FEntry { const TCHAR* Word; Verb Pressed; };
        static constexpr FEntry Select{TEXT("softSelect"), Verb::Select}, Cancel{TEXT("softCancel"), Verb::Cancel}, Help{TEXT("softHelp"), Verb::Help};
        static const TArray<FEntry, TInlineAllocator<3>> Entries[] = {{Select, Help}, {Cancel, Help}, {Select, Cancel, Help}, {Cancel}};
        TArray<FSoftKey, TInlineAllocator<3>> Keys;
        int32 Col = 1;
        for (const FEntry& Entry : Entries[static_cast<uint8>(Current)])
        {
            FString Label = TEXT(" ") + Text(Words, Entry.Word) + TEXT(" ");
            const int32 Cells = CellWidth(Label);
            if (Col + Cells > 79) break;
            Keys.Add({MoveTemp(Label), Col, Entry.Pressed});
            Col += Cells + 2;
        }
        return Keys;
    }

    void Footer(FGrid& Grid, Panel Current, const FObject& Words, const FNames& Names, bool bSoftKeys)
    {
        if (bSoftKeys)
        {
            for (const FSoftKey& Key : SoftKeys(Current, Words)) Grid.Put(Key.Col, 24, Key.Label, Bar);
            return;
        }
        const TCHAR* Actions[][4] = {{TEXT("Help"), TEXT("Select"), TEXT("Exit"), nullptr},
            {TEXT("Help"), TEXT("Cancel"), TEXT("Exit"), TEXT("Page")}, {TEXT("Help"), TEXT("Select"), TEXT("Cancel"), TEXT("Exit")},
            {TEXT("Cancel"), TEXT("Exit"), nullptr, nullptr}};
        int32 Col = 1;
        for (const TCHAR* Action : Actions[static_cast<uint8>(Current)])
        {
            if (!Action) break;
            const FString Key = Names(Action);
            if (Key.IsEmpty()) continue;
            const FString Label = FString(TEXT("=")) + Text(Words, *FString(Action).ToLower());
            Grid.Put(Col, 24, Key, Bright);
            Grid.Put(Col + Key.Len(), 24, Label, Field);
            Col += Key.Len() + CellWidth(Label) + 2;
        }
    }

    void More(FGrid& Grid, const FObject& Words, bool bUp, bool bDown)
    {
        if (!bUp && !bDown) return;
        Grid.Right(78, 2, Text(Words, TEXT("more")) + (bUp && bDown ? TEXT(" - +") : bUp ? TEXT(" -") : TEXT(" +")), Bright);
    }

    /** The menu's lines: two rows apart, or one where there are many, so that the big words above them keep their place. */
    struct FMenu
    {
        explicit FMenu(int32 InCount) : Count(InCount), Spacing(InCount <= 4 ? 2 : 1), Top(FMath::Clamp(BodyBottom - (Count - 1) * Spacing, BodyTop, 16)) {}
        int32 Row(int32 Item) const { return Top + Item * Spacing; }

        static constexpr int32 Left = 10, Across = 60;
        int32 Count, Spacing, Top;
    };

    void DrawMain(FGrid& Grid, const TArray<uint8>& Face, const FObject& Content, const State& Machine, const FExpand& Expand, FString& Message)
    {
        const auto Main = Object(Content, TEXT("main"));
        const auto& Memos = Array(Content, TEXT("memos"));
        const auto Head = BlockFace(Face, 256), Second = BlockFace(Face, 288);
        const FMenu Menu(Memos.Num() + 2);
        const int32 HeadBottom = 2 + Head.Height;
        const int32 SecondTop = FMath::Max(HeadBottom, FMath::Min(HeadBottom + 1, Menu.Top - 1 - Second.Height));
        const auto* Local = Grid.LocaleFace;
        BlockText(Grid, Face, Head, Local, Local ? &Local->Headline : nullptr,
            Expand(Text(Main, TEXT("headline"))), 2, Bright);
        BlockText(Grid, Face, Second, Local, Local ? &Local->Second : nullptr,
            Expand(Text(Main, Machine.Unread() > 0 ? TEXT("second") : TEXT("secondNone"))), SecondTop, Field);
        for (int32 I = 0; I < Menu.Count; ++I)
        {
            const int32 Row = Menu.Row(I);
            const uint8 Color = Machine.Selected() == I ? Bar : Field;
            if (Color == Bar) Grid.Fill(FMenu::Left, Row, FMenu::Across, ' ', Color);
            if (I < Memos.Num())
            {
                const auto Memo = Memos[I]->AsObject();
                const FString Date = Expand(Text(Memo, TEXT("date")));
                if (!Machine.WasRead(I)) Grid.At(11, Row, 0xfe, Color);
                Grid.Put(13, Row, Expand(Text(Memo, TEXT("index"))), Color, FMath::Max(0, 54 - CellWidth(Date)));
                Grid.Right(67, Row, Date, Color);
                if (Machine.Selected() == I) Message = Expand(Text(Memo, TEXT("message")));
            }
            else
            {
                const bool bList = I == Memos.Num();
                Grid.Put(13, Row, Expand(Text(Main, bList ? TEXT("listItem") : TEXT("helpItem"))), Color);
                if (Machine.Selected() == I) Message = Expand(Text(Main, bList ? TEXT("listMessage") : TEXT("helpMessage")));
            }
        }
    }

    void DrawDoc(FGrid& Grid, const FObject& Content, const State& Machine, const FExpand& Expand)
    {
        const auto Words = Object(Content, TEXT("words"));
        const auto& Memos = Array(Content, TEXT("memos"));
        const auto Lines = MemoLines(Memos[Machine.Memo()]->AsObject(), Expand);
        const int32 First = FMath::Clamp(Machine.Scroll(), 0, FMath::Max(0, Lines.Num() - State::BodyRows));
        Grid.Put(TextCol, 2, Expand(Text(Words, TEXT("memoOf"))), Bright);
        More(Grid, Words, First > 0, First + State::BodyRows < Lines.Num());
        for (int32 Row = 0; Row < State::BodyRows && First + Row < Lines.Num(); ++Row)
        {
            const auto& Line = Lines[First + Row];
            if (Line.Kind == ELine::Rule) Grid.Fill(TextCol, BodyTop + Row, RuleWidth, 0xc4, Field);
            if (Line.Kind == ELine::Body) Grid.Put(TextCol, BodyTop + Row, Line.Value, Field, RuleWidth);
            if (Line.Kind == ELine::Label)
            {
                Grid.Put(TextCol, BodyTop + Row, Line.Label, Bright, ValueCol - TextCol - 1);
                Grid.Put(ValueCol, BodyTop + Row, Line.Value, Field, BoxRight + 1 - ValueCol);
            }
        }
    }

    void DrawList(FGrid& Grid, const FObject& Content, const State& Machine, const FExpand& Expand, FString& Message)
    {
        const auto List = Object(Content, TEXT("list"));
        const auto& Jobs = Array(List, TEXT("jobs"));
        const auto& Columns = Array(List, TEXT("columns"));
        const int32 Count = FMath::Min(Jobs.Num(), MaxJobs);
        constexpr int32 Positions[] = {4, 10, 44, 54, 62}, Widths[] = {5, 33, 9, 7, 15};
        const TCHAR* Fields[] = {TEXT("job"), TEXT("document"), TEXT("owner"), TEXT("pages"), TEXT("status")};
        Grid.Put(TextCol, 2, Expand(Text(List, TEXT("heading"))), Bright, RuleWidth);
        Grid.Box(2, BoxRight, TableTop, TableTop + 4 + Count);
        Grid.At(2, TableTop + 2, 0xc3, Field);
        Grid.Fill(3, TableTop + 2, BoxRight - 3, 0xc4, Field);
        Grid.At(BoxRight, TableTop + 2, 0xb4, Field);
        for (int32 I = 0; I < UE_ARRAY_COUNT(Positions) && I < Columns.Num(); ++I)
            Grid.Put(Positions[I], TableTop + 1, Expand(Columns[I]->AsString()), Bright, Widths[I]);
        for (int32 I = 0; I < Count; ++I)
        {
            const auto Job = Jobs[I]->AsObject();
            const int32 Row = TableTop + 3 + I;
            const uint8 Color = Machine.ListSelected() == I ? Bar : Field;
            if (Color == Bar)
            {
                Message = Expand(Text(Job, TEXT("message")));
                Grid.Fill(3, Row, BoxRight - 3, ' ', Color);
            }
            for (int32 J = 0; J < UE_ARRAY_COUNT(Positions); ++J)
                Grid.Put(Positions[J], Row, Expand(Text(Job, Fields[J])), Color, Widths[J]);
        }
    }

    /** The help's lines for what has a name here: on a touch screen nothing moves sideways. */
    TArray<FObject> HelpLines(const FObject& Content, const FNames& Names)
    {
        TArray<FObject> Lines;
        for (const auto& Value : Array(Object(Content, TEXT("help")), TEXT("rows")))
            if (const auto Line = Value->AsObject(); !Names(Text(Line, TEXT("action"))).IsEmpty()) Lines.Add(Line);
        return Lines;
    }

    void DrawHelp(FGrid& Grid, const FObject& Content, const State& Machine, const FExpand& Expand, const FNames& Names)
    {
        const auto Help = Object(Content, TEXT("help"));
        const auto HelpRows = HelpLines(Content, Names);
        const int32 Start = Machine.HelpScroll();
        const int32 Count = FMath::Min(State::HelpView, HelpRows.Num() - Start);
        constexpr int32 KeyCol = 4;
        int32 KeyWidth = 11, TextWidth = 0;
        Grid.Put(TextCol, 2, Expand(Text(Help, TEXT("heading"))), Bright, RuleWidth);
        More(Grid, Object(Content, TEXT("words")), Start > 0, Start + Count < HelpRows.Num());
        for (int32 I = 0; I < Count; ++I)
        {
            const auto& Row = HelpRows[Start + I];
            KeyWidth = FMath::Max(KeyWidth, CellWidth(Names(Text(Row, TEXT("action")))));
            TextWidth = FMath::Max(TextWidth, CellWidth(Expand(Text(Row, TEXT("text")))));
        }
        const int32 DescriptionCol = FMath::Max(16, KeyCol + KeyWidth + 1);
        const int32 Last = FMath::Clamp(DescriptionCol + TextWidth + 1, 59, BoxRight);
        Grid.Box(2, Last, TableTop, TableTop + Count + 2);
        for (int32 I = 0; I < Count; ++I)
        {
            const auto& Row = HelpRows[Start + I];
            Grid.Put(KeyCol, TableTop + 1 + I, Names(Text(Row, TEXT("action"))), Bright, DescriptionCol - KeyCol - 1);
            Grid.Put(DescriptionCol, TableTop + 1 + I, Expand(Text(Row, TEXT("text"))), Field, Last - DescriptionCol);
        }
    }
}

TSharedPtr<FFrontRoomsOfficeTerminalProgram> FFrontRoomsOfficeTerminalProgram::Load(int32 ContentKey, FString& Error)
{
    Error.Reset();
    const FString Directory = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Terminal");
    auto Program = MakeShared<FFrontRoomsOfficeTerminalProgram>();
    // The offices' pages, and the two sets of the terminal in floor 1's reception: before the visitor signs in, and after.
    const bool bReception = ContentKey == 20 || ContentKey == 21;
    Program->Source = bReception || (ContentKey >= 1 && ContentKey <= 3) ? FString::Printf(TEXT("terminal_%d"), ContentKey) : TEXT("interoffice");
    const FString JsonPath = Directory / (Program->Source + TEXT(".json"));
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *JsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Program->Content) ||
        Text(Program->Content, TEXT("program")).IsEmpty() ||
        (bReception ? Array(Program->Content, TEXT("memos")).IsEmpty() : Array(Program->Content, TEXT("memos")).Num() != 2))
    {
        Error = FString::Printf(TEXT("Authored terminal data is unavailable at %s."), *JsonPath);
        return nullptr;
    }
    if (!FFileHelper::LoadFileToArray(Program->Face, *(Directory / TEXT("TerminalFace.bin"))) ||
        Program->Face.Num() != AtlasWidth * AtlasHeight)
    {
        Error = TEXT("The authored terminal bitmap face is unavailable.");
        return nullptr;
    }
    return Program;
}

bool FFrontRoomsOfficeTerminalProgram::NeedsDisplayLanguage(FStringView Language) const
{
    return !DisplayLocale(Language).Equals(RequestedLanguage, ESearchCase::CaseSensitive);
}

bool FFrontRoomsOfficeTerminalProgram::SetDisplayLanguage(FStringView Language)
{
    if (!NeedsDisplayLanguage(Language)) return false;
    RequestedLanguage = DisplayLocale(Language);
    TSharedPtr<const FFrontRoomsOfficeTerminalLocaleFace> NewFace;
    FObject NewContent;
    if (RequestedLanguage != TEXT("en"))
    {
        NewFace = ReadLocaleFace(RequestedLanguage);
        if (NewFace)
        {
            NewContent = LoadLocaleContent(Source, RequestedLanguage);
            if (Text(NewContent, TEXT("program")).IsEmpty() ||
                Array(NewContent, TEXT("memos")).Num() != Array(Content, TEXT("memos")).Num())
            {
                NewContent.Reset();
                NewFace.Reset();
            }
        }
    }
    if (LocaleFace == NewFace) return false;
    LocaleFace = MoveTemp(NewFace);
    LocaleContent = MoveTemp(NewContent);
    ScreenLanguage = LocaleFace ? RequestedLanguage : FString(TEXT("en"));
    return true;
}

frontrooms::migration::terminal::Shape FFrontRoomsOfficeTerminalProgram::GetShape(FDateTime Now) const
{
    const auto& Words = LocaleContent ? LocaleContent : Content;
    Shape Result;
    const FExpand Expand{Now, ScreenLanguage, Text(Words, TEXT("program")), GameWords};
    for (const auto& Memo : Array(Words, TEXT("memos")))
        Result.memoMaxScroll.push_back(FMath::Max(0, MemoLines(Memo->AsObject(), Expand).Num() - State::BodyRows));
    Result.printJobs = FMath::Min(Array(Object(Words, TEXT("list")), TEXT("jobs")).Num(), MaxJobs);
    Result.helpRows = HelpLines(Words, FNames(Keys, UseKey, Object(Words, TEXT("words")), ScreenLanguage, LocaleFace.Get())).Num();
    return Result;
}

Spot FFrontRoomsOfficeTerminalProgram::At(const State& Machine, int32 Column, int32 Row) const
{
    const auto& Words = LocaleContent ? LocaleContent : Content;
    const auto Current = Machine.CurrentPanel();
    if (HasSoftKeys() && (Row == 24 || Row == 23))      // The keys reach into the row above them.
    {
        for (const FSoftKey& Key : SoftKeys(Current, Object(Words, TEXT("words"))))
            if (Column >= Key.Col && Column < Key.Col + CellWidth(Key.Label)) return {Key.Pressed};
        return {};
    }
    if (Current == Panel::Main && Column >= FMenu::Left && Column < FMenu::Left + FMenu::Across)
    {
        const FMenu Menu(Machine.MemoCount() + 2);
        for (int32 Item = 0; Item < Menu.Count; ++Item)
            if (Row >= Menu.Row(Item) && Row < Menu.Row(Item) + Menu.Spacing) return {{}, Item};
    }
    if (Current == Panel::List && Column > 2 && Column < BoxRight)
    {
        const int32 Jobs = FMath::Min(Array(Object(Words, TEXT("list")), TEXT("jobs")).Num(), MaxJobs);
        if (const int32 Job = Row - (TableTop + 3); Job >= 0 && Job < Jobs) return {{}, Job};
    }
    return {};
}

void FFrontRoomsOfficeTerminalProgram::Raster(const State& Machine, FDateTime Now, TArray<FColor>& Output) const
{
    const auto& Words = LocaleContent ? LocaleContent : Content;
    const FExpand Expand{Now, ScreenLanguage, Text(Words, TEXT("program")), GameWords, Machine.Unread(), Machine.Memo() + 1, Machine.MemoCount()};
    const auto Current = Machine.CurrentPanel();
    const TCHAR* Names[] = {TEXT("main"), TEXT("doc"), TEXT("list"), TEXT("help")};
    const FString PanelTitle = Expand(Text(Object(Words, TEXT("titles")), Names[static_cast<uint8>(Current)]));
    FGrid Grid(LocaleFace.Get());
    Grid.Fill(0, 0, Cols, ' ', Title);
    Grid.Put(1, 0, Expand(Expand.Program), Title);
    Grid.Put((Cols - CellWidth(PanelTitle)) / 2, 0, PanelTitle, Title);
    Grid.Right(78, 0, Clock(Now), Title);
    FString Message;
    const FNames KeyNames(Keys, UseKey, Object(Words, TEXT("words")), ScreenLanguage, LocaleFace.Get());
    switch (Current)
    {
    case Panel::Main: DrawMain(Grid, Face, Words, Machine, Expand, Message); break;
    case Panel::Doc: DrawDoc(Grid, Words, Machine, Expand); break;
    case Panel::List: DrawList(Grid, Words, Machine, Expand, Message); break;
    case Panel::Help: DrawHelp(Grid, Words, Machine, Expand, KeyNames); break;
    }
    if (const auto Refusal = Machine.CurrentRefusal())
    {
        const TCHAR* Fields[] = {TEXT("notAuthorized"), TEXT("topOfData"), TEXT("bottomOfData")};
        Message = Expand(Text(Object(Words, TEXT("refusals")), Fields[static_cast<uint8>(*Refusal)]));
    }
    Grid.Put(TextCol, 23, Message, Bright, 77);
    Footer(Grid, Current, Object(Words, TEXT("words")), KeyNames, HasSoftKeys());

    Output.SetNumUninitialized(Width * Height);
    for (int32 Row = 0; Row < Rows; ++Row)
        for (int32 Col = 0; Col < Cols; ++Col)
        {
            const FCell Cell = Grid.Cells[Row][Col];
            const int32 Slot = Cell.Glyph >= 256 ? Cell.Glyph - 256 : Cell.Glyph;
            const auto& Pixels = Cell.Glyph >= 256 ? LocaleFace->Pixels : Face;
            const int32 FaceX = (Slot % 16) * 8, FaceY = (Slot / 16) * 16;
            const bool bRepeat = Cell.Glyph >= 0xc0 && Cell.Glyph <= 0xdf;
            for (int32 Y = 0; Y < 16; ++Y)
                for (int32 X = 0; X < 9; ++X)
                {
                    const int32 Dot = Cell.bWideLeft ? X - 1 : X;       // A full-width letter stands in the middle of its two cells.
                    const bool bInk = Dot >= 0 && (Dot < 8 || bRepeat) &&
                        Pixels[(FaceY + Y) * AtlasWidth + FaceX + FMath::Min(Dot, 7)] != 0;
                    Output[(Row * 16 + Y) * Width + Col * 9 + X] = Vga[bInk ? Cell.Attr & 15 : Cell.Attr >> 4];
                }
        }
}

FFrontRoomsPhoneDocument FFrontRoomsOfficeTerminalProgram::BuildPhoneMemo(
    int32 Index, int32 Floor, FDateTime Now, FStringView Language) const
{
    using namespace frontrooms::migration::terminalMemo;
    FFrontRoomsPhoneDocument Result;
    FObject Words = Content;
    auto EffectiveLanguage = FrontRoomsPhoneCjk::ToUtf16(Language);
    if (HasLocalizedWords(EffectiveLanguage))
    {
        const auto Translated = LoadLocaleContent(Source, Language);
        const auto& LocalizedMemos = Array(Translated, TEXT("memos"));
        if (LocalizedMemos.IsValidIndex(Index) && LocalizedMemos[Index]->AsObject()) Words = Translated;
    }
    if (Words == Content) EffectiveLanguage = u"en";

    const auto& Memos = Array(Words, TEXT("memos"));
    if (!Memos.IsValidIndex(Index)) return Result;
    const auto Memo = Memos[Index]->AsObject();
    if (!Memo) return Result;
    const Tokens MemoTokens({Now.GetMonth(), Now.GetDay(), Now.GetHour(), Now.GetMinute()},
        EffectiveLanguage, FrontRoomsPhoneCjk::ToUtf16(Text(Words, TEXT("program"))));
    const FString WordLanguage = Words == Content ? FString(TEXT("en")) : FString(Language);
    const auto Expand = [&](FString Value) { return PutGameWords(ExpandTokens(MemoTokens, MoveTemp(Value)), GameWords, WordLanguage); };
    const auto& Head = Array(Memo, TEXT("head"));
    const auto& Body = Array(Memo, TEXT("body"));
    const auto At = [&](int32 Line) { return Head.IsValidIndex(Line) ? Expand(Text(Head[Line]->AsObject(), TEXT("value"))) : FString(); };
    const FString From = At(0), Subject = At(3);
    const TCHAR* Joiner = TEXT(" \u00b7 ");
    Result.Id = FString::Printf(TEXT("memo:%s:%d"), *Source, Index);
    Result.Title = From + (!From.IsEmpty() && !Subject.IsEmpty() ? Joiner : TEXT("")) + Subject;
    Result.Floor = Floor;
    TArray<FString> Lines;
    for (const auto& Value : Head)
    {
        const auto Row = Value->AsObject();
        Lines.Add(Expand(Text(Row, TEXT("label"))) + TEXT(" ") + Expand(Text(Row, TEXT("value"))));
    }
    Lines.Emplace();
    for (const auto& Value : Body) Lines.Add(Expand(Value->AsString()));
    const FString Sign = Expand(Text(Memo, TEXT("sign")));
    if (!Sign.IsEmpty()) { Lines.Emplace(); Lines.Add(Sign); }
    Result.Body = FString::Join(Lines, TEXT("\n"));
    const bool bNoNotes = Source == TEXT("terminal_20") || Source == TEXT("terminal_21");
    const int32 Notes = bNoNotes ? INDEX_NONE : Source == TEXT("terminal_1") ? (Index == 0 ? 4 : 1) : (Index == 0 ? 3 : 0);
    if (Body.IsValidIndex(Notes) && !Body[Notes]->AsString().IsEmpty())
        Result.Note = (Sign.IsEmpty() ? FString() : Sign + Joiner) + Expand(Body[Notes]->AsString());
    return Result;
}
