#include "FrontRoomsPhoneVisuals.h"

#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneLcdOptics.h"
#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisitorFace.h"
#include "../../../UnrealCore/FrontRoomsPhoneCjkWrap.hpp"
#include "FrontRoomsPhoneHeldLcd.h"
#include "Engine/Texture2D.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"
#include "RHITypes.h"

namespace
{
#include "FrontRoomsPhoneRaster.inl"

    constexpr int32 LcdWidth = 144;
    constexpr int32 LcdHeight = 192;
    constexpr int32 MatrixTop = 14;
    constexpr int32 SoftKeyY = LcdHeight - 15;
    constexpr int32 TextAdvance = 6;
    constexpr int32 LinePitch = 14;
    constexpr int32 ListBottom = SoftKeyY - 2;



    TArray<FString> ScreenWrap(const FString& Text, int32 Width, int32 Type, FStringView Language, bool bLabel = false)
    {
        using namespace frontrooms::migration;
        const auto Words = FrontRoomsPhoneCjk::ToUtf16(Text);
        const auto Code = FrontRoomsPhoneCjk::ToUtf16(Language);
        const auto Parts = [&]
        {
            if (!FrontRoomsPhoneCjk::Supports(Language))
                return phoneVisitor::Wrap(Words, Width, Type, Code, FrontRoomsPhoneVisitor::Hyphens(), bLabel);
            const auto& Face = FrontRoomsPhoneCjk::Read(Language);
            return bLabel ? phoneCjk::WrapCjkLabel(Words, Width, Type, Code, Face)
                : phoneCjk::WrapCjkLines(Words, Width, Type, Code, Face);
        }();
        TArray<FString> Lines;
        Lines.Reserve(static_cast<int32>(Parts.size()));
        for (const auto& Line : Parts)
        {
            if (Line.empty())
            {
                Lines.AddDefaulted();
                continue;
            }
            TArray<UTF16CHAR, TInlineAllocator<128>> Utf16;
            Utf16.Reserve(static_cast<int32>(Line.size()));
            for (const char16_t Unit : Line) Utf16.Add(static_cast<UTF16CHAR>(Unit));
            const auto Render = StringCast<TCHAR>(Utf16.GetData(), Utf16.Num());
            Lines.Emplace(Render.Length(), Render.Get());
        }
        return Lines;
    }

    int32 TextDots(FStringView Text, int32 TypeScale, const frontrooms::migration::phoneCjk::Face* Face)
    {
        const auto Units = FrontRoomsPhoneCjk::ToUtf16(Text);
        if (Face) return Face->WidthDots(Units, TypeScale);
        return frontrooms::migration::phoneVisitor::WidthDots(Units, TypeScale);
    }

    bool UsesOriginalEnglishKeys(int32 Type, FStringView Language)
    {
        return Type == 1 && (Language.IsEmpty() || Language.Equals(TEXT("en"), ESearchCase::CaseSensitive));
    }

    enum class EKeyArt : uint8 { Icons, Words, Both };

    struct FSoftKey
    {
        FString Text;
        const FPhoneIcon* Icon = nullptr;
        int32 Words = 0, Width = 0;
    };

    struct FSoftKeys
    {
        TArray<FSoftKey, TInlineAllocator<3>> Keys;
        EKeyArt Art = EKeyArt::Icons;
    };

    FSoftKeys MakeKeys(int32 Type, FStringView Language, bool bBack)
    {
        const TCHAR* Labels[] = {TEXT("MAP"), TEXT("NOTES"), TEXT("DOCS")};
        const FPhoneIcon* Images[] = {&Icon_k_map, &Icon_k_notes, &Icon_k_docs};
        const auto* Face = FrontRoomsPhoneCjk::Supports(Language) ? &FrontRoomsPhoneCjk::Read(Language) : nullptr;
        const int32 Count = bBack ? 1 : 3;
        const int32 Available = LcdWidth - Count + 1;
        const int32 Equal = Available / Count;
        FSoftKeys Result;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            FString Title = FrontRoomsPhoneText::Translate(bBack ? TEXT("BACK") : Labels[Index], Language);
            const int32 Words = TextDots(Title, Type, Face);
            Result.Keys.Add({MoveTemp(Title), bBack ? &Icon_k_back : Images[Index],
                Words, Index < Count - 1 ? Equal : Available - Equal * (Count - 1)});
        }

        for (const auto Art : {EKeyArt::Both, EKeyArt::Words})
        {
            const int32 Extra = Art == EKeyArt::Both ? 11 * Type : 0;
            int32 Used = 0;
            bool bAllFit = true;
            for (const FSoftKey& Key : Result.Keys)
            {
                Used += Key.Words + Extra;
                bAllFit &= Key.Words + Extra <= Equal - 4 * Type;
            }
            if (bAllFit)
            {
                Result.Art = Art;
                break;
            }
            if (Used + 4 * Type * Count <= Available)
            {
                const int32 Spare = Available - Used;
                for (FSoftKey& Key : Result.Keys) Key.Width = Key.Words + Extra + Spare / Count;
                Result.Keys.Last().Width += Spare % Count;
                Result.Art = Art;
                break;
            }
        }
        return Result;
    }

    FString ReaderTitle(const FFrontRoomsPhoneDocument& Document, FStringView Language)
    {
        return Document.Title.IsEmpty() ? FrontRoomsPhoneText::Translate(TEXT("UNTITLED"), Language) : Document.Title;
    }

    FString ReaderPlace(const FFrontRoomsPhoneDocument& Document, FStringView Language)
    {
        if (!Document.Place.IsEmpty()) return Document.Place;
        FString Place = FrontRoomsPhoneText::FloorLabel(Document.Floor, Language);
        if (!Document.RoomName.IsEmpty())
            Place += FString(TEXT(" \u00b7 ")) + FrontRoomsPhoneText::Translate(Document.RoomName, Language);
        return Place;
    }

    int32 MemoTop(const FFrontRoomsPhoneDocument& Document, int32 ScreenTop, FStringView Language)
    {
        const auto Title = ScreenWrap(ReaderTitle(Document, Language), 136, 1, Language, true);
        const auto Place = ScreenWrap(ReaderPlace(Document, Language), 136, 1, Language, true);
        return ScreenTop + LinePitch * (Title.Num() + Place.Num()) + 4;
    }

    enum class EReaderRow : uint8 { Title, LastTitle, Text, Rule };

    struct FReaderRow
    {
        EReaderRow Kind;
        FString Text;
        int32 Height(int32 Pitch) const
        {
            return Kind == EReaderRow::Rule ? 3 : Kind == EReaderRow::LastTitle ? Pitch + 1 : Pitch;
        }
    };

    struct FMemoLine
    {
        FString Text;
        int32 Indent = 0;
    };

    int32 MemoPrefix(FStringView Text, bool bHeader)
    {
        const auto IsSpace = [](TCHAR Unit)
        {
            return frontrooms::migration::phoneVisitor::detail::IsSpace(static_cast<char16_t>(Unit));
        };
        if (bHeader)
        {
            int32 Run = 0;
            while (Run < Text.Len() && Run < 7 && !IsSpace(Text[Run])) ++Run;
            for (int32 Length = FMath::Min(6, Run); Length >= 1; --Length)
            {
                if (Length >= Text.Len() || Text[Length] != TEXT(':')) continue;
                ++Length;
                return Length + (Length < Text.Len() && IsSpace(Text[Length]) ? 1 : 0);
            }
        }
        int32 Digits = 0;
        while (Digits < Text.Len() && Digits < 3 && FChar::IsDigit(Text[Digits])) ++Digits;
        return Digits >= 1 && Digits <= 2 && Digits < Text.Len() && IsSpace(Text[Digits]) ? Digits + 1 : 0;
    }

    bool FitsMemoWords(const FString& Text, int32 Width, const frontrooms::migration::phoneCjk::Face* Face)
    {
        if (Face) return true;
        using namespace frontrooms::migration::phoneVisitor;
        const auto Units = FrontRoomsPhoneCjk::ToUtf16(Text);
        const std::u16string_view View(Units);
        for (std::size_t Start = 0; Start < View.size();)
        {
            while (Start < View.size() && detail::IsSpace(View[Start])) ++Start;
            std::size_t End = Start;
            while (End < View.size() && !detail::IsSpace(View[End])) ++End;
            if (WidthDots(View.substr(Start, End - Start), 1) > Width) return false;
            Start = End;
        }
        return true;
    }

    TArray<FMemoLine> ReaderMemo(const FFrontRoomsPhoneDocument& Document, int32 Type, FStringView Language)
    {
        constexpr int32 Width = 132;
        const auto* Face = FrontRoomsPhoneCjk::Supports(Language) ? &FrontRoomsPhoneCjk::Read(Language) : nullptr;
        TArray<FString> Paragraphs;
        TArray<FMemoLine> Memo;
        FString Body = Document.Body;
        Body.ReplaceInline(TEXT("\r"), TEXT(""));
        Body.ParseIntoArray(Paragraphs, TEXT("\n"), false);
        bool bHeader = true;
        for (const FString& Paragraph : Paragraphs)
        {
            if (Paragraph.IsEmpty())
            {
                bHeader = false;
                Memo.AddDefaulted();
                continue;
            }
            const int32 Prefix = Type == 1 && TextDots(Paragraph, Type, Face) > Width ? MemoPrefix(Paragraph, bHeader) : 0;
            if (Prefix > 0)
            {
                FString Key = Paragraph.Left(Prefix);
                if (!Key.EndsWith(TEXT(" "))) Key += TEXT(" ");
                const FString Remainder = Paragraph.Mid(Prefix);
                const int32 Indent = TextDots(Key, 1, Face) + (Face ? 0 : 1);
                if (Indent <= Width / 2 && FitsMemoWords(Remainder, Width - Indent, Face))
                {
                    const TArray<FString> Parts = ScreenWrap(Remainder, Width - Indent, Type, Language);
                    if (!Parts.IsEmpty())
                    {
                        Memo.Add({Key + Parts[0], 0});
                        for (int32 Index = 1; Index < Parts.Num(); ++Index) Memo.Add({Parts[Index], Indent});
                        continue;
                    }
                }
            }
            for (FString& Line : ScreenWrap(Paragraph, Width, Type, Language)) Memo.Add({MoveTemp(Line), 0});
        }
        return Memo;
    }

    TArray<FReaderRow> LargeReaderRows(const FFrontRoomsPhoneDocument& Document, FStringView Language)
    {
        TArray<FReaderRow> Rows;
        for (FString& Line : ScreenWrap(ReaderTitle(Document, Language), 136, 2, Language, true))
            Rows.Add({EReaderRow::Title, MoveTemp(Line)});
        if (!Rows.IsEmpty()) Rows.Last().Kind = EReaderRow::LastTitle;
        for (FString& Line : ScreenWrap(ReaderPlace(Document, Language), 136, 2, Language, true))
            Rows.Add({EReaderRow::Text, MoveTemp(Line)});
        Rows.Add({EReaderRow::Rule, {}});
        for (FMemoLine& Line : ReaderMemo(Document, 2, Language)) Rows.Add({EReaderRow::Text, MoveTemp(Line.Text)});
        return Rows;
    }

    int32 LargeReaderLast(const TArray<FReaderRow>& Rows, int32 Top, const FFrontRoomsPhoneScreenLayout& Layout)
    {
        int32 First = Rows.Num() - 1;
        while (First >= 0 && Rows[First].Kind == EReaderRow::Rule) --First;
        int32 Above = 0;
        const int32 Pitch = Layout.LinePitch();
        while (First > 0)
        {
            const int32 Height = Rows[First - 1].Height(Pitch);
            if (Top + Above + Height + Pitch - 2 * Layout.Type > Layout.ListBottom()) break;
            Above += Height;
            --First;
        }
        return FMath::Max(0, First);
    }

    EFrontRoomsPhoneMapEdge CellSide(const FFrontRoomsPhoneMapCell& Cell, int32 Side)
    {
        const EFrontRoomsPhoneMapEdge Edges[] = { Cell.East, Cell.North, Cell.West, Cell.South };
        return Edges[Side];
    }

    int32 EdgeRank(EFrontRoomsPhoneMapEdge Kind)
    {
        switch (Kind)
        {
        case EFrontRoomsPhoneMapEdge::Wall: return 4;
        case EFrontRoomsPhoneMapEdge::Window: return 3;
        case EFrontRoomsPhoneMapEdge::Door: return 2;
        case EFrontRoomsPhoneMapEdge::Arch: return 1;
        default: return 0;
        }
    }

    FColor Mix(FColor From, FColor To, float Share)
    {
        return FColor(
            static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(float(From.R), float(To.R), Share))),
            static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(float(From.G), float(To.G), Share))),
            static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(float(From.B), float(To.B), Share))));
    }

    struct FLcdRaster
    {
        TArray<FColor> Pixels;
        FColor Field;
        FColor Ink;
        FColor DotField;
        FIntRect Clip{0, 0, LcdWidth, LcdHeight};
        TBitArray<> Lit;
        FFrontRoomsPhoneScreenLayout Layout;
        const int32 Density;
        const frontrooms::migration::phoneCjk::Face* Face;
        const FStringView Language;
        struct FFaceRun
        {
            int32 X, Y;
            std::u16string Text;
            bool bInk, bStruck;
        };
        TArray<FFaceRun> FaceRuns;
        TOptional<FIntPoint> FacePointer;
        TArray<TPair<FIntRect, int32>> DocumentRows;
        bool bHasListItem = false;
        bool bListOverflows = false;

        explicit FLcdRaster(const FFrontRoomsPhoneLcdFrame& Frame, bool bDrawMask = false)
            : Layout{Frame.TypeScale, Frame.bTouchPalette}, Density(Frame.DotDensity),
              Face(Density == 2 ? &FrontRoomsPhoneCjk::Read(Frame.Language) : nullptr), Language(Frame.Language)
        {
            const float Dark = Frame.DarkMix / 255.0f;
            const FColor LiveField = Mix(FColor(126, 206, 190), FColor(6, 16, 15), Dark);
            const FColor LiveInk = Mix(FColor(11, 36, 40), FColor(112, 226, 202), Dark);
            const FColor Dim = Mix(FColor(20, 25, 24), FColor(5, 8, 8), Dark);
            const float Light = Frame.Backlight / 255.0f;
            Field = Frame.bDead ? Mix(FColor(24, 29, 28), FColor(8, 11, 11), Dark) : Mix(Dim, LiveField, Light);
            Ink = Mix(Dim, LiveInk, Light);
            DotField = Mix(Mix(FColor::Black, Field, 0.95f), Mix(Field, Ink, 0.06f), Dark);
            if (bDrawMask)
            {
                // Keep intentional fractional map marks, independent of the currently shown light and palette.
                Field = DotField = FColor::Black;
                Ink = FColor::White;
            }
            Pixels.Init(Field, LcdWidth * LcdHeight);
            Lit.Init(false, LcdWidth * LcdHeight);
            if (!Frame.bDead) Fill(0, MatrixTop, LcdWidth, LcdHeight - MatrixTop, DotField);
        }

        void Dot(int32 X, int32 Y, FColor Color)
        {
            if (Clip.Contains(FIntPoint(X, Y)))
                Pixels[X + Y * LcdWidth] = Color;
        }

        void Fill(int32 X, int32 Y, int32 Width, int32 Height, FColor Color)
        {
            for (int32 Row = FMath::Max(Clip.Min.Y, Y); Row < FMath::Min(Y + Height, Clip.Max.Y); ++Row)
                for (int32 Column = FMath::Max(Clip.Min.X, X); Column < FMath::Min(X + Width, Clip.Max.X); ++Column)
                    Pixels[Column + Row * LcdWidth] = Color;
        }

        void LineBox(int32 X, int32 Y, int32 Width, int32 Height)
        {
            Fill(X, Y, Width, 1, Ink);
            Fill(X, Y + Height - 1, Width, 1, Ink);
            Fill(X, Y, 1, Height, Ink);
            Fill(X + Width - 1, Y, 1, Height, Ink);
        }

        void Glyphs(int32 X, int32 Y, FStringView Words, FColor Color, bool bStruck = false)
        {
            if (Face)
            {
                if (!Words.IsEmpty()) FaceRuns.Add({X, Y, FrontRoomsPhoneCjk::ToUtf16(Words), Color == Ink, bStruck});
                return;
            }
            const auto Units = FrontRoomsPhoneCjk::ToUtf16(Words);
            const auto& Visitor = FrontRoomsPhoneVisitor::Read();
            if (Visitor.Ready())
            {
                Visitor.DrawRun(Units, X, Y, Layout.Type,
                    [this, Color](int32 AtX, int32 AtY, int32 Width, int32 Height) { Fill(AtX, AtY, Width, Height, Color); });
            }
            else
            {
                int32 Cursor = X;
                for (const TCHAR Char : Words)
                {
                    if (Char == 0x00ad) continue;
                    const TCHAR Printable = Char == 0x00a0 ? TEXT(' ') : Char;
                    const int32 Glyph = Printable >= 32 && Printable <= 126 ? Printable - 32 : TEXT('?') - 32;
                    const uint8* Rows = Printable == 0x00b7 ? MiddleDotRows : VisitorGlyphs[Glyph];
                    for (int32 Row = 0; Row < 12; ++Row)
                        for (int32 Column = 0; Column < TextAdvance; ++Column)
                            if (Rows[Row] & (1 << Column))
                                Fill(Cursor + Layout.Type * Column, Y + Layout.Type * Row, Layout.Type, Layout.Type, Color);
                    Cursor += TextAdvance * Layout.Type;
                }
            }
            if (bStruck)
            {
                bool bCaps = true;
                for (const TCHAR Char : Words) bCaps &= !FChar::IsLower(Char);
                const int32 StrikeY = Y + (bCaps ? 5 : 6) * Layout.Type;
                Fill(X, StrikeY, frontrooms::migration::phoneVisitor::WidthDots(Units, Layout.Type), Layout.Type, Color);
            }
        }

        FString Label(FStringView English) const
        {
            return FrontRoomsPhoneText::Translate(English, Language);
        }

        int32 TextWidth(FStringView Words) const
        {
            return TextDots(Words, Layout.Type, Face);
        }

        void Centre(int32 Y, FStringView Words, FColor Color)
        {
            Glyphs((LcdWidth - TextWidth(Words)) / 2, Y, Words, Color);
        }

        void Icon(int32 X, int32 Y, const FPhoneIcon& Image, FColor Color, int32 Scale = 1)
        {
            for (int32 Row = 0; Row < Image.Height; ++Row)
                for (int32 Column = 0; Column < Image.Width; ++Column)
                    if (Image.Row[Row] & (1 << Column)) Fill(X + Column * Scale, Y + Row * Scale, Scale, Scale, Color);
        }

        FColor MapInk(int32 X, int32 Y) const
        {
            return Clip.Contains(FIntPoint(X, Y)) && Lit[X + Y * LcdWidth] ? Field : Ink;
        }

        void MapBlock(int32 X, int32 Y)
        {
            for (int32 DY = 0; DY < 2; ++DY)
                for (int32 DX = 0; DX < 2; ++DX)
                    Dot(X + DX, Y + DY, MapInk(X + DX, Y + DY));
        }

        void PointerGlyph(FIntPoint Point)
        {
            if (Face)
            {
                FacePointer = Point;
                return;
            }
            Clip.Min.Y = MatrixTop;
            const FPhoneIcon& Shape = Icon_arrow_nw;
            for (int32 Y = 0; Y < Shape.Height; ++Y)
            {
                for (int32 X = 0; X < Shape.Width; ++X)
                {
                    if (!(Shape.Row[Y] & (1 << X))) continue;
                    const FIntPoint DotAt = Point + FIntPoint(X, Y);
                    if (!Clip.Contains(DotAt)) continue;
                    const FColor Below = Pixels[DotAt.X + DotAt.Y * LcdWidth];
                    Dot(DotAt.X, DotAt.Y, Below == Ink ? Field : Ink);
                }
            }
        }

        FIntPoint PixelSize() const { return {LcdWidth * Density, LcdHeight * Density}; }

        TArray<FColor> Finish()
        {
            if (!Face) return MoveTemp(Pixels);

            constexpr uint8 NoGlyph = 127;
            const FIntPoint Size = PixelSize();
            TArray<uint8> FaceInk;
            FaceInk.Init(NoGlyph, Size.X * Size.Y);
            for (const FFaceRun& Run : FaceRuns)
                Face->DrawRun({FaceInk.GetData(), static_cast<std::size_t>(FaceInk.Num())}, Density,
                    Run.Text, Run.X, Run.Y, Layout.Type, Run.bInk ? 255 : 0, Run.bStruck);

            TArray<FColor> Color;
            Color.SetNumUninitialized(FaceInk.Num());
            for (int32 Y = 0; Y < Size.Y; ++Y)
            {
                for (int32 X = 0; X < Size.X; ++X)
                {
                    const int32 Pixel = X + Y * Size.X;
                    Color[Pixel] = FaceInk[Pixel] == NoGlyph ? Pixels[X / Density + (Y / Density) * LcdWidth]
                        : FaceInk[Pixel] != 0 ? Ink : Field;
                }
            }

            if (FacePointer)
            {
                const FPhoneIcon& Shape = Icon_arrow_nw;
                const FIntRect Matrix(0, MatrixTop, LcdWidth, LcdHeight);
                for (int32 Y = 0; Y < Shape.Height; ++Y)
                {
                    for (int32 X = 0; X < Shape.Width; ++X)
                    {
                        const FIntPoint Dot = *FacePointer + FIntPoint(X, Y);
                        if (!(Shape.Row[Y] & (1 << X)) || !Matrix.Contains(Dot)) continue;
                        for (int32 Row = 0; Row < Density; ++Row)
                            for (int32 Column = 0; Column < Density; ++Column)
                            {
                                FColor& Pixel = Color[Dot.X * Density + Column + (Dot.Y * Density + Row) * Size.X];
                                Pixel = Pixel == Ink ? Field : Ink;
                            }
                    }
                }
            }
            return Color;
        }

        void StripMask(const FStripMask& Mask, float Strength = 1.0f, int32 ExtraX = 0)
        {
            for (int32 Y = 0; Y < Mask.Height; ++Y)
                for (int32 X = 0; X < Mask.Width; ++X)
                {
                    const int32 Column = Mask.X + X + ExtraX;
                    const int32 Row = Mask.Y + Y;
                    const float Coverage = Mask.Alpha[X + Y * Mask.Width] / 255.0f * Strength;
                    if (Coverage > 0.0f && Column >= 0 && Column < LcdWidth && Row >= 0 && Row < MatrixTop)
                        Dot(Column, Row, Mix(Pixels[Column + Row * LcdWidth], Ink, Coverage));
                }
        }

        bool LocalizedStrip(const FFrontRoomsPhoneLcdFrame& Frame)
        {
            using namespace FrontRoomsPhoneLcdOptics;
            if (FrontRoomsPhoneDockedPanel::StripMarket(Frame.Language) == 0) return false;
            const auto Coverage = FrontRoomsPhoneDockedPanel::DockedStrip(Frame);
            constexpr int32 TexelWidth = Width * StripScale;
            if (Coverage.Num() != TexelWidth * StripRows * StripScale * 2) return false;
            constexpr float Normalize = 1.f / (255.f * StripScale * StripScale);
            for (int32 Y = 0; Y < StripRows; ++Y)
            for (int32 X = 0; X < Width; ++X)
            {
                int32 LitSum = 0, GhostSum = 0;
                for (int32 V = 0; V < StripScale; ++V)
                for (int32 U = 0; U < StripScale; ++U)
                {
                    const int32 At = ((Y * StripScale + V) * TexelWidth + X * StripScale + U) * 2;
                    LitSum += Coverage[At];
                    GhostSum += Coverage[At + 1];
                }
                if (LitSum || GhostSum)
                    Dot(X, Y, Mix(Mix(Pixels[X + Y * LcdWidth], Ink, GhostSum * Normalize * .075f), Ink, LitSum * Normalize));
            }
            return true;
        }

        void Strip(int32 Battery, int32 Date, const FString& WrongDate, bool bHideBattery)
        {
            if (!bHideBattery)
            {
                StripMask(Strip_frame);
                const FStripMask* Bars[] = { &Strip_bar1, &Strip_bar2, &Strip_bar3, &Strip_bar4,
                    &Strip_bar5, &Strip_bar6, &Strip_bar7, &Strip_bar8 };
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bars); ++Index) StripMask(*Bars[Index], Index < Battery ? 1.0f : 0.075f);
            }
            const FString Digits = WrongDate.IsEmpty() ? FString::Printf(TEXT("%02d-%02d-90"), Date / 100, Date % 100)
                : WrongDate.Left(8);
            const FStripMask* Segments[] = { &Strip_a, &Strip_b, &Strip_c, &Strip_d, &Strip_e, &Strip_f, &Strip_g };
            const TCHAR* LitSegments[] = { TEXT("abcdef"), TEXT("bc"), TEXT("abged"), TEXT("abgcd"), TEXT("fgbc"),
                TEXT("afgcd"), TEXT("afgedc"), TEXT("abc"), TEXT("abcdefg"), TEXT("abcdfg") };
            for (int32 Digit = 0; Digit < Digits.Len(); ++Digit)
            {
                const TCHAR Char = Digits[Digit];
                const FStringView LitParts(Char == TEXT('-') ? TEXT("g") :
                    Char >= TEXT('0') && Char <= TEXT('9') ? LitSegments[Char - TEXT('0')] : TEXT(""));
                for (int32 Part = 0; Part < UE_ARRAY_COUNT(Segments); ++Part)
                {
                    int32 LitIndex = INDEX_NONE;
                    const bool bLit = LitParts.FindChar(TCHAR(TEXT('a') + Part), LitIndex);
                    StripMask(*Segments[Part], bLit ? 1.0f : 0.075f, Digit * StripDigitStep);
                }
            }
            StripMask(Strip_legend);
        }

        void Docked(const FFrontRoomsPhoneLcdFrame& Frame)
        {
            using namespace FrontRoomsPhoneLcdOptics;
            const TArray<uint8> Mask = DockedDots(FDockCharge::FromFrame(Frame));
            for (int32 Index = 0; Index < Mask.Num(); ++Index)
                if (Mask[Index]) Pixels[Index] = Ink;
        }

        void ScrollBar(int32 Top, int32 Bottom, int32 First, int32 Count, int32 Visible)
        {
            const int32 Height = Bottom - Top;
            if (Height <= 0 || Count <= 0) return;
            for (int32 Y = Top; Y < Bottom; Y += 2) Dot(LcdWidth - 2, Y, Ink);
            const int32 Thumb = FMath::Clamp(Height * Visible / Count, FMath::Min(6, Height), Height);
            const int32 Offset = (Height - Thumb) * First / FMath::Max(1, Count - Visible);
            Fill(LcdWidth - 3, Top + Offset, 3, Thumb, Ink);
        }

        void SoftKeys(int32 Active, bool bBack)
        {
            const int32 Type = Layout.Type;
            const int32 Y = Layout.SoftKeyY();
            const auto PageKeys = MakeKeys(Type, Language, bBack);
            Fill(0, Y, LcdWidth, 1, Ink);
            int32 Left = 0;
            for (int32 Index = 0; Index < PageKeys.Keys.Num(); ++Index)
            {
                const auto& Key = PageKeys.Keys[Index];
                const bool bSelected = Index == Active;
                if (bSelected) Fill(Left, Y + 2, Key.Width, LcdHeight - Y - 2, Ink);
                const FColor Mark = bSelected ? Field : Ink;
                const int32 Total = PageKeys.Art == EKeyArt::Icons ? Key.Icon->Width * Type
                    : PageKeys.Art == EKeyArt::Words ? Key.Words : Key.Words + 11 * Type;
                const int32 X = Left + (Key.Width - Total) / 2;
                if (PageKeys.Art != EKeyArt::Words)
                    Icon(X, Y + 2 + 3 * Type, *Key.Icon, Mark, Type);
                if (PageKeys.Art != EKeyArt::Icons)
                    Glyphs(X + (PageKeys.Art == EKeyArt::Both ? 11 * Type : 0), Y + 2 + Type, Key.Text, Mark);
                Left += Key.Width + 1;
            }
        }

        void LargeReader(int32 Top, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneDocument& Document)
        {
            const TArray<FReaderRow> Rows = LargeReaderRows(Document, Language);
            const int32 Pitch = Layout.LinePitch();
            const int32 First = FMath::Clamp(Frame.ReaderLine, 0, LargeReaderLast(Rows, Top, Layout));
            int32 Y = Top;
            int32 Visible = 0;
            for (int32 Index = First; Index < Rows.Num(); ++Index)
            {
                const FReaderRow& Row = Rows[Index];
                if (Row.Kind == EReaderRow::Rule)
                {
                    for (int32 X = 4; X < LcdWidth - 4; X += 2) Dot(X, Y + 1, Ink);
                }
                else
                {
                    if (Y + Pitch - 2 * Layout.Type > Layout.ListBottom()) break;
                    const bool bTitle = Row.Kind != EReaderRow::Text;
                    if (bTitle) Fill(0, Y, LcdWidth, Pitch - (Row.Kind == EReaderRow::LastTitle ? 1 : 0), Ink);
                    Glyphs(4, Y + Layout.Type, Row.Text, bTitle ? Field : Ink);
                }
                Y += Row.Height(Pitch);
                ++Visible;
            }
            ScrollBar(Top, Layout.ListBottom(), First, Rows.Num(), Visible);
            SoftKeys(INDEX_NONE, true);
        }

        void Reader(int32 Top, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneDocument& Document)
        {
            if (Layout.Type > 1)
            {
                LargeReader(Top, Frame, Document);
                return;
            }
            int32 Y = Top;
            const TArray<FString> Title = ScreenWrap(ReaderTitle(Document, Language), 136, 1, Language, true);
            for (int32 Index = 0; Index < Title.Num(); ++Index)
            {
                const int32 Height = Index + 1 == Title.Num() ? LinePitch - 1 : LinePitch;
                Fill(0, Y, LcdWidth, Height, Ink);
                Glyphs(4, Y + 1, Title[Index], Field);
                Y += LinePitch;
            }
            ++Y;
            for (const FString& Line : ScreenWrap(ReaderPlace(Document, Language), 136, 1, Language, true))
            {
                Glyphs(4, Y + 1, Line, Ink);
                Y += LinePitch;
            }
            for (int32 X = 4; X < LcdWidth - 4; X += 2) Dot(X, Y + 1, Ink);
            Y += 3;

            int32 Visible = 0;
            const int32 Last = UFrontRoomsPhoneLcdWidget::ReaderLastLine(Document, Top != MatrixTop, &Visible, 1, Language);
            const int32 First = FMath::Clamp(Frame.ReaderLine, 0, Last);
            const TArray<FMemoLine> Lines = ReaderMemo(Document, 1, Language);
            for (int32 Index = First; Index < FMath::Min(First + Visible, Lines.Num()); ++Index)
            {
                Glyphs(4 + Lines[Index].Indent, Y + 1, Lines[Index].Text, Ink);
                Y += LinePitch;
            }
            ScrollBar(MemoTop(Document, Top, Language), ListBottom, First, Lines.Num(), Visible);
            if (!UsesOriginalEnglishKeys(Layout.Type, Language)) SoftKeys(INDEX_NONE, true);
            else
            {
                Fill(0, SoftKeyY, LcdWidth, 1, Ink);
                Icon(54, SoftKeyY + 5, Icon_k_back, Ink);
                Glyphs(65, SoftKeyY + 2, TEXT("BACK"), Ink);
            }
        }

        void List(int32 Top, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
        {
            const bool bNotes = Frame.Page == EFrontRoomsPhonePage::Notes;
            const TArray<const FFrontRoomsPhoneDocument*> Items = Records ? Records->List(bNotes)
                : TArray<const FFrontRoomsPhoneDocument*>{};
            bHasListItem = !Items.IsEmpty();
            const int32 ForeignCount = bNotes && !Frame.ForeignNoteLevel.IsEmpty() ? 1 : 0;
            const int32 Total = Items.Num() + ForeignCount;
            const int32 Type = Layout.Type;
            const int32 Pitch = Layout.LinePitch();
            const int32 Bottom = Layout.ListBottom();
            const FString Title = Label(bNotes ? TEXT("NOTES") : TEXT("DOCUMENTS"));
            Glyphs(4, Top + Type, Title, Ink);
            const int32 Unread = bNotes ? 0 : Items.Num() - Items.FilterByPredicate(
                [](const FFrontRoomsPhoneDocument* Item) { return Item->bOpened; }).Num();
            const FString Count = bNotes && Total > 0 ? FString::FromInt(Total)
                : Unread > 0 ? FrontRoomsPhoneText::Format(TEXT("{0} NEW"), LexToString(Unread), Language) : FString();
            const int32 CountSpace = LcdWidth - 8 - TextWidth(Title) - 6 * Type;
            if (Type == 1 || TextWidth(Count) <= CountSpace)
                Glyphs(LcdWidth - 4 - TextWidth(Count), Top + Type, Count, Ink);
            else if (Unread > 0)
            {
                const FString Figure = FString::FromInt(Unread);
                const int32 X = LcdWidth - 4 - TextWidth(Figure);
                if (TextWidth(Figure) + 7 * Type <= CountSpace)
                {
                    Icon(X - 7 * Type, Top + Type * 4, Icon_unread, Ink, Type);
                    Glyphs(X, Top + Type, Figure, Ink);
                }
            }
            Fill(0, Top + Pitch - 1, LcdWidth, 1, Ink);
            Top += Pitch + 2;
            if (Total == 0)
            {
                const auto Empty = ScreenWrap(Label(bNotes ? TEXT("NO NOTES") : TEXT("NO DOCUMENTS")), 136, Type, Language);
                int32 Y = (Top + Bottom - Empty.Num() * Pitch) / 2 + Type;
                for (const FString& Line : Empty)
                {
                    Centre(Y, Line, Ink);
                    Y += Pitch;
                }
                return;
            }

            const int32 Selected = Items.IsEmpty() ? INDEX_NONE :
                FMath::Clamp(Frame.SelectedRow, 0, Items.Num() - 1) + ForeignCount;
            const int32 TextX = 4 + (bNotes ? 7 * Type : Type == 1 ? 8 : 14);
            const int32 Gap = bNotes ? (Type == 1 ? 4 : 6) : (Type == 1 ? 3 : 4);
            const int32 ItemWidth = LcdWidth - TextX - 7;
            TArray<TArray<FString>> Rows;
            if (ForeignCount > 0)
            {
                auto& Row = Rows.Add_GetRef(ScreenWrap(Frame.ForeignNoteLevel, ItemWidth, Type, Language, true));
                Row.Append(ScreenWrap(Label(TEXT("YOU ARE HERE")), ItemWidth, Type, Language, true));
            }
            for (const FFrontRoomsPhoneDocument* Item : Items)
            {
                if (bNotes) Rows.Add(ScreenWrap(Item->Note, ItemWidth, Type, Language));
                else
                {
                    FString TitleText = ReaderTitle(*Item, Language);
                    const FString Location = FrontRoomsPhoneText::FloorLabel(Item->Floor, Language);
                    const FString Suffix = FString(TEXT(" · ")) + Location;
                    TitleText.RemoveFromEnd(Suffix, ESearchCase::CaseSensitive);
                    if (TitleText.IsEmpty()) TitleText = Label(TEXT("UNTITLED"));
                    auto& Row = Rows.Add_GetRef(ScreenWrap(TitleText, ItemWidth, Type, Language, true));
                    if (Type == 1) Row.Append(ScreenWrap(ReaderPlace(*Item, Language), ItemWidth, Type, Language, true));
                }
            }
            int32 First = FMath::Max(0, Selected);
            int32 Height = Rows[First].Num() * Pitch;
            for (; First > 0; --First)
            {
                const int32 Previous = Rows[First - 1].Num() * Pitch + Gap;
                if (Top + Height + Previous > Bottom) break;
                Height += Previous;
            }

            int32 Y = Top;
            int32 End = First;
            for (; End < Total; ++End)
            {
                const int32 ItemIndex = End - ForeignCount;
                const FFrontRoomsPhoneDocument* Item = ItemIndex >= 0 ? Items[ItemIndex] : nullptr;
                const int32 Lines = FMath::Min(Rows[End].Num(),
                    FMath::Max(0, Bottom - Y + (Type > 1 ? 2 * Type : 0)) / Pitch);
                if (Lines <= 0 || (Type == 1 && !bNotes && Lines < Rows[End].Num())) break;
                if (Item)
                    DocumentRows.Emplace(FIntRect(0, Y - 1, LcdWidth - 3,
                        FMath::Min(Bottom, Y + Lines * Pitch + Gap - 1)), ItemIndex);
                const bool bSelected = End == Selected;
                const FColor Mark = bSelected ? Field : Ink;
                if (bSelected) Fill(0, Y - 1, LcdWidth - 4, Lines * Pitch, Ink);
                if (bNotes) Icon(5, Y + 6 * Type, Icon_bullet, Mark, Type);
                else if (Item && !Item->bOpened) Icon(4, Y + 4 * Type, Icon_unread, Mark, Type);
                const bool bStruck = bNotes && Item && Records->IsNoteUsed(*Item);
                for (int32 Index = 0; Index < Lines; ++Index)
                {
                    const FString& Line = Rows[End][Index];
                    Glyphs(TextX, Y + Type, Line, Mark, bStruck);

                    Y += Pitch;
                }
                Y += Gap;
                if (Lines < Rows[End].Num() && Type > 1) break;
            }
            bListOverflows = Items.Num() > 1 && (First > 0 || End < Total);
            ScrollBar(Top, Bottom, First, Total, End - First);
            if (Frame.bReaderRefused)
            {
                const TArray<FString> Toast = ScreenWrap(Label(TEXT("STAND STILL TO READ")), 136, Type, Language);
                int32 Y0 = (Top + Bottom - Toast.Num() * Pitch) / 2;
                const int32 Height0 = Toast.Num() * Pitch + 2;
                FaceRuns.RemoveAll([Y0, Height0, Type](const FFaceRun& Run) { return Run.Y < Y0 + Height0 && Run.Y + 11 * Type > Y0; });
                Fill(0, Y0, LcdWidth, Height0, Ink);
                for (const FString& Line : Toast)
                {
                    Centre(Y0 + Type + 1, Line, Field);
                    Y0 += Pitch;
                }
            }
        }

        void PrintedRoute(const FFrontRoomsPhoneFloorRecord& Record, const TFunctionRef<FIntPoint(FIntPoint)>& At,
            int32 CellDots)
        {
            if (Record.Route.Num() < 2) return;
            TArray<FIntPoint> Route;
            for (FIntPoint Cell : Record.Route) Route.Add(At(Cell));
            const FIntPoint Difference = Route.Last() - Route[Route.Num() - 2];
            const FIntPoint Heading(FMath::Sign(Difference.X), FMath::Sign(Difference.Y));
            const int32 Extension = Record.bRouteContinues ? CellDots - CellDots / 2 : -(CellDots / 2 + 1);
            Route.Last() += Heading * Extension;
            int32 Phase = 0;
            for (int32 Leg = 1; Leg < Route.Num(); ++Leg)
            {
                const FIntPoint From = Route[Leg - 1];
                const FIntPoint Delta = Route[Leg] - From;
                const int32 Length = FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y));
                for (int32 I = 0; I < Length; ++I, ++Phase)
                {
                    if (Phase % 5 >= 3) continue;
                    const int32 X = From.X + FMath::RoundToInt(double(Delta.X) * I / Length);
                    const int32 Y = From.Y + FMath::RoundToInt(double(Delta.Y) * I / Length);
                    MapBlock(X - 1, Y - 1);
                }
            }
            const FIntPoint End = Route.Last();
            const FIntPoint Cross(-Heading.Y, Heading.X);
            for (int32 Depth = 1; Depth <= 3; ++Depth)
            {
                for (int32 Offset = -Depth; Offset < Depth; ++Offset)
                {
                    const FIntPoint Point = End - Heading * Depth + Cross * Offset;
                    Dot(Point.X, Point.Y, MapInk(Point.X, Point.Y));
                }
            }
            if (Record.bRouteContinues)
            {
                for (int32 I = 2; I < CellDots; I += 4)
                {
                    const FIntPoint Point = End + Heading * I;
                    Fill(Point.X - 2, Point.Y - 2, 4, 4, DotField);
                    MapBlock(Point.X - 1, Point.Y - 1);
                }
            }
        }

        void GarbleMap(const FIntRect& Area, int32 CellDots)
        {
            constexpr int32 Shifts[] = {0, 2, 0, -1, 1, 0, -2, 1, 0, -1};
            const int32 Width = Area.Width();
            const int32 Height = Area.Height();
            if (Width <= 0 || Height <= 0 || CellDots <= 0) return;
            TArray<FColor> Source;
            Source.SetNumUninitialized(Width * Height);
            for (int32 Y = 0; Y < Height; ++Y)
            {
                const int32 Offset = Area.Min.X + (Area.Min.Y + Y) * LcdWidth;
                FMemory::Memcpy(Source.GetData() + Y * Width, Pixels.GetData() + Offset, Width * sizeof(FColor));
            }

            const int32 Band = CellDots + CellDots / 2;
            for (int32 Y = 0; Y < Height; ++Y)
            {
                const int32 Index = Y / Band;
                const int32 FromY = Index == 4 ? Y - 2 * Band : Y;
                const int32 Shift = Shifts[Index % UE_ARRAY_COUNT(Shifts)] * CellDots;
                for (int32 X = 0; X < Width; ++X)
                {
                    const int32 FromX = ((X - Shift) % Width + Width) % Width;
                    Dot(Area.Min.X + X, Area.Min.Y + Y, Source[FromX + FromY * Width]);
                }
            }
        }

        void DrawMap(int32 Top, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneFloorRecord& Record)
        {
            const FFrontRoomsPhoneMapLayout MapLayout = FFrontRoomsPhoneMapLayout::Make(
                Record, Top, Frame.MapZoom, Frame.bShowCurrent, Frame.MapPan, Layout.MapBottom());
            const int32 CellDots = MapLayout.CellDots;
            const TOptional<FIntPoint> Current = Frame.bShowCurrent ? Record.CurrentRoom : TOptional<FIntPoint>{};
            const auto At = [&](FIntPoint Cell) { return MapLayout.At(MapLayout.CellCentre(Cell)); };
            const auto TopLeft = [&](FIntPoint Cell) { return MapLayout.At(FVector2D(Cell.X, Cell.Y + 1.0)); };
            Clip = MapLayout.Area;
            for (const auto& Pair : Record.Cells)
            {
                const FIntPoint Pos = TopLeft(Pair.Key);
                const FIntRect Box(Pos + FIntPoint(1, 1), Pos + FIntPoint(CellDots, CellDots));
                const bool bCurrentRoom = Current.IsSet() && *Current == Pair.Value.Room;
                if (!bCurrentRoom && !Record.WalkedCells.Contains(Pair.Key)) continue;
                for (int32 Y = FMath::Max(Clip.Min.Y, Box.Min.Y); Y < FMath::Min(Clip.Max.Y, Box.Max.Y); ++Y)
                {
                    for (int32 X = FMath::Max(Clip.Min.X, Box.Min.X); X < FMath::Min(Clip.Max.X, Box.Max.X); ++X)
                    {
                        if (bCurrentRoom)
                        {
                            Lit[X + Y * LcdWidth] = true;
                            Dot(X, Y, Ink);
                        }
                        else if (X % 3 == 1 && Y % 3 == 1)
                        {
                            Dot(X, Y, Mix(Field, Ink, 0.55f));
                        }
                    }
                }
            }

            const FIntPoint Neighbor[] = { {1, 0}, {0, 1}, {-1, 0}, {0, -1} };
            const FIntPoint Out[] = { {1, 0}, {0, -1}, {-1, 0}, {0, 1} };
            const int32 Stub = FMath::Max(2, FMath::RoundToInt(CellDots / 4.0));
            for (int32 Pass = 0; Pass < 2; ++Pass)
            {
                for (const auto& Pair : Record.Cells)
                {
                    const FIntPoint Near = TopLeft(Pair.Key);
                    const FIntPoint SideStart[] = { Near + FIntPoint(CellDots, 0), Near, Near, Near + FIntPoint(0, CellDots) };
                    if (Near.X + CellDots + 2 < Clip.Min.X || Near.X - 2 >= Clip.Max.X ||
                        Near.Y + CellDots + 2 < Clip.Min.Y || Near.Y - 2 >= Clip.Max.Y) continue;
                    for (int32 Side = 0; Side < 4; ++Side)
                    {
                        EFrontRoomsPhoneMapEdge Kind = CellSide(Pair.Value, Side);
                        const auto* Beyond = Record.Cells.Find(Pair.Key + Neighbor[Side]);
                        if (Beyond)
                        {
                            const EFrontRoomsPhoneMapEdge Other = CellSide(*Beyond, (Side + 2) % 4);
                            if (EdgeRank(Other) > EdgeRank(Kind)) Kind = Other;
                        }
                        const bool bWindow = Kind == EFrontRoomsPhoneMapEdge::Window;
                        if (Kind == EFrontRoomsPhoneMapEdge::Open || (Pass == 0 && !bWindow)) continue;
                        const bool bDoor = Kind == EFrontRoomsPhoneMapEdge::Door;
                        const bool bArch = Kind == EFrontRoomsPhoneMapEdge::Arch;
                        const bool bOuterWall = Record.bHasPlan && !Beyond && (bDoor || Kind == EFrontRoomsPhoneMapEdge::Wall);
                        const FIntPoint Direction = Side % 2 == 0 ? FIntPoint(0, 1) : FIntPoint(1, 0);
                        for (int32 I = 0; I <= CellDots; ++I)
                        {
                            const FIntPoint Pos = SideStart[Side] + Direction * I;
                            if (Pass == 0)
                            {
                                const FIntPoint Gap = Pos + Out[Side];
                                Dot(Gap.X, Gap.Y, DotField);
                                continue;
                            }
                            if ((bDoor && I >= Stub && I <= CellDots - Stub) || (bArch && I > 0 && I < CellDots)) continue;
                            Dot(Pos.X, Pos.Y, Ink);
                            if (bWindow || bOuterWall)
                            {
                                const FIntPoint Edge = Pos + Out[Side] * (bWindow ? 2 : 1);
                                Dot(Edge.X, Edge.Y, Ink);
                            }
                        }
                    }
                }
            }
            PrintedRoute(Record, At, CellDots);
            for (const auto& Leg : FFrontRoomsPhoneMapLayout::TrailLegs(Record))
            {
                const FIntPoint Offset(2, 2);
                for (int32 Index = 1; Index < Leg.Num(); ++Index)
                {
                    const FIntPoint From = MapLayout.At(Leg[Index - 1]) + Offset;
                    const FIntPoint Delta = MapLayout.At(Leg[Index]) + Offset - From;
                    const int32 Length = FMath::Max(1, FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)));
                    for (int32 I = 0; I <= Length; ++I)
                    {
                        const int32 X = From.X + FMath::RoundToInt(double(Delta.X) * I / Length);
                        const int32 Y = From.Y + FMath::RoundToInt(double(Delta.Y) * I / Length);
                        Dot(X, Y, MapInk(X, Y));
                    }
                }
            }

            const auto MapMark = [&](FIntPoint Anchor, const FPhoneIcon& Mark, TOptional<FIntPoint> InkAnchor = {})
            {
                const FIntPoint Pos = Anchor - FIntPoint(Mark.Width / 2, Mark.Height / 2);
                const FIntPoint InkAt = InkAnchor.Get(Anchor);
                const FColor MarkInk = MapInk(InkAt.X, InkAt.Y);
                const FColor MarkField = MarkInk == Ink ? DotField : Ink;
                Fill(Pos.X - 1, Pos.Y - 1, Mark.Width + 2, Mark.Height + 2, MarkField);
                Icon(Pos.X, Pos.Y, Mark, MarkInk);
            };
            for (FIntPoint Cell : Record.Exits) MapMark(At(Cell), Icon_m_exit);
            for (FIntPoint Cell : Record.Stairs) MapMark(At(Cell), Icon_m_stair);
            if (Record.YouAreHere.IsSet()) MapMark(At(*Record.YouAreHere), Icon_m_yah);
            const FPhoneIcon* Marks[] = { &Icon_m_locked, &Icon_m_exit, &Icon_m_stair, &Icon_m_station, &Icon_m_doc };
            const FIntPoint SpotSizes[] = {
                {Icon_m_locked.Width, Icon_m_locked.Height},
                {Icon_m_exit.Width, Icon_m_exit.Height},
                {Icon_m_stair.Width, Icon_m_stair.Height}
            };
            for (const auto& Tile : MapLayout.SpotMarkTiles(Record, SpotSizes))
            {
                const auto& IconType = *Marks[static_cast<int32>(Tile.Kind)];
                // All marks in the original CellRow retain the cell's ink across its edges.
                MapMark(Tile.Bounds.Min + FIntPoint(IconType.Width / 2, IconType.Height / 2), IconType, Tile.InkAnchor);
            }

            TMap<FIntPoint, int32> MarkOffsets;
            for (const FFrontRoomsPhoneMapMark& Mark : Record.Marks)
            {
                if (!FFrontRoomsPhoneMapLayout::IsRoomMark(Mark.Kind)) continue;
                const auto MarkCentre = FFrontRoomsPhoneMapLayout::RoomCentre(Record, Mark.Address);
                if (!MarkCentre.IsSet()) continue;
                FIntPoint Pos = MapLayout.At(*MarkCentre);
                int32& Offset = MarkOffsets.FindOrAdd(Mark.Address, Current.IsSet() && *Current == Mark.Address ? -9 : 0);
                Pos.X += Offset;
                Offset -= 9;
                MapMark(Pos, *Marks[static_cast<int32>(Mark.Kind)]);
            }

            if (Current.IsSet() && Frame.MapBearing != INDEX_NONE)
            {
                if (const auto ArrowCentre = FFrontRoomsPhoneMapLayout::RoomCentre(Record, *Current); ArrowCentre.IsSet())
                {
                    const FPhoneIcon* Arrows[] = { &Icon_arrow_n, &Icon_arrow_ne, &Icon_arrow_e, &Icon_arrow_se,
                        &Icon_arrow_s, &Icon_arrow_sw, &Icon_arrow_w, &Icon_arrow_nw };
                    MapMark(MapLayout.At(*ArrowCentre), *Arrows[FMath::Clamp(Frame.MapBearing, 0, 7)]);
                }
            }

            const FPhoneIcon* Stamps[] = { &Icon_s_door, &Icon_s_key, &Icon_s_note, &Icon_s_q };
            for (const auto& Tile : MapLayout.StampTiles(Record, Current))
            {
                Fill(Tile.Bounds.Min.X - 1, Tile.Bounds.Min.Y - 1, Tile.Bounds.Width() + 2, Tile.Bounds.Height() + 2, DotField);
                Fill(Tile.Bounds.Min.X, Tile.Bounds.Min.Y, Tile.Bounds.Width(), Tile.Bounds.Height(), Ink);
                Icon(Tile.Bounds.Min.X + 2, Tile.Bounds.Min.Y + 2, *Stamps[static_cast<int32>(Tile.Stamp)], Field);
            }

            if (Frame.bGarbleMap) GarbleMap(Clip, CellDots);
            Clip = FIntRect(0, 0, LcdWidth, LcdHeight);
            if (Current.IsSet() && Layout.Type == 1)
            {
                if (const FString* Name = Record.RoomNames.Find(*Current))
                {
                    Icon(4, FFrontRoomsPhoneMapLayout::NameY + 4, Icon_here, Ink);
                    Glyphs(13, FFrontRoomsPhoneMapLayout::NameY + 1, Label(*Name).Left(21), Ink);
                }
            }
        }

        void Held(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
        {
            int32 Top = MatrixTop;
            if (Frame.bLow || Frame.bRecharge)
            {
                Fill(0, Top, LcdWidth, Layout.LinePitch() - 1, Ink);
                Centre(Top + Layout.Type, Label(Frame.bRecharge ? TEXT("RECHARGE") : TEXT("LOW BATTERY")), Field);
                Top += Layout.LinePitch();
            }

            if (Records && !Frame.ReaderId.IsEmpty())
            {
                if (const auto* Document = Records->FindDocument(Frame.ReaderId))
                {
                    Reader(Top, Frame, *Document);
                    return;
                }
            }

            if (Frame.Page == EFrontRoomsPhonePage::Map)
            {
                const int32 Type = Layout.Type;
                const int32 Pitch = Layout.LinePitch();
                Icon(4, Top + 3 * Type, Icon_tri_l, Ink, Type);
                Icon(LcdWidth - 4 - 4 * Type, Top + 3 * Type, Icon_tri_r, Ink, Type);
                FString Level = FrontRoomsPhoneText::FloorLabel(Frame.Floor, Language);
                if (TextWidth(Level) > LcdWidth - 2 * (4 + 6 * Type))
                    Level = Frame.Floor <= 1 ? FString(TEXT("0")) : FString::Printf(TEXT("B%d"), Frame.Floor - 1);
                Centre(Top + Type, Level, Ink);
                const FFrontRoomsPhoneFloorRecord* Map = Records ? Records->Floor(Frame.Floor) : nullptr;
                if (Map && !Map->Cells.IsEmpty()) DrawMap(Top + Pitch, Frame, *Map);
                else
                {
                    const auto Lines = ScreenWrap(Label(TEXT("NO PLAN STORED")), 136, Type, Language);
                    int32 Y = (Top + Pitch + Layout.MapBottom() - Lines.Num() * Pitch) / 2 + Type;
                    for (const FString& Line : Lines)
                    {
                        Centre(Y, Line, Ink);
                        Y += Pitch;
                    }
                }
                static constexpr FPhoneIcon Minus{7, 7, {0, 0, 0, 0x7f, 0, 0, 0}};
                static constexpr FPhoneIcon Plus{7, 7, {0x08, 0x08, 0x08, 0x7f, 0x08, 0x08, 0x08}};
                const FPhoneIcon* Stamps[] = {&Icon_s_door, &Icon_s_key, &Icon_s_note, &Icon_s_q, &Minus, &Plus};
                const int32 Box = Layout.PaletteBox();
                for (int32 Index = 0; Index < Layout.PaletteCount(); ++Index)
                {
                    const int32 X = Layout.PaletteX(Index);
                    const bool bArmed = Index == Frame.ArmedStamp;
                    const int32 Y = Layout.PaletteY();
                    if (bArmed) Fill(X, Y, Box, Box, Ink);
                    else LineBox(X, Y, Box, Box);
                    const FPhoneIcon& Stamp = *Stamps[Index];
                    Icon(X + (Box - Stamp.Width * Type) / 2, Y + (Box - Stamp.Height * Type) / 2,
                        Stamp, bArmed ? Field : Ink, Type);
                }
            }
            else
            {
                List(Top, Frame, Records);
            }

            if (!UsesOriginalEnglishKeys(Layout.Type, Language))
            {
                SoftKeys(static_cast<int32>(Frame.Page), false);
                return;
            }
            const int32 Keys = Layout.SoftKeyY();
            Fill(0, Keys, LcdWidth, 1, Ink);
            const TCHAR* Labels[] = { TEXT("MAP"), TEXT("NOTES"), TEXT("DOCS") };
            const FPhoneIcon* Icons[] = { &Icon_k_map, &Icon_k_notes, &Icon_k_docs };
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const int32 Left = 48 * Index;
                const bool bSelected = Index == static_cast<int32>(Frame.Page);
                const FColor Mark = bSelected ? Field : Ink;
                if (bSelected) Fill(Left, Keys + 2, Index == 2 ? 48 : 47, LcdHeight - Keys - 2, Ink);
                const FStringView Title(Labels[Index]);
                const int32 X = Left + (48 - (TextWidth(Title) + 11)) / 2;
                Icon(X, Keys + 5, *Icons[Index], Mark);
                Glyphs(X + 11, Keys + 2, Title, Mark);
            }
        }
    };

    void DrawMatrix(FLcdRaster& Screen, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
    {
        if (Frame.bDead || Frame.bBlank) return;
        if (Frame.bDocked) Screen.Docked(Frame);
        else
        {
            Screen.Held(Frame, Records);
            if (Frame.PointerDot.IsSet()) Screen.PointerGlyph(*Frame.PointerDot);
        }
    }
}

TArray<uint8> FrontRoomsPhoneHeldLcd::DrawMask(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
{
    FLcdRaster Screen(Frame, true);
    DrawMatrix(Screen, Frame, Records);
    const TArray<FColor> Matrix = Screen.Finish();
    TArray<uint8> Dots;
    Dots.Reserve(Matrix.Num());
    for (const FColor& Pixel : Matrix) Dots.Add(Pixel.R);
    return Dots;
}

int32 UFrontRoomsPhoneLcdWidget::ReaderLastLine(const FFrontRoomsPhoneDocument& Document, bool bWarning,
    int32* VisibleLines, int32 TypeScale, FStringView Language)
{
    if (TypeScale > 1)
    {
        const FFrontRoomsPhoneScreenLayout Layout{TypeScale};
        const int32 Pitch = Layout.LinePitch();
        const int32 Top = MatrixTop + (bWarning ? Pitch : 0);
        if (VisibleLines) *VisibleLines = FMath::Max(0, (Layout.ListBottom() - Top + 2 * TypeScale) / Pitch);
        return LargeReaderLast(LargeReaderRows(Document, Language), Top, Layout);
    }
    const int32 Top = MemoTop(Document, MatrixTop + (bWarning ? LinePitch : 0), Language);
    const int32 Fit = FMath::Max(0, (ListBottom - Top + 2) / LinePitch);
    if (VisibleLines) *VisibleLines = Fit;
    return FMath::Max(0, ReaderMemo(Document, 1, Language).Num() - Fit);
}

bool UFrontRoomsPhoneLcdWidget::Present(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
{
    if (!FApp::CanEverRender()) return false;
    const bool bMetadataOnly = GetVisibility() == ESlateVisibility::Collapsed;
    if (bMetadataOnly)
    {
        if (Texture)
        {
            ScreenBrush.SetResourceObject(nullptr);
            Texture = nullptr;
        }
        if (Frame.Page == EFrontRoomsPhonePage::Map || Frame.bDead || !Frame.ReaderId.IsEmpty())
        {
            DocumentRows.Reset();
            bHasListItem = false;
            bListOverflows = false;
            LastFrame.Reset();
            return false;
        }
        FFrontRoomsPhoneLcdFrame Layout = Frame;
        Layout.Backlight = 255;
        Layout.DarkMix = 0;
        if (LastFrame && *LastFrame == Layout) return false;
        FLcdRaster Screen(Layout, true);
        DrawMatrix(Screen, Layout, Records);
        DocumentRows = MoveTemp(Screen.DocumentRows);
        bHasListItem = Screen.bHasListItem;
        bListOverflows = Screen.bListOverflows;
        LastFrame = MoveTemp(Layout);
        return false;
    }

    if (LastFrame && *LastFrame == Frame && Texture) return false;
    FLcdRaster Screen(Frame);
    if (!Frame.bDead && !Screen.LocalizedStrip(Frame))
        Screen.Strip(Frame.Segments, Frame.Date, Frame.WrongDate, Frame.bRecharge);
    DrawMatrix(Screen, Frame, Records);

    // Native BGRA texture on the handset's screen surface, point sampled at its dot or half-dot grid.
    const FIntPoint Size = Screen.PixelSize();
    auto Colors = Screen.Finish();
    if (Frame.bPreviewVignette)
    {
        const double Strength = FMath::Lerp(.07, .10, Frame.DarkMix / 255.);
        for (int32 Y = 0; Y < Size.Y; ++Y)
        {
            const double Dy = (Y + .5) * 2. / Size.Y - 1.;
            for (int32 X = 0; X < Size.X; ++X)
            {
                const double Dx = (X + .5) * 2. / Size.X - 1.;
                const double Light = 1. - Strength * .5 * (Dx * Dx + Dy * Dy);
                auto& Color = Colors[Y * Size.X + X];
                Color.R = uint8(FMath::RoundToInt(Color.R * Light));
                Color.G = uint8(FMath::RoundToInt(Color.G * Light));
                Color.B = uint8(FMath::RoundToInt(Color.B * Light));
            }
        }
    }
    if (!Texture || Texture->GetSizeX() != Size.X || Texture->GetSizeY() != Size.Y)
    {
        const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Colors.GetData()), Colors.Num() * sizeof(FColor));
        Texture = UTexture2D::CreateTransient(Size.X, Size.Y, PF_B8G8R8A8, NAME_None, Bytes);
        if (!Texture) return false;
        Texture->Filter = TF_Nearest;
        Texture->SRGB = true;
        Texture->UpdateResource();
        ScreenBrush.DrawAs = ESlateBrushDrawType::Image;
        ScreenBrush.SetResourceObject(Texture);
    }
    else
    {
        auto* Pixels = new TArray<FColor>(MoveTemp(Colors));
        const auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Size.X, Size.Y);
        Texture->UpdateTextureRegions(0, 1, Region, Size.X * sizeof(FColor), sizeof(FColor),
            reinterpret_cast<uint8*>(Pixels->GetData()), [Pixels](uint8*, const FUpdateTextureRegion2D* Updated)
            {
                delete Pixels;
                delete Updated;
            });
    }
    DocumentRows = MoveTemp(Screen.DocumentRows);
    bHasListItem = Screen.bHasListItem;
    bListOverflows = Screen.bListOverflows;
    LastFrame = Frame;
    InvalidateLayoutAndVolatility();
    return true;
}

int32 UFrontRoomsPhoneLcdWidget::PageKeyAt(int32 X, int32 TypeScale, FStringView Language)
{
    if (UsesOriginalEnglishKeys(TypeScale, Language)) return X / 48;
    const auto Keys = MakeKeys(TypeScale, Language, false);
    int32 Left = 0;
    for (int32 Index = 0; Index < Keys.Keys.Num(); ++Index)
    {
        Left += Keys.Keys[Index].Width + 1;
        if (X < Left) return Index;
    }
    return INDEX_NONE;
}

int32 UFrontRoomsPhoneLcdWidget::TextDots(FStringView Text, int32 TypeScale, FStringView Language)
{
    const auto* Face = FrontRoomsPhoneCjk::Supports(Language) ? &FrontRoomsPhoneCjk::Read(Language) : nullptr;
    return ::TextDots(Text, TypeScale, Face);
}

int32 UFrontRoomsPhoneLcdWidget::DocumentRowAt(FIntPoint Dot) const
{
    for (const auto& Row : DocumentRows)
        if (Row.Key.Contains(Dot)) return Row.Value;
    return INDEX_NONE;
}

int32 UFrontRoomsPhoneLcdWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
    FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    if (Texture)
        FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(), &ScreenBrush, ESlateDrawEffect::None);
    return Layer;
}
