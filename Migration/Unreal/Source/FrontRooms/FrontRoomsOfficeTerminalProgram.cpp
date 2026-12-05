#include "FrontRoomsOfficeTerminalProgram.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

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

    struct FExpand
    {
        FDateTime Now;
        FString Program;
        int32 Unread = 0, N = 0, M = 0;

        FString operator()(FString String) const
        {
            if (!String.Contains(TEXT("{"))) return String;
            const int32 Month = Now.GetMonth();
            const int32 Day = Month == 2 && Now.GetDay() == 29 ? 28 : Now.GetDay();
            const FDateTime Game(1990, Month, Day);
            const int32 PreviousMonth = (Month + 7) % 12 + 1;
            const int32 PreviousYear = Month > 4 ? 1990 : 1989;
            const FDateTime Back(PreviousYear, PreviousMonth, FMath::Min(Day, FDateTime::DaysInMonth(PreviousYear, PreviousMonth)));
            const FDateTime EightDays = Game + FTimespan::FromDays(8);
            const FDateTime Drill = EightDays + FTimespan::FromDays(
                (static_cast<int32>(EDayOfWeek::Tuesday) - static_cast<int32>(EightDays.GetDayOfWeek()) + 7) % 7);
            const TCHAR* Months[] = {TEXT("January"), TEXT("February"), TEXT("March"), TEXT("April"), TEXT("May"), TEXT("June"),
                TEXT("July"), TEXT("August"), TEXT("September"), TEXT("October"), TEXT("November"), TEXT("December")};
            const auto Date = [](FDateTime D) { return FString::Printf(TEXT("%d/%02d/%02d"), D.GetMonth(), D.GetDay(), D.GetYear() % 100); };
            const auto MonthYear = [](FDateTime D) { return FString::Printf(TEXT("%d/%02d"), D.GetMonth(), D.GetYear() % 100); };
            const TPair<const TCHAR*, FString> Tokens[] = {
                {TEXT("CLOCK"), Clock(Now)}, {TEXT("DATE_NOW"), Date(Game)}, {TEXT("DATE_BACK4"), Date(Back)},
                {TEXT("MONTH_NOW"), MonthYear(Game)}, {TEXT("MONTH_BACK4"), MonthYear(Back)},
                {TEXT("DRILL_WEEKDAY"), TEXT("Tuesday")}, {TEXT("DRILL_MONTH"), Months[Drill.GetMonth() - 1]},
                {TEXT("DRILL_DAY"), FString::FromInt(Drill.GetDay())}, {TEXT("UNREAD"), FString::FromInt(Unread)},
                {TEXT("N"), FString::FromInt(N)}, {TEXT("M"), FString::FromInt(M)}, {TEXT("PROGRAM"), Program}
            };
            for (const auto& Token : Tokens)
            {
                String.ReplaceInline(*(FString(TEXT("{")) + Token.Key + TEXT("}")), *Token.Value, ESearchCase::CaseSensitive);
                String.ReplaceInline(*(FString(TEXT("{")) + Token.Key + TEXT(":U}")), *Token.Value.ToUpper(), ESearchCase::CaseSensitive);
            }
            return String;
        }
    };

    uint8 Glyph(TCHAR C)
    {
        if (C >= 0x20 && C <= 0x7e) return static_cast<uint8>(C);
        switch (C)
        {
        case 0x2191: return 0x18;
        case 0x2193: return 0x19;
        case 0x2192: return 0x1a;
        case 0x2190: return 0x1b;
        case 0xb7: return 0xfa;
        default: return '?';
        }
    }

    struct FCell { uint8 Glyph = ' ', Attr = Field; };
    struct FGrid
    {
        FCell Cells[Rows][Cols];

        void At(int32 Col, int32 Row, uint8 C, uint8 Attr)
        {
            if (Row >= 0 && Row < Rows && Col >= 0 && Col < Cols) Cells[Row][Col] = {C, Attr};
        }

        void Fill(int32 Col, int32 Row, int32 Count, uint8 C, uint8 Attr)
        {
            for (int32 Index = 0; Index < Count; ++Index) At(Col + Index, Row, C, Attr);
        }

        void Put(int32 Col, int32 Row, FStringView Words, uint8 Attr, int32 Count = Cols)
        {
            for (int32 Index = 0; Index < FMath::Min(Count, Words.Len()); ++Index)
                At(Col + Index, Row, Glyph(Words[Index]), Attr);
        }

        void Right(int32 Last, int32 Row, const FString& Words, uint8 Attr) { Put(Last - Words.Len() + 1, Row, Words, Attr); }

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

    void BlockText(FGrid& Grid, const TArray<uint8>& Face, const FBlockFace& Block, const FString& Text, int32 Row, uint8 Attr)
    {
        const int32 Width = Text.Len() * (Block.Width + 1) - 1;
        const int32 Start = (Cols - Width) / 2;
        for (int32 Letter = 0; Letter < Text.Len(); ++Letter)
            for (int32 Y = 0; Y < Block.Height; ++Y)
                for (int32 X = 0; X < Block.Width; ++X)
                    if (BlockPixel(Face, Block.Band, Text[Letter], X, Y))
                        Grid.At(Start + Letter * (Block.Width + 1) + X, Row + Y, 0xdb, Attr);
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
                int32 Cut = FMath::Min(RuleWidth, Sentence.Len());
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

    FString KeyName(const FString& Action)
    {
        if (Action == TEXT("Move")) return TEXT("\u2191 \u2193");
        if (Action == TEXT("Side")) return TEXT("\u2190 \u2192");
        if (Action == TEXT("Select")) return TEXT("Enter");
        if (Action == TEXT("Page")) return TEXT("PgUp/PgDn");
        if (Action == TEXT("Cancel")) return TEXT("Esc");
        if (Action == TEXT("Exit")) return TEXT("F3");
        if (Action == TEXT("Help")) return TEXT("F1");
        return {};
    }

    void Footer(FGrid& Grid, Panel Current, const FObject& Words)
    {
        const TCHAR* Actions[][4] = {{TEXT("Help"), TEXT("Select"), TEXT("Exit"), nullptr},
            {TEXT("Help"), TEXT("Cancel"), TEXT("Exit"), TEXT("Page")}, {TEXT("Help"), TEXT("Select"), TEXT("Cancel"), TEXT("Exit")},
            {TEXT("Cancel"), TEXT("Exit"), nullptr, nullptr}};
        int32 Col = 1;
        for (const TCHAR* Action : Actions[static_cast<uint8>(Current)])
        {
            if (!Action) break;
            const FString Key = KeyName(Action);
            const FString Label = FString(TEXT("=")) + Text(Words, *FString(Action).ToLower());
            Grid.Put(Col, 24, Key, Bright);
            Grid.Put(Col + Key.Len(), 24, Label, Field);
            Col += Key.Len() + Label.Len() + 2;
        }
    }

    void More(FGrid& Grid, const FObject& Words, bool bUp, bool bDown)
    {
        if (!bUp && !bDown) return;
        Grid.Right(78, 2, Text(Words, TEXT("more")) + (bUp && bDown ? TEXT(" - +") : bUp ? TEXT(" -") : TEXT(" +")), Bright);
    }

    void DrawMain(FGrid& Grid, const TArray<uint8>& Face, const FObject& Content, const State& Machine, const FExpand& Expand, FString& Message)
    {
        const auto Main = Object(Content, TEXT("main"));
        const auto& Memos = Array(Content, TEXT("memos"));
        const auto Head = BlockFace(Face, 256), Second = BlockFace(Face, 288);
        const int32 ItemCount = Memos.Num() + 2;
        const int32 Top = FMath::Clamp(BodyBottom - (ItemCount - 1) * 2, BodyTop, 16);
        const int32 HeadBottom = 2 + Head.Height;
        const int32 SecondTop = FMath::Max(HeadBottom, FMath::Min(HeadBottom + 1, Top - 1 - Second.Height));
        BlockText(Grid, Face, Head, Expand(Text(Main, TEXT("headline"))), 2, Bright);
        BlockText(Grid, Face, Second, Expand(Text(Main, Machine.Unread() > 0 ? TEXT("second") : TEXT("secondNone"))), SecondTop, Field);
        for (int32 I = 0; I < ItemCount; ++I)
        {
            const int32 Row = Top + I * 2;
            const uint8 Color = Machine.Selected() == I ? Bar : Field;
            if (Color == Bar) Grid.Fill(10, Row, 60, ' ', Color);
            if (I < Memos.Num())
            {
                const auto Memo = Memos[I]->AsObject();
                const FString Date = Expand(Text(Memo, TEXT("date")));
                if (!Machine.WasRead(I)) Grid.At(11, Row, 0xfe, Color);
                Grid.Put(13, Row, Expand(Text(Memo, TEXT("index"))), Color, FMath::Max(0, 54 - Date.Len()));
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

    void DrawHelp(FGrid& Grid, const FObject& Content, const State& Machine, const FExpand& Expand)
    {
        const auto Help = Object(Content, TEXT("help"));
        const auto& HelpRows = Array(Help, TEXT("rows"));
        const int32 Start = Machine.HelpScroll();
        const int32 Count = FMath::Min(State::HelpView, HelpRows.Num() - Start);
        constexpr int32 KeyCol = 4;
        int32 KeyWidth = 11, TextWidth = 0;
        Grid.Put(TextCol, 2, Expand(Text(Help, TEXT("heading"))), Bright, RuleWidth);
        More(Grid, Object(Content, TEXT("words")), Start > 0, Start + Count < HelpRows.Num());
        for (int32 I = 0; I < Count; ++I)
        {
            const auto Row = HelpRows[Start + I]->AsObject();
            KeyWidth = FMath::Max(KeyWidth, KeyName(Text(Row, TEXT("action"))).Len());
            TextWidth = FMath::Max(TextWidth, Expand(Text(Row, TEXT("text"))).Len());
        }
        const int32 DescriptionCol = FMath::Max(16, KeyCol + KeyWidth + 1);
        const int32 Last = FMath::Clamp(DescriptionCol + TextWidth + 1, 59, BoxRight);
        Grid.Box(2, Last, TableTop, TableTop + Count + 2);
        for (int32 I = 0; I < Count; ++I)
        {
            const auto Row = HelpRows[Start + I]->AsObject();
            Grid.Put(KeyCol, TableTop + 1 + I, KeyName(Text(Row, TEXT("action"))), Bright, DescriptionCol - KeyCol - 1);
            Grid.Put(DescriptionCol, TableTop + 1 + I, Expand(Text(Row, TEXT("text"))), Field, Last - DescriptionCol);
        }
    }
}

TSharedPtr<FFrontRoomsOfficeTerminalProgram> FFrontRoomsOfficeTerminalProgram::Load(int32 ContentKey, FString& Error)
{
    Error.Reset();
    const FString Directory = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Terminal");
    auto Program = MakeShared<FFrontRoomsOfficeTerminalProgram>();
    Program->Source = ContentKey >= 1 && ContentKey <= 3 ? FString::Printf(TEXT("terminal_%d"), ContentKey) : TEXT("interoffice");
    const FString JsonPath = Directory / (Program->Source + TEXT(".json"));
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *JsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Program->Content) ||
        Text(Program->Content, TEXT("program")).IsEmpty() || Array(Program->Content, TEXT("memos")).Num() != 2)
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

frontrooms::migration::terminal::Shape FFrontRoomsOfficeTerminalProgram::GetShape(FDateTime Now) const
{
    Shape Result;
    const FExpand Expand{Now, Text(Content, TEXT("program"))};
    for (const auto& Memo : Array(Content, TEXT("memos")))
        Result.memoMaxScroll.push_back(FMath::Max(0, MemoLines(Memo->AsObject(), Expand).Num() - State::BodyRows));
    Result.printJobs = FMath::Min(Array(Object(Content, TEXT("list")), TEXT("jobs")).Num(), MaxJobs);
    Result.helpRows = Array(Object(Content, TEXT("help")), TEXT("rows")).Num();
    return Result;
}

void FFrontRoomsOfficeTerminalProgram::Raster(const State& Machine, FDateTime Now, TArray<FColor>& Output) const
{
    const FExpand Expand{Now, Text(Content, TEXT("program")), Machine.Unread(), Machine.Memo() + 1, Machine.MemoCount()};
    const auto Current = Machine.CurrentPanel();
    const TCHAR* Names[] = {TEXT("main"), TEXT("doc"), TEXT("list"), TEXT("help")};
    const FString PanelTitle = Expand(Text(Object(Content, TEXT("titles")), Names[static_cast<uint8>(Current)]));
    FGrid Grid{};
    Grid.Fill(0, 0, Cols, ' ', Title);
    Grid.Put(1, 0, Expand(Expand.Program), Title);
    Grid.Put((Cols - PanelTitle.Len()) / 2, 0, PanelTitle, Title);
    Grid.Right(78, 0, Clock(Now), Title);
    FString Message;
    switch (Current)
    {
    case Panel::Main: DrawMain(Grid, Face, Content, Machine, Expand, Message); break;
    case Panel::Doc: DrawDoc(Grid, Content, Machine, Expand); break;
    case Panel::List: DrawList(Grid, Content, Machine, Expand, Message); break;
    case Panel::Help: DrawHelp(Grid, Content, Machine, Expand); break;
    }
    if (const auto Refusal = Machine.CurrentRefusal())
    {
        const TCHAR* Keys[] = {TEXT("notAuthorized"), TEXT("topOfData"), TEXT("bottomOfData")};
        Message = Expand(Text(Object(Content, TEXT("refusals")), Keys[static_cast<uint8>(*Refusal)]));
    }
    Grid.Put(1, 23, Message, Bright, 77);
    Footer(Grid, Current, Object(Content, TEXT("words")));

    Output.SetNumUninitialized(Width * Height);
    for (int32 Row = 0; Row < Rows; ++Row)
        for (int32 Col = 0; Col < Cols; ++Col)
        {
            const FCell Cell = Grid.Cells[Row][Col];
            const int32 FaceX = (Cell.Glyph % 16) * 8, FaceY = (Cell.Glyph / 16) * 16;
            const bool bRepeat = Cell.Glyph >= 0xc0 && Cell.Glyph <= 0xdf;
            for (int32 Y = 0; Y < 16; ++Y)
                for (int32 X = 0; X < 9; ++X)
                {
                    const bool bInk = (X < 8 || bRepeat) &&
                        Face[(FaceY + Y) * AtlasWidth + FaceX + FMath::Min(X, 7)] != 0;
                    Output[(Row * 16 + Y) * Width + Col * 9 + X] = Vga[bInk ? Cell.Attr & 15 : Cell.Attr >> 4];
                }
        }
}

FFrontRoomsPhoneDocument FFrontRoomsOfficeTerminalProgram::BuildPhoneMemo(int32 Index, int32 Floor, FDateTime Now) const
{
    FFrontRoomsPhoneDocument Result;
    const auto& Memos = Array(Content, TEXT("memos"));
    if (!Memos.IsValidIndex(Index)) return Result;
    const auto Memo = Memos[Index]->AsObject();
    const FExpand Expand{Now, Text(Content, TEXT("program"))};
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
    const int32 Notes = Source == TEXT("terminal_1") ? (Index == 0 ? 4 : 1) : (Index == 0 ? 3 : 0);
    if (Body.IsValidIndex(Notes) && !Body[Notes]->AsString().IsEmpty())
        Result.Note = (Sign.IsEmpty() ? FString() : Sign + Joiner) + Expand(Body[Notes]->AsString());
    return Result;
}
