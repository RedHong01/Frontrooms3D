#include "FrontRoomsCaughtTvWords.h"

#include "Fonts/FontCache.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
    namespace motion = frontrooms::migration::caughtTv::words;
    using frontrooms::migration::caughtTv::Set;

    constexpr float SheetWide = 1920.f, SheetHigh = 1080.f;

    // One set's type as its film has it: sizes, baselines, and strengths as the film blends them, in linear light beside and under the set,
    // by eye on its glass.
    struct FLook
    {
        bool bCentred;                                  // the rows stand round a middle, else on a left edge
        float At;                                       // that middle or edge, of the content frame's width
        float Title, TitleY, TitleA, Subtitle, SubtitleY, SubtitleA, Number, NumberY, NumberA, Label, LabelY, LabelA;
        int32 InRow;                                    // numbers in a row
        float Pitch, RowPitch, LogA, Word, WordY;
    };

    constexpr FLook Beside{false, .6296f, 118.f, 304.f, .93f, 30.f, 364.f, .52f, 46.f, 451.f, .89f, 21.f, 493.f, .41f, 2, 268.f, 104.f, .41f, 34.f, 0.f};
    constexpr FLook Under{true, .472f, 105.f, 829.f, .93f, 30.f, 881.f, .59f, 41.f, 943.f, .89f, 22.f, 984.f, .52f, 4, 250.f, 0.f, 0.f, 34.f, 1026.f};
    constexpr FLook OnItsGlass{true, .5f, 230.f, 334.f, 1.f, 54.f, 450.f, .80f, 64.f, 564.f, .95f, 30.f, 623.f, .75f, 4, 300.f, 0.f, .85f, 60.f, 912.f};

    TSharedRef<FSlateFontMeasure> Ruler() { return FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); }

    float WidthOf(FStringView Text, const FSlateFontInfo& Font) { return float(Ruler()->Measure(Text, Font).X); }

    // How far a row's baseline lies under its box's top.
    float Depth(const FSlateFontInfo& Font) { return float(Ruler()->GetMaxCharacterHeight(Font) + Ruler()->GetBaseline(Font)); }

    const FCharacterEntry& Letter(const FSlateFontInfo& Font, TCHAR Character)
    {
        return FSlateApplication::Get().GetRenderer()->GetFontCache()->GetCharacterList(Font, 1.f).GetCharacter(Character, Font.FontFallback);
    }

    // Chinese and Japanese letters and marks; Korean breaks at its spaces.
    bool IsWide(TCHAR C) { return C >= 0x2E80 && (C < 0xAC00 || C > 0xD7A3); }

    // How good a row's end before letter At is: 3 after a full stop, 2 after a comma or a middle dot, 1 elsewhere, 0 not at all.
    int32 EndsRow(const FString& Text, int32 At)
    {
        // What never starts a row: the closing marks, the middle dot (it rides with the word before it), the small kana.
        static const FString NoStart(TEXT("\x3002\xFF0C\x3001\xFF01\xFF1F\xFF1A\xFF1B\xFF09\x300D\x300F\x3011\x2026\x30FC.,!?:;)\x00B7")
            TEXT("\x3041\x3043\x3045\x3047\x3049\x3063\x3083\x3085\x3087\x30A1\x30A3\x30A5\x30A7\x30A9\x30C3\x30E3\x30E5\x30E7"));
        int32 Found;
        const TCHAR Last = Text[At - 1], First = Text[At];
        if (First != TEXT(' ') && !(IsWide(Last) && IsWide(First))) return 0;
        const TCHAR Next = First == TEXT(' ') && At + 1 < Text.Len() ? Text[At + 1] : First;
        if (NoStart.FindChar(Next, Found)) return 0;
        if (Last == TEXT('.') || Last == TCHAR(0x3002)) return 3;
        return Last == TEXT(',') || Last == TCHAR(0xFF0C) || Last == TCHAR(0x3001) || Last == TCHAR(0x00B7) ? 2 : 1;
    }

    // The rows a column holds of one line: each ends after the last full stop that fits, else the last comma, else the last space, or between two
    // letters of Chinese or Japanese. A word longer than the column is cut where the column ends.
    TArray<FString> Rows(const FString& Text, const FSlateFontInfo& Font, float Width)
    {
        TArray<FString> Out;
        for (int32 From = 0; From < Text.Len();)
        {
            int32 Cut = Text.Len();
            if (WidthOf(FStringView(Text).Mid(From), Font) > Width)
            {
                Cut = From + 1;
                int32 Best = 0;
                for (int32 At = From + 1; At < Text.Len() && WidthOf(FStringView(Text).Mid(From, At - From), Font) <= Width; ++At)
                {
                    const int32 Rank = EndsRow(Text, At);
                    if (Rank < Best) continue;
                    Best = Rank;
                    Cut = At;
                }
            }
            Out.Add(Text.Mid(From, Cut - From));
            for (From = Cut; From < Text.Len() && Text[From] == TEXT(' ');) ++From;
        }
        return Out;
    }
}

void FFrontRoomsCaughtTvFacts::Tell(FStringView Line)
{
    Line = Line.TrimStartAndEnd();
    if (Line.IsEmpty()) return;
    int32 Label = 0;
    while (Label < Line.Len() && Line[Label] != TEXT(':') && Line[Label] != TCHAR(0xFF1A)) ++Label;
    Label = Label < Line.Len() ? Label + 1 : 0;
    Log.Emplace(FString(Line.Left(Label)), FString(Line.RightChop(Label).TrimStart()));
}

float FFrontRoomsCaughtTvWords::Put(FCard& Card, const FString& Text, const FSlateFontInfo& Font, float X, float Baseline, float Strength, bool bCentred)
{
    const float Wide = WidthOf(Text, Font);
    Card.Rows.Add({Text, Font, FVector2D(FMath::RoundToFloat(bCentred ? X - Wide * .5f : X), FMath::RoundToFloat(Baseline) - Depth(Font)), Strength});
    return Wide;
}

float FFrontRoomsCaughtTvWords::Paragraph(FCard& Card, const FString& Text, const FSlateFontInfo& Font, float X, float Width, float Baseline,
    float Pitch, float Strength)
{
    float Last = Baseline;
    for (const FString& Row : Rows(Text, Font, Width))
    {
        Last = Baseline;
        Put(Card, Row, Font, X, Baseline, Strength, false);
        Baseline += Pitch;
    }
    return Last;
}

int32 FFrontRoomsCaughtTvWords::MeasureLog(const FFrontRoomsCaughtTvFacts& Facts, const FSlateFontInfo& Font, float Width, float& ValueX,
    float& Block) const
{
    ValueX = 0.f;
    for (const auto& Line : Facts.Log) ValueX = FMath::Max(ValueX, WidthOf(Line.Key, Font));
    ValueX += WidthOf(TEXTVIEW(" "), Font);
    Block = ValueX;
    int32 Count = 0;
    for (const auto& Line : Facts.Log)
        for (const FString& Row : Rows(Line.Value, Font, Width - ValueX))
        {
            ++Count;
            Block = FMath::Max(Block, ValueX + WidthOf(Row, Font));
        }
    return Count;
}

// Two left-aligned columns, a line a card whatever its rows, the first a gap under what stands above. Returns the last baseline.
float FFrontRoomsCaughtTvWords::Log(const FFrontRoomsCaughtTvFacts& Facts, float Size, float X, float Width, float Above, float Gap, float Pitch,
    float Strength, bool bCentred)
{
    if (Facts.Log.IsEmpty()) return Above;
    const FSlateFontInfo Font = Facts.Detail(Size * Scale);
    float ValueX, Block;
    MeasureLog(Facts, Font, Width, ValueX, Block);
    if (bCentred) X -= Block * .5f;
    float Y = Above + (Gap - Pitch) * Scale;
    for (const auto& Line : Facts.Log)
    {
        Y += Pitch * Scale;
        FCard& Card = Cards.AddDefaulted_GetRef();
        Put(Card, Line.Key, Font, X, Y, Strength, false);
        Y = Paragraph(Card, Line.Value, Font, X + ValueX, Width - ValueX, Y, Pitch * Scale, Strength);
    }
    return Y;
}

// The last card: the retry's key as a solid cap and the word, its capitals on the cap's middle.
void FFrontRoomsCaughtTvWords::Retry(const FFrontRoomsCaughtTvFacts& Facts, float Size, float X, float Middle, bool bCentred)
{
    FCard& Card = Cards.AddDefaulted_GetRef();
    const float Cap = 2.f * FMath::RoundToFloat(Size * .95f * Scale * .5f);
    const FSlateFontInfo KeyFont = Facts.Mono(Cap * .62f), WordFont = Facts.Display(Size * Scale);
    const float KeyText = WidthOf(Facts.Key, KeyFont), Key = FMath::Max(Cap, FMath::CeilToFloat(KeyText + Cap * .46f));
    const float Gap = Size * .38f * Scale, Word = WidthOf(Facts.Retry, WordFont), Line = Key + Gap + Word;
    const float Left = FMath::RoundToFloat(bCentred ? X - Line * .5f : X), Centre = FMath::RoundToFloat(Middle);
    Card.Block = FBox2D(FVector2D(Left, Centre - Cap * .5f), FVector2D(Left + Key, Centre + Cap * .5f));
    Card.BlockStrength = 1.f;
    const auto Caps = [](const FSlateFontInfo& Font)
    {
        const FCharacterEntry& H = Letter(Font, TEXT('H'));
        return H.Valid && H.VerticalOffset > 0 ? float(H.VerticalOffset) : Depth(Font) * .7f;
    };
    Put(Card, Facts.Key, KeyFont, Left + Key * .5f, Centre + Caps(KeyFont) * .5f, 1.f, true);
    Card.Rows.Last().bOnKey = true;
    Put(Card, Facts.Retry, WordFont, Left + Key + Gap, Centre + Caps(WordFont) * .5f, 1.f, false);
    const FVector2D Air(Cap * .5f);
    Hit = FBox2D(Card.Block.Min - Air, FVector2D(Left + Line, Centre + Cap * .5f) + Air);
}

void FFrontRoomsCaughtTvWords::Lay(const FPlan& Plan, const FFrontRoomsCaughtTvFacts& Facts, FIntPoint Frame)
{
    TArray<FCard> Before = MoveTemp(Cards);
    Cards.Reset();
    Frame = FIntPoint(FMath::Max(320, Frame.X), FMath::Max(180, Frame.Y));      // a minimised window has no size
    bGlass = Plan.set == Set::Office;
    const FLook& Look = bGlass ? OnItsGlass : Plan.set == Set::Station ? Under : Beside;
    float X, Width, Top = 0.f;
    if (bGlass)
    {
        // The glass is at most .72 of the screen high: 1080 rows do up to 1440 lines, half as many again above.
        const int32 Lines = Frame.Y > 1440 ? 1620 : 1080;
        Page = FIntPoint(Lines * 16 / 9, Lines);
        Scale = Lines / SheetHigh;
        X = Look.At * Page.X;
        Width = Look.InRow * Look.Pitch * Scale;
    }
    else
    {
        // The interface's scale: by the height when wider than 16:9, else by both sides alike. Its content keeps to a frame half way between
        // 16:9 and the whole screen; its 1080 lines stand round the screen's middle, where the stage keeps its set.
        Page = Frame;
        Scale = int64(Frame.X) * 9 > int64(Frame.Y) * 16 ? Frame.Y / SheetHigh : FMath::Sqrt(Frame.X / SheetWide * (Frame.Y / SheetHigh));
        const float Right = FMath::Min(float(Frame.X), (9.f * Frame.X + 16.f * Frame.Y) / 18.f), Left = Frame.X - Right;
        X = FMath::RoundToFloat(Left + Look.At * (Right - Left));
        Width = Look.bCentred ? Look.InRow * Look.Pitch * Scale : Right - 70.f * Scale - X;
        Top = (Frame.Y - SheetHigh * Scale) * .5f;
    }
    const auto Down = [&](float Units) { return Top + Units * Scale; };

    // Type this large shows its side bearing: on an edge it is the ink that stands there.
    const FSlateFontInfo Title = Facts.Display(Look.Title * Scale);
    const float Bearing = Look.bCentred || Facts.Title.IsEmpty() ? 0.f : float(Letter(Title, Facts.Title[0]).HorizontalOffset);
    Put(Cards.AddDefaulted_GetRef(), Facts.Title, Title, X - Bearing, Down(Look.TitleY), Look.TitleA, Look.bCentred);
    Put(Cards.AddDefaulted_GetRef(), Facts.Subtitle, Facts.Display(Look.Subtitle * Scale), X, Down(Look.SubtitleY), Look.SubtitleA, Look.bCentred);

    const FSlateFontInfo Number = Facts.Serif(Look.Number * Scale), Label = Facts.Display(Look.Label * Scale);
    for (int32 Index = 0; Index < Facts.Numbers.Num(); ++Index)
    {
        const int32 Column = Index % Look.InRow, Row = Index / Look.InRow;
        if (Column == 0) Cards.AddDefaulted();
        const float At = X + (Look.bCentred ? Column - 1.5f : float(Column)) * Look.Pitch * Scale;
        Put(Cards.Last(), Facts.Numbers[Index], Number, At, Down(Look.NumberY + Row * Look.RowPitch), Look.NumberA, Look.bCentred);
        Put(Cards.Last(), Facts.Labels[Index], Label, At, Down(Look.LabelY + Row * Look.RowPitch), Look.LabelA, Look.bCentred);
    }

    float Middle = Down(Look.WordY);
    if (Plan.set == Set::Cart)
    {
        FCard& Sentence = Cards.AddDefaulted_GetRef();
        Sentence.bHairline = true;
        const float Line = FMath::RoundToFloat(Down(634.f));
        Sentence.Block = FBox2D(FVector2D(X, Line), FVector2D(X + FMath::RoundToFloat(FMath::Min(496.f * Scale, Width)),
            Line + FMath::Max(1.f, FMath::RoundToFloat(Scale))));
        const float Last = Paragraph(Sentence, Facts.Where, Facts.Serif(27.f * Scale), X, Width, Down(686.f), 36.f * Scale, .69f);
        Middle = Log(Facts, 20.f, X, Width, Last, 64.f, 31.f, Look.LogA, false) + 75.f * Scale;
    }
    else if (bGlass && !Facts.Log.IsEmpty())
    {
        // Up to three rows as filmed. More: the whole log smaller, and TRY AGAIN gives way.
        float ValueX, Block;
        const bool bFew = MeasureLog(Facts, Facts.Detail(36.f * Scale), Width, ValueX, Block) <= 3;
        const float Last = Log(Facts, bFew ? 36.f : 28.f, X, Width, Down(673.f), bFew ? 64.f : 59.f, bFew ? 51.5f : 40.f, Look.LogA, true);
        Middle = FMath::Max(Middle, Last + 60.f * Scale);
    }
    Retry(Facts, Look.Word, X, Middle, Look.bCentred);

    // The window changed: the same words for the new shape, as far as they had come.
    if (Before.Num() != Cards.Num()) return;
    for (int32 Index = 0; Index < Cards.Num(); ++Index)
    {
        Cards[Index].X = Before[Index].X;
        Cards[Index].Seen = Before[Index].Seen;
        Cards[Index].LeftX = Before[Index].LeftX;
        Cards[Index].LeftSeen = Before[Index].LeftSeen;
    }
}

void FFrontRoomsCaughtTvWords::Deal(float Seconds, bool bStill)
{
    if (bLeaving) return;
    for (int32 Index = 0; Index < Cards.Num(); ++Index)
    {
        FCard& Card = Cards[Index];
        const auto Now = motion::Dealt(Index, Cards.Num(), Seconds, bStill);
        Card.X = Now.x;
        Card.Seen = Now.seen;
        if (Card.bHairline) Card.BlockStrength = motion::Hairline(Index, Cards.Num(), Seconds, bStill);
    }
}

void FFrontRoomsCaughtTvWords::Undeal(float Seconds)
{
    for (int32 Index = 0; Index < Cards.Num(); ++Index)
    {
        FCard& Card = Cards[Index];
        if (!bLeaving)
        {
            Card.LeftX = Card.X;
            Card.LeftSeen = Card.Seen;
        }
        const auto Now = motion::Undealt({Card.LeftX, Card.LeftSeen}, Index, Cards.Num(), Seconds);
        Card.X = Now.x;
        Card.Seen = Now.seen;
    }
    bLeaving = true;
}

int32 FFrontRoomsCaughtTvWords::Paint(const FGeometry& Sheet, FSlateWindowElementList& Elements, int32 Layer) const
{
    // The films' paper, .94 of the display's own steps. The interface blends in those steps: a strength given in linear light is its root there.
    const float Paper = bGlass ? 1.f : FLinearColor::FromSRGBColor(FColor(240, 240, 240)).R;
    const FLinearColor Dark = FLinearColor::FromSRGBColor(FColor(10, 10, 10));
    const auto Alpha = [this](float Strength) { return bGlass ? Strength : FMath::Pow(Strength, 1.f / 2.2f); };
    const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    for (const FCard& Card : Cards)
    {
        if (Card.Seen <= 0.f) continue;
        const FVector2D Slide(Card.X * Scale, 0.);
        if (Card.Block.bIsValid)
            FSlateDrawElement::MakeBox(Elements, Layer, Sheet.ToPaintGeometry(FVector2f(Card.Block.GetSize()),
                FSlateLayoutTransform(FVector2f(Card.Block.Min + Slide))), White, ESlateDrawEffect::None,
                FLinearColor(Paper, Paper, Paper, Alpha(Card.BlockStrength) * Card.Seen));
        for (const FRow& Row : Card.Rows)
        {
            const FLinearColor Ink = Row.bOnKey ? Dark : FLinearColor(Paper, Paper, Paper);
            FSlateDrawElement::MakeText(Elements, Layer + 1, Sheet.ToPaintGeometry(FVector2f(Page), FSlateLayoutTransform(FVector2f(Row.At + Slide))),
                Row.Text, Row.Font, ESlateDrawEffect::None, Ink.CopyWithNewOpacity(Alpha(Row.Strength) * Card.Seen));
        }
    }
    return Layer + 1;
}

#if WITH_DEV_AUTOMATION_TESTS
TArray<FFrontRoomsCaughtTvWords::FPiece> FFrontRoomsCaughtTvWords::ReadForTest() const
{
    TArray<FPiece> Pieces;
    for (int32 Card = 0; Card < Cards.Num(); ++Card)
    {
        for (const FRow& Row : Cards[Card].Rows)
        {
            FPiece& Piece = Pieces.AddDefaulted_GetRef();
            Piece.Words = Row.Text;
            Piece.Card = Card;
            Piece.bOnKey = Row.bOnKey;
            Piece.Left = float(Row.At.X);
            Piece.Baseline = float(Row.At.Y) + Depth(Row.Font);
            for (int32 At = 0; At < Row.Text.Len(); ++At)
            {
                const FCharacterEntry& Glyph = Letter(Row.Font, Row.Text[At]);
                if (!Glyph.Valid || Glyph.USize <= 0 || Glyph.VSize <= 0) continue;
                const double X = Row.At.X + WidthOf(FStringView(Row.Text).Left(At), Row.Font) + Glyph.HorizontalOffset;
                Piece.Ink += FBox2D(FVector2D(X, Piece.Baseline - Glyph.VerticalOffset),
                    FVector2D(X + Glyph.USize, Piece.Baseline - Glyph.VerticalOffset + Glyph.VSize));
            }
        }
        if (!Cards[Card].Block.bIsValid) continue;
        FPiece& Block = Pieces.AddDefaulted_GetRef();
        Block.Card = Card;
        Block.Ink = Cards[Card].Block;
        Block.Baseline = float(Block.Ink.Max.Y);
        Block.Left = float(Block.Ink.Min.X);
    }
    return Pieces;
}
#endif
