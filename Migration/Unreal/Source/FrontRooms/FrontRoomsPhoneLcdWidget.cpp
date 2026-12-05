#include "FrontRoomsPhoneVisuals.h"

#include "FrontRoomsPhoneLcdOptics.h"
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
    constexpr int32 DocumentColumns = 22;

    FString LevelName(int32 Floor)
    {
        return Floor <= 1 ? FString(TEXT("LEVEL 0")) : FString::Printf(TEXT("LEVEL B%d"), Floor - 1);
    }

    TArray<FString> Wrap(const FString& Text, int32 Columns)
    {
        TArray<FString> Paragraphs;
        Text.ParseIntoArray(Paragraphs, TEXT("\n"), false);
        TArray<FString> Lines;
        for (FString Paragraph : Paragraphs)
        {
            Paragraph.TrimStartAndEndInline();
            while (Paragraph.Len() > Columns)
            {
                int32 Split = Columns;
                while (Split > 0 && Paragraph[Split] != TEXT(' ')) --Split;
                if (Split == 0) Split = Columns;
                Lines.Add(Paragraph.Left(Split));
                Paragraph = Paragraph.Mid(Split).TrimStart();
            }
            Lines.Add(MoveTemp(Paragraph));
        }
        return Lines;
    }

    int32 MemoTop(const FFrontRoomsPhoneDocument& Document, int32 ScreenTop)
    {
        return ScreenTop + LinePitch * (Wrap(Document.Title, DocumentColumns).Num() + 1) + 4;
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
        TArray<TPair<FIntRect, int32>> DocumentRows;

        explicit FLcdRaster(const FFrontRoomsPhoneLcdFrame& Frame, bool bDrawMask = false)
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

        void Glyphs(int32 X, int32 Y, FStringView Words, FColor Color)
        {
            for (const TCHAR Char : Words)
            {
                const TCHAR Printable = Char == 0x00a0 ? TEXT(' ') : Char;
                const int32 Glyph = Printable >= 32 && Printable <= 126 ? Printable - 32 : TEXT('?') - 32;
                const uint8* Rows = Printable == 0x00b7 ? MiddleDotRows : VisitorGlyphs[Glyph];
                for (int32 Row = 0; Row < 12; ++Row)
                    for (int32 Column = 0; Column < TextAdvance; ++Column)
                        if (Rows[Row] & (1 << Column)) Dot(X + Column, Y + Row, Color);
                X += TextAdvance;
            }
        }

        void Centre(int32 Y, FStringView Words, FColor Color)
        {
            Glyphs((LcdWidth - Words.Len() * TextAdvance) / 2, Y, Words, Color);
        }

        void Icon(int32 X, int32 Y, const FPhoneIcon& Image, FColor Color)
        {
            for (int32 Row = 0; Row < Image.Height; ++Row)
                for (int32 Column = 0; Column < Image.Width; ++Column)
                    if (Image.Row[Row] & (1 << Column)) Dot(X + Column, Y + Row, Color);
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

        void Reader(int32 Top, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneDocument& Document)
        {
            int32 Y = Top;
            const TArray<FString> Title = Wrap(Document.Title, DocumentColumns);
            for (int32 Index = 0; Index < Title.Num(); ++Index)
            {
                const int32 Height = Index + 1 == Title.Num() ? LinePitch - 1 : LinePitch;
                Fill(0, Y, LcdWidth, Height, Ink);
                Glyphs(4, Y + 1, Title[Index], Field);
                Y += LinePitch;
            }
            ++Y;
            Glyphs(4, Y + 1, LevelName(Document.Floor), Ink);
            Y += LinePitch;
            for (int32 X = 4; X < LcdWidth - 4; X += 2) Dot(X, Y + 1, Ink);
            Y += 3;

            int32 Visible = 0;
            const int32 Last = UFrontRoomsPhoneLcdWidget::ReaderLastLine(Document, Top != MatrixTop, &Visible);
            const int32 First = FMath::Clamp(Frame.ReaderLine, 0, Last);
            const TArray<FString> Lines = Wrap(Document.Body, DocumentColumns);
            for (int32 Index = First; Index < FMath::Min(First + Visible, Lines.Num()); ++Index)
            {
                Glyphs(4, Y + 1, Lines[Index], Ink);
                Y += LinePitch;
            }
            ScrollBar(MemoTop(Document, Top), ListBottom, First, Lines.Num(), Visible);
            Fill(0, SoftKeyY, LcdWidth, 1, Ink);
            Icon(54, SoftKeyY + 5, Icon_k_back, Ink);
            Glyphs(65, SoftKeyY + 2, TEXT("BACK"), Ink);
        }

        void List(int32 Top, const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
        {
            const bool bNotes = Frame.Page == EFrontRoomsPhonePage::Notes;
            const TArray<const FFrontRoomsPhoneDocument*> Items = Records ? Records->List(bNotes)
                : TArray<const FFrontRoomsPhoneDocument*>{};
            const int32 ForeignCount = bNotes && !Frame.ForeignNoteLevel.IsEmpty() ? 1 : 0;
            const int32 Total = Items.Num() + ForeignCount;
            Glyphs(4, Top + 1, bNotes ? TEXT("NOTES") : TEXT("DOCUMENTS"), Ink);
            const int32 Unread = bNotes ? 0 : Items.Num() - Items.FilterByPredicate(
                [](const FFrontRoomsPhoneDocument* Item) { return Item->bOpened; }).Num();
            const FString Count = bNotes && Total > 0 ? FString::FromInt(Total)
                : Unread > 0 ? FString::Printf(TEXT("%d NEW"), Unread) : FString();
            Glyphs(LcdWidth - 4 - Count.Len() * TextAdvance, Top + 1, Count, Ink);
            Fill(0, Top + 13, LcdWidth, 1, Ink);
            Top += 16;
            if (Total == 0)
            {
                Centre((Top + ListBottom) / 2 - 6, bNotes ? TEXT("NO NOTES") : TEXT("NO DOCUMENTS"), Ink);
                return;
            }

            const int32 Selected = Items.IsEmpty() ? INDEX_NONE :
                FMath::Clamp(Frame.SelectedRow, 0, Items.Num() - 1) + ForeignCount;
            const int32 TextX = bNotes ? 11 : 12;
            constexpr int32 Gap = 4;
            constexpr int32 ItemColumns = 20;
            TArray<TArray<FString>> Rows;
            if (ForeignCount > 0) Rows.Add({Frame.ForeignNoteLevel, TEXT("YOU ARE HERE")});
            for (const FFrontRoomsPhoneDocument* Item : Items)
            {
                auto& Row = Rows.Add_GetRef(Wrap(bNotes ? Item->Note : Item->Title, ItemColumns));
                if (!bNotes) Row.Add(LevelName(Item->Floor));
            }
            int32 First = FMath::Max(0, Selected);
            int32 Height = Rows[First].Num() * LinePitch;
            for (; First > 0; --First)
            {
                const int32 Previous = Rows[First - 1].Num() * LinePitch + Gap;
                if (Top + Height + Previous > ListBottom) break;
                Height += Previous;
            }

            int32 Y = Top;
            int32 End = First;
            for (; End < Total; ++End)
            {
                const int32 ItemIndex = End - ForeignCount;
                const FFrontRoomsPhoneDocument* Item = ItemIndex >= 0 ? Items[ItemIndex] : nullptr;
                const int32 Lines = FMath::Min(Rows[End].Num(), (ListBottom - Y) / LinePitch);
                if (Lines <= 0 || (!bNotes && Lines < Rows[End].Num())) break;
                if (Item)
                    DocumentRows.Emplace(FIntRect(0, Y - 1, LcdWidth - 3,
                        FMath::Min(ListBottom, Y + Lines * LinePitch + Gap - 1)), ItemIndex);
                const bool bSelected = End == Selected;
                const FColor Mark = bSelected ? Field : Ink;
                if (bSelected) Fill(0, Y - 1, LcdWidth - 4, Lines * LinePitch, Ink);
                if (bNotes) Icon(5, Y + 6, Icon_bullet, Mark);
                else if (Item && !Item->bOpened) Icon(4, Y + 4, Icon_unread, Mark);
                const bool bStruck = bNotes && Item && Records->IsNoteUsed(*Item);
                for (int32 Index = 0; Index < Lines; ++Index)
                {
                    const FString& Line = Rows[End][Index];
                    Glyphs(TextX, Y + 1, Line, Mark);
                    if (bStruck) Fill(TextX, Y + 6, Line.Len() * TextAdvance - 1, 1, Mark);
                    Y += LinePitch;
                }
                Y += Gap;
            }
            ScrollBar(Top, ListBottom, First, Total, End - First);
            if (Frame.bReaderRefused)
            {
                const int32 CentreY = (Top + ListBottom) / 2 - 7;
                Fill(9, CentreY, LcdWidth - 18, LinePitch + 2, Ink);
                Centre(CentreY + 2, TEXT("STAND STILL TO READ"), Field);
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
            const FFrontRoomsPhoneMapLayout Layout = FFrontRoomsPhoneMapLayout::Make(
                Record, Top, Frame.MapZoom, Frame.bShowCurrent, Frame.MapPan);
            const int32 CellDots = Layout.CellDots;
            const TOptional<FIntPoint> Current = Frame.bShowCurrent ? Record.CurrentRoom : TOptional<FIntPoint>{};
            const auto At = [&](FIntPoint Cell) { return Layout.At(Layout.CellCentre(Cell)); };
            const auto TopLeft = [&](FIntPoint Cell) { return Layout.At(FVector2D(Cell.X, Cell.Y + 1.0)); };
            Clip = Layout.Area;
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
                    const FIntPoint From = Layout.At(Leg[Index - 1]) + Offset;
                    const FIntPoint Delta = Layout.At(Leg[Index]) + Offset - From;
                    const int32 Length = FMath::Max(1, FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y)));
                    for (int32 I = 0; I <= Length; ++I)
                    {
                        const int32 X = From.X + FMath::RoundToInt(double(Delta.X) * I / Length);
                        const int32 Y = From.Y + FMath::RoundToInt(double(Delta.Y) * I / Length);
                        Dot(X, Y, MapInk(X, Y));
                    }
                }
            }

            const auto MapMark = [&](FIntPoint Anchor, const FPhoneIcon& Mark)
            {
                const FIntPoint Pos = Anchor - FIntPoint(Mark.Width / 2, Mark.Height / 2);
                const FColor MarkInk = MapInk(Anchor.X, Anchor.Y);
                const FColor MarkField = MarkInk == Ink ? DotField : Ink;
                Fill(Pos.X - 1, Pos.Y - 1, Mark.Width + 2, Mark.Height + 2, MarkField);
                Icon(Pos.X, Pos.Y, Mark, MarkInk);
            };
            for (FIntPoint Cell : Record.Exits) MapMark(At(Cell), Icon_m_exit);
            for (FIntPoint Cell : Record.Stairs) MapMark(At(Cell), Icon_m_stair);
            if (Record.YouAreHere.IsSet()) MapMark(At(*Record.YouAreHere), Icon_m_yah);
            const FPhoneIcon* Marks[] = { &Icon_m_locked, &Icon_m_exit, &Icon_m_stair, &Icon_m_station, &Icon_m_doc };
            TMap<FIntPoint, int32> MarkOffsets;
            for (const FFrontRoomsPhoneMapMark& Mark : Record.Marks)
            {
                const bool bRoom = FFrontRoomsPhoneMapLayout::IsRoomMark(Mark.Kind);
                const auto MarkCentre = bRoom ? FFrontRoomsPhoneMapLayout::RoomCentre(Record, Mark.Address)
                    : TOptional<FVector2D>{ Layout.CellCentre(Mark.Address) };
                if (!MarkCentre.IsSet()) continue;
                FIntPoint Pos = Layout.At(*MarkCentre);
                if (bRoom)
                {
                    int32& Offset = MarkOffsets.FindOrAdd(Mark.Address, Current.IsSet() && *Current == Mark.Address ? -9 : 0);
                    Pos.X += Offset;
                    Offset -= 9;
                }
                MapMark(Pos, *Marks[static_cast<int32>(Mark.Kind)]);
            }

            if (Current.IsSet())
            {
                if (const auto ArrowCentre = FFrontRoomsPhoneMapLayout::RoomCentre(Record, *Current); ArrowCentre.IsSet())
                {
                    const FPhoneIcon* Arrows[] = { &Icon_arrow_n, &Icon_arrow_ne, &Icon_arrow_e, &Icon_arrow_se,
                        &Icon_arrow_s, &Icon_arrow_sw, &Icon_arrow_w, &Icon_arrow_nw };
                    MapMark(Layout.At(*ArrowCentre), *Arrows[FMath::Clamp(Frame.MapBearing, 0, 7)]);
                }
            }

            const FPhoneIcon* Stamps[] = { &Icon_s_door, &Icon_s_key, &Icon_s_note, &Icon_s_q };
            for (const auto& Tile : Layout.StampTiles(Record, Current))
            {
                Fill(Tile.Bounds.Min.X - 1, Tile.Bounds.Min.Y - 1, Tile.Bounds.Width() + 2, Tile.Bounds.Height() + 2, DotField);
                Fill(Tile.Bounds.Min.X, Tile.Bounds.Min.Y, Tile.Bounds.Width(), Tile.Bounds.Height(), Ink);
                Icon(Tile.Bounds.Min.X + 2, Tile.Bounds.Min.Y + 2, *Stamps[static_cast<int32>(Tile.Stamp)], Field);
            }

            if (Frame.bGarbleMap) GarbleMap(Clip, CellDots);
            Clip = FIntRect(0, 0, LcdWidth, LcdHeight);
            if (Current.IsSet())
            {
                if (const FString* Name = Record.RoomNames.Find(*Current))
                {
                    Icon(4, FFrontRoomsPhoneMapLayout::NameY + 4, Icon_here, Ink);
                    Glyphs(13, FFrontRoomsPhoneMapLayout::NameY + 1, Name->Left(21), Ink);
                }
            }
        }

        void Held(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records)
        {
            int32 Top = MatrixTop;
            if (Frame.bLow || Frame.bRecharge)
            {
                Fill(0, Top, LcdWidth, 13, Ink);
                Centre(Top + 1, Frame.bRecharge ? TEXT("RECHARGE") : TEXT("LOW BATTERY"), Field);
                Top += 14;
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
                Icon(4, Top + 3, Icon_tri_l, Ink);
                Icon(LcdWidth - 8, Top + 3, Icon_tri_r, Ink);
                Centre(Top + 1, LevelName(Frame.Floor), Ink);
                const FFrontRoomsPhoneFloorRecord* Map = Records ? Records->Floor(Frame.Floor) : nullptr;
                if (Map && !Map->Cells.IsEmpty()) DrawMap(Top + LinePitch, Frame, *Map);
                else Centre((Top + LinePitch + 149) / 2 - 5, TEXT("NO PLAN STORED"), Ink);
                const FPhoneIcon* Stamps[] = { &Icon_s_door, &Icon_s_key, &Icon_s_note, &Icon_s_q };
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(Stamps); ++Index)
                {
                    const int32 X = 4 + Index * 13;
                    const bool bArmed = Index == Frame.ArmedStamp;
                    const int32 Y = FFrontRoomsPhoneMapLayout::PaletteY;
                    if (bArmed) Fill(X, Y, 11, 11, Ink);
                    else LineBox(X, Y, 11, 11);
                    const FPhoneIcon& Stamp = *Stamps[Index];
                    Icon(X + (11 - Stamp.Width) / 2, Y + (11 - Stamp.Height) / 2, Stamp, bArmed ? Field : Ink);
                }
            }
            else
            {
                List(Top, Frame, Records);
            }

            Fill(0, SoftKeyY, LcdWidth, 1, Ink);
            const TCHAR* Labels[] = { TEXT("MAP"), TEXT("NOTES"), TEXT("DOCS") };
            const FPhoneIcon* Icons[] = { &Icon_k_map, &Icon_k_notes, &Icon_k_docs };
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const int32 Left = 48 * Index;
                const bool bSelected = Index == static_cast<int32>(Frame.Page);
                const FColor Mark = bSelected ? Field : Ink;
                if (bSelected) Fill(Left, SoftKeyY + 2, Index == 2 ? 48 : 47, 13, Ink);
                const FStringView Title(Labels[Index]);
                const int32 X = Left + (48 - (Title.Len() * TextAdvance + 11)) / 2;
                Icon(X, SoftKeyY + 5, *Icons[Index], Mark);
                Glyphs(X + 11, SoftKeyY + 2, Title, Mark);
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
    TArray<uint8> Dots;
    Dots.Reserve(Screen.Pixels.Num());
    for (const FColor& Pixel : Screen.Pixels) Dots.Add(Pixel.R);
    return Dots;
}

int32 UFrontRoomsPhoneLcdWidget::ReaderLastLine(const FFrontRoomsPhoneDocument& Document, bool bWarning, int32* VisibleLines)
{
    const int32 Top = MemoTop(Document, MatrixTop + (bWarning ? LinePitch : 0));
    const int32 Fit = FMath::Max(0, (ListBottom - Top + 2) / LinePitch);
    if (VisibleLines) *VisibleLines = Fit;
    return FMath::Max(0, Wrap(Document.Body, DocumentColumns).Num() - Fit);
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
        LastFrame = MoveTemp(Layout);
        return false;
    }

    if (LastFrame && *LastFrame == Frame && Texture) return false;
    FLcdRaster Screen(Frame);
    if (!Frame.bDead) Screen.Strip(Frame.Segments, Frame.Date, Frame.WrongDate, Frame.bRecharge);
    DrawMatrix(Screen, Frame, Records);

    // Native BGRA texture on the handset's screen surface, point sampled at the dot grid.
    if (!Texture)
    {
        const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Screen.Pixels.GetData()), Screen.Pixels.Num() * sizeof(FColor));
        Texture = UTexture2D::CreateTransient(LcdWidth, LcdHeight, PF_B8G8R8A8, NAME_None, Bytes);
        if (!Texture) return false;
        Texture->Filter = TF_Nearest;
        Texture->SRGB = true;
        Texture->UpdateResource();
        ScreenBrush.DrawAs = ESlateBrushDrawType::Image;
        ScreenBrush.SetResourceObject(Texture);
    }
    else
    {
        auto* Pixels = new TArray<FColor>(MoveTemp(Screen.Pixels));
        const auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, LcdWidth, LcdHeight);
        Texture->UpdateTextureRegions(0, 1, Region, LcdWidth * sizeof(FColor), sizeof(FColor),
            reinterpret_cast<uint8*>(Pixels->GetData()), [Pixels](uint8*, const FUpdateTextureRegion2D* Updated)
            {
                delete Pixels;
                delete Updated;
            });
    }
    DocumentRows = MoveTemp(Screen.DocumentRows);
    LastFrame = Frame;
    InvalidateLayoutAndVolatility();
    return true;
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
