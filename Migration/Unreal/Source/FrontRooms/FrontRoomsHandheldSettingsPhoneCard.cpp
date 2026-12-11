#include "FrontRoomsHandheldSettingsPhoneCard.h"

#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "../../../UnrealCore/FrontRoomsHandheldSettingsLayout.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneMotion.hpp"

#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
    using namespace FrontRoomsHandheldSettingsPhoneCard;
    using ESubject = FrontRoomsSettingsPhonePreview::ESubject;
    namespace Layout = frontrooms::migration::handheld_settings;

    constexpr float ColumnMax = 320.f, PhoneGap = 12.f, TitleGap = 10.f;
    constexpr float CardMax = 260.f, LeftPad = 14.f, RightPad = 8.f, VerticalPad = 10.f, NameGap = 8.f;
    constexpr float CellInside = 9.f, CellNoteGap = 12.f, SingleCell = 44.f, DoubleCell = 52.f;
    const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
    const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(10, 10, 10));
    const FLinearColor CardInk = FLinearColor::FromSRGBColor(FColor(14, 14, 13));
    const FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(244, 223, 59));

    FLinearColor CardBackground(float Opacity)
    {
        // Merge the two Unity canvas layers in linear light before Slate encodes the tint for the viewport.
        // Box applies the group opacity afterwards, so keep the shared factor out of the weights here.
        constexpr float BodyOpacity = .88f, WashOpacity = .07f;
        const float BodyWeight = BodyOpacity * (1.f - WashOpacity * Opacity);
        const float Coverage = BodyWeight + WashOpacity;
        return ((CardInk * BodyWeight + Paper * WashOpacity) / Coverage).CopyWithNewOpacity(Coverage);
    }

    FString Local(FStringView Text, FStringView Language)
    {
        return FrontRoomsPhoneText::Translate(Text, Language);
    }

    const TCHAR* CjkMonoFile(FStringView Language)
    {
        if (Language == TEXTVIEW("zh-Hans")) return TEXT("NotoSansSC-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hant")) return TEXT("NotoSansTC-Regular.otf");
        if (Language == TEXTVIEW("ja")) return TEXT("NotoSansJP-Regular.otf");
        if (Language == TEXTVIEW("ko")) return TEXT("NotoSansKR-Regular.otf");
        return nullptr;
    }

    FSlateFontInfo NoteFont(FStringView Language, float PointScale)
    {
        const auto* Filename = CjkMonoFile(Language);
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") /
            (Filename ? Filename : TEXT("IBMPlexMono-Regular.ttf"));
        const float Points = 11.f * .75f * PointScale;
        static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        if (const auto* Cached = Fonts.Find(Path)) return FSlateFontInfo(*Cached, Points);
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), Points);
        const auto Font = MakeShared<FCompositeFont>(NAME_None, FPaths::ConvertRelativePathToFull(Path),
            EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        Fonts.Add(Path, Font);
        return FSlateFontInfo(Font, Points);
    }

    struct FChoice
    {
        FString Label, Note;
        int32 Value;
    };

    struct FChoices
    {
        TArray<FChoice, TInlineAllocator<5>> Items;
        FString Label;
        int32 Selected = 0;
    };

    FChoices ReadChoices(const FState& State, FIntPoint Viewport, FStringView Language)
    {
        FChoices Result;
        const auto Word = [Language](const TCHAR* Text) { return Local(Text, Language); };
        const auto Add = [&](const TCHAR* Text, const TCHAR* Note, int32 Value)
        {
            Result.Items.Add({Word(Text), Word(Note), Value});
        };
        switch (State.Phone.Subject)
        {
        case ESubject::Screen:
            Result.Label = Word(TEXT("PHONE SCREEN"));
            Result.Selected = FMath::Clamp(State.ScreenTone, 0, 2);
            Add(TEXT("AUTO"), TEXT("BY LAMPS"), 0);
            Add(TEXT("LIGHT"), TEXT("BRIGHT"), 1);
            Add(TEXT("DARK"), TEXT("BLACK"), 2);
            break;
        case ESubject::MapArrow:
            Result.Label = Word(TEXT("PHONE MAP ARROW"));
            Result.Selected = State.Phone.bMapArrow ? 1 : 0;
            Add(TEXT("OFF"), TEXT(""), 0);
            Add(TEXT("ON"), TEXT("YOUR FACING"), 1);
            break;
        case ESubject::TextSize:
        {
            Result.Label = Word(TEXT("PHONE TEXT SIZE"));
            const auto Display = FrontRoomsTouchDisplay::PhoneViewport({double(Viewport.X), double(Viewport.Y)});
            const auto Steps = frontrooms::migration::phoneMotion::TextSizeSteps(Display, CjkMonoFile(Language) != nullptr);
            Result.Selected = Steps.IndexFor(State.Phone.TextPercent);
            const bool bLarge = Steps.doubleTypeFrom > 0;
            for (int32 Index = 0; Index < Steps.count; ++Index)
            {
                const int32 Value = Steps.values[Index];
                const bool bLast = Index == Steps.count - 1;
                if (bLarge && bLast) Add(TEXT("LARGE"), TEXT("5 LINES"), Value);
                else if (bLarge && Steps.count == 2) Add(TEXT("STANDARD"), TEXT("10 LINES"), Value);
                else Result.Items.Add({FString::Printf(TEXT("%d%%"), Value),
                    Index == 0 ? Word(TEXT("STANDARD")) : bLast && Value == 200 ? Word(TEXT("DOUBLE")) : FString(), Value});
            }
            break;
        }
        }
        return Result;
    }

    struct FBlock
    {
        TArray<FString, TInlineAllocator<3>> Lines;
        FSlateFontInfo Font;
        float Pitch = 22.f;
    };

    struct FPainter
    {
        const FGeometry& Geometry;
        FSlateWindowElementList& Elements;
        const FSlateFontMeasure& Measure;
        int32 Layer;
        float Alpha;
        FVector2D Scale;
        FStringView Language;

        FSlateFontInfo Font(float PointSize) const
        {
            return FrontRoomsLocalizedControlFont(Language, PointSize * .75f * float(Scale.Y));
        }

        FVector2D Extent(const FString& Copy, const FSlateFontInfo& Face) const
        {
            return Measure.Measure(Copy, Face) / Scale;
        }

        void Box(int32 Z, FVector2D Origin, FVector2D Size, FLinearColor Color) const
        {
            Color.A *= Alpha;
            FSlateDrawElement::MakeBox(Elements, Layer + Z, Geometry.ToPaintGeometry(Size * Scale,
                FSlateLayoutTransform(Origin * Scale)), FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
                ESlateDrawEffect::None, Color);
        }

        void Text(int32 Z, FVector2D At, float Height, const FString& Copy, const FSlateFontInfo& Face,
            FLinearColor Color, bool bRight = false, bool bKeyline = false) const
        {
            if (Copy.IsEmpty()) return;
            const FVector2D Size = Extent(Copy, Face);
            At.X -= bRight ? Size.X : 0.;
            At.Y += (Height - Size.Y) * .5;
            const auto Draw = [&](int32 AtLayer, FVector2D Position, FLinearColor Tint)
            {
                Tint.A *= Alpha;
                FSlateDrawElement::MakeText(Elements, AtLayer, Geometry.ToPaintGeometry(Size * Scale,
                    FSlateLayoutTransform(Position * Scale)), Copy, Face, ESlateDrawEffect::None, Tint);
            };
            if (bKeyline)
            {
                for (const double X : {-1., 1.})
                    for (const double Y : {-1., 1.}) Draw(Layer + Z - 1, At + FVector2D(X, Y), CardInk);
            }
            Draw(Layer + Z, At, Color);
        }

        void Wrap(FBlock& Block, const FString& Copy, float Width) const
        {
            const bool bLatinWords = Copy.Contains(TEXT(" ")) || Copy.Contains(TEXT("-"));
            int32 Start = 0;
            while (Start < Copy.Len() && Block.Lines.Num() < 3)
            {
                int32 LastBreak = Start;
                for (int32 End = Start + 1; End <= Copy.Len(); ++End)
                {
                    if (End < Copy.Len() && bLatinWords && Copy[End - 1] != TEXT('-') && Copy[End] != TEXT(' ')) continue;
                    if (Extent(Copy.Mid(Start, End - Start), Block.Font).X > Width && LastBreak > Start) break;
                    LastBreak = End;
                }
                if (LastBreak <= Start) LastBreak = Copy.Len();
                Block.Lines.Add(Copy.Mid(Start, LastBreak - Start).TrimStartAndEnd());
                Start = LastBreak;
                while (Start < Copy.Len() && Copy[Start] == TEXT(' ')) ++Start;
            }
        }

        FBlock Title(float Width) const
        {
            FBlock Block;
            Block.Font = FrontRoomsLocalizedControlFontWithMiddleDot(Language, 17.f * .75f * float(Scale.Y));
            const FString TitleCopy = Local(TEXTVIEW("PREVIEW  ·  TAP ANYWHERE TO RETURN"), Language);
            if (Extent(TitleCopy, Block.Font).X <= Width)
            {
                Block.Lines.Add(TitleCopy);
                return Block;
            }
            FString Head, Tail;
            if (!TitleCopy.Split(TEXT("  ·  "), &Head, &Tail))
            {
                Wrap(Block, TitleCopy, Width);
                return Block;
            }
            for (int32 Points = 17; Points >= 14; --Points)
            {
                Block.Font = Font(float(Points));
                Block.Pitch = 22.f * Points / 17.f;
                if (FMath::Max(Extent(Head, Block.Font).X, Extent(Tail, Block.Font).X) <= Width) break;
            }
            Block.Lines.Add(Head);
            Wrap(Block, Tail, Width);
            return Block;
        }

        FBlock RowName(const FString& Copy, float Width) const
        {
            FBlock Block;
            for (int32 Points = 17; Points >= 13; --Points)
            {
                Block.Font = Font(float(Points));
                Block.Pitch = 22.f * Points / 17.f;
                if (Extent(Copy, Block.Font).X <= Width)
                {
                    Block.Lines.Add(Copy);
                    return Block;
                }
            }
            for (int32 Points = 17; Points >= 13; --Points)
            {
                Block.Lines.Reset();
                Block.Font = Font(float(Points));
                Block.Pitch = 22.f * Points / 17.f;
                Wrap(Block, Copy, Width);
                if (Block.Lines.Num() <= 2) break;
            }
            return Block;
        }
    };

    Layout::Rect ClearCorners(const Layout::Display& Display, Layout::Rect Rect)
    {
        // Push the title down from a rounded top edge before trying to slide it sideways.
        float Lower = 0.f;
        for (size_t Corner = 2; Corner < Display.corners.size(); ++Corner)
        {
            const float Radius = Display.corners[Corner];
            const float Safe = Radius - 16.f;
            const float Dx = Corner == 2 ? Radius - Rect.x : Rect.x + Rect.w - (Display.width - Radius);
            const float Dy = Radius - Rect.y;
            if (Safe <= 0.f || Dx <= 0.f || Dy <= 0.f || Dx * Dx + Dy * Dy <= Safe * Safe) continue;
            float Move = FMath::Max(0.f, Radius - Safe / FMath::Sqrt(2.f) - Rect.y);
            if (Dx < Safe) Move = FMath::Min(Move, Dy - FMath::Sqrt(Safe * Safe - Dx * Dx));
            Lower = FMath::Max(Lower, Move);
        }
        Rect.y += Lower;
        return Layout::ClearHeader(Display, Rect);
    }

    struct FWords
    {
        float Left, Width, Top;
        bool bRight;
        bool bClear = true;
    };

    FWords WordsColumn(const Layout::Display& Shape, const FrontRoomsTouchDisplay::FViewport& Display, FSlateRect Phone)
    {
        const auto LeftCorner = ClearCorners(Shape, {16.f, 16.f, ColumnMax, 46.f});
        const auto RightCorner = ClearCorners(Shape, {Shape.width - 16.f - ColumnMax, 16.f, ColumnMax, 46.f});
        const float Left = FMath::Max(LeftCorner.x, Display.BleedInsets.Left);
        const float Right = FMath::Min(RightCorner.x + RightCorner.w, Shape.width - Display.BleedInsets.Right);
        const float LeftWidth = FMath::Min(ColumnMax, Phone.Left - PhoneGap - Left);
        const float RightWidth = FMath::Min(ColumnMax, Right - Phone.Right - PhoneGap);
        if (FMath::Max(LeftWidth, RightWidth) < 44.f) return {LeftCorner.x, ColumnMax, LeftCorner.y, false, false};
        if (LeftWidth >= RightWidth - 1.f) return {Left, LeftWidth, LeftCorner.y, false};
        return {Right - RightWidth, RightWidth, RightCorner.y, true};
    }

    struct FCellHit
    {
        FSlateRect Rect;
        int32 Value;
    };

    class SPhoneCard final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SPhoneCard) {}
            SLATE_ATTRIBUTE(TOptional<FState>, State)
            SLATE_ATTRIBUTE(float, Alpha)
            SLATE_EVENT(FOnSelect, OnSelect)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args, APlayerController& InPlayer)
        {
            Player = &InPlayer;
            State = Args._State;
            Alpha = Args._Alpha;
            OnSelect = Args._OnSelect;
            SetVisibility(EVisibility::Visible);
            ForceVolatile(true);
            SetTag(TEXT("FrontRooms.Pause.HandheldPhonePeek.RowCard"));
        }

        FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

#if WITH_DEV_AUTOMATION_TESTS
        TOptional<FVector2D> ChoiceCenter(int32 Value) const
        {
            const auto* Cell = Cells.FindByPredicate([Value](const FCellHit& Candidate) { return Candidate.Value == Value; });
            return Cell ? TOptional<FVector2D>(GetCachedGeometry().LocalToAbsolute(Cell->Rect.GetCenter() * PointScale)) : TOptional<FVector2D>();
        }
#endif

        FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override { return Begin(Geometry, Event); }
        FReply OnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override { return Move(Geometry, Event); }
        FReply OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override { return Finish(Geometry, Event); }
        FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            return Event.GetEffectingButton() == EKeys::LeftMouseButton ? Begin(Geometry, Event) : FReply::Unhandled();
        }
        FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override { return Move(Geometry, Event); }
        FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
        {
            return Event.GetEffectingButton() == EKeys::LeftMouseButton ? Finish(Geometry, Event) : FReply::Unhandled();
        }
        void OnMouseCaptureLost(const FCaptureLostEvent&) override { Pointer.Reset(); }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            Card.Reset();
            Cells.Reset();
            const auto Now = State.Get(TOptional<FState>{});
            const auto* PC = Player.Get();
            if (!Now || !PC || Alpha.Get(1.f) <= .001f) return Layer;
            FIntPoint Viewport = FIntPoint::ZeroValue;
            PC->GetViewportSize(Viewport.X, Viewport.Y);
            const auto Display = FrontRoomsTouchDisplay::Query({double(Viewport.X), double(Viewport.Y)});
            if (!Display.bHandheld || Display.Points.GetMin() <= 0.) return Layer;
            PointScale = Geometry.GetLocalSize() / Display.Points;
            if (PointScale.GetMin() <= 0.) return Layer;

            TArray<Layout::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
            for (const auto& Cut : Display.Cutouts)
                Cutouts.Add({Cut.X, float(Display.Points.Y) - Cut.W, Cut.Z - Cut.X, Cut.W - Cut.Y});
            const Layout::Display Shape{
                float(Display.Points.X), float(Display.Points.Y), Display.Insets.Top, Display.Insets.Bottom,
                {Display.CornerPoints.X, Display.CornerPoints.Y, Display.CornerPoints.Z, Display.CornerPoints.W},
                std::span(Cutouts.GetData(), static_cast<size_t>(Cutouts.Num()))
            };
            const auto Phone = FrontRoomsSettingsPhonePreview::SolidBounds(Viewport, Now->Phone, Display.Points);
            const auto Column = WordsColumn(Shape, Display, Phone);
            const FString Language = FrontRoomsPhoneText::Language();
            const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const FPainter Paint{Geometry, Elements, *Measure, Layer, Alpha.Get(1.f) * Style.GetColorAndOpacityTint().A,
                PointScale, Language};
            const auto Title = Paint.Title(Column.Width);
            const float TitleX = Column.bRight ? Column.Left + Column.Width : Column.Left;
            float Top = Column.Top;
            for (const auto& Line : Title.Lines)
            {
                Paint.Text(1, {TitleX, Top}, Title.Pitch, Line, Title.Font, Paper, Column.bRight, true);
                Top += Title.Pitch;
            }

            if (Column.bClear && (!Display.IsLarge() || Display.Points.X < 716.))
                PaintCard(Paint, Shape, Column, Top + TitleGap, ReadChoices(*Now, Viewport, Language));
            return Layer + 4;
        }

    private:
        void PaintCard(const FPainter& Paint, const Layout::Display& Shape, FWords Column, float Top, const FChoices& Data) const
        {
            if (Data.Items.Num() < 2) return;
            const float Width = FMath::Min(Column.Width, CardMax);
            const float Inner = Width - LeftPad - RightPad;
            const auto Label = Paint.Font(17.f);
            const auto Mono = NoteFont(Paint.Language, float(Paint.Scale.Y));
            bool bTwo = false;
            float Need = 100.f;
            for (const auto& Choice : Data.Items)
            {
                const float LabelWidth = float(Paint.Extent(Choice.Label, Label).X);
                const float NoteWidth = float(Paint.Extent(Choice.Note, Mono).X);
                Need = FMath::Max(Need, LeftPad + RightPad + 2.f * CellInside + FMath::Max(LabelWidth, NoteWidth));
                if (!Choice.Note.IsEmpty() && LabelWidth + NoteWidth + CellNoteGap + 2.f * CellInside > Inner) bTwo = true;
            }
            if (Width < FMath::CeilToFloat(Need)) return;

            const auto Name = Paint.RowName(Data.Label, Inner);
            const float NameHeight = FMath::Max(22.f, Name.Lines.Num() * Name.Pitch);
            float Total = 2.f * VerticalPad + NameHeight + NameGap;
            for (const auto& Choice : Data.Items)
                Total += bTwo && !Choice.Note.IsEmpty() ? DoubleCell : SingleCell;

            const float X = Column.bRight ? Column.Left + Column.Width - Width : Column.Left;
            const auto Area = Layout::ClearHeader(Shape, {X, Top, Width, Total});
            Card.Emplace(Area.x, Area.y, Area.x + Area.w, Area.y + Area.h);
            Paint.Box(1, {Area.x, Area.y}, {Width, Total}, CardBackground(Paint.Alpha));
            Paint.Box(2, {Area.x, Area.y}, {4.f, Total}, Accent);
            const float Left = Area.x + LeftPad;
            float NameY = Area.y + VerticalPad + (NameHeight - Name.Lines.Num() * Name.Pitch) * .5f;
            for (const auto& Line : Name.Lines)
            {
                Paint.Text(3, {Left, NameY}, Name.Pitch, Line, Name.Font, Paper);
                NameY += Name.Pitch;
            }

            const float ListTop = Area.y + VerticalPad + NameHeight + NameGap;
            float Y = ListTop;
            for (int32 Index = 0; Index < Data.Items.Num(); ++Index)
            {
                const auto& Choice = Data.Items[Index];
                const bool bTall = bTwo && !Choice.Note.IsEmpty();
                const float Height = bTall ? DoubleCell : SingleCell;
                const bool bSelected = Index == Data.Selected;
                const auto TextColor = bSelected ? Ink : Paper;
                if (bSelected || (Pointer && Pointer->Cell == Index && Pointer->bKept))
                    Paint.Box(3, {Left, Y}, {Inner, Height}, Paper.CopyWithNewOpacity(bSelected ? 1.f : .12f));
                Paint.Box(4, {Left, Y}, {Inner, 1.f}, Paper.CopyWithNewOpacity(.5f));
                Paint.Text(4, {Left + CellInside, bTall ? Y + 6.f : Y}, bTall ? 22.f : Height,
                    Choice.Label, Label, TextColor.CopyWithNewOpacity(bSelected ? 1.f : .75f));
                const float NoteX = bTall ? Left + CellInside : Left + Inner - CellInside;
                const float NoteY = bTall ? Y + 37.f : Y + Height * .5f;
                Paint.Text(4, {NoteX, NoteY - 7.f}, 14.f, Choice.Note, Mono,
                    TextColor.CopyWithNewOpacity(bSelected ? .75f : .5f), !bTall);
                if (Index == 0 && !Choice.Note.IsEmpty())
                {
                    const float Underline = FMath::CeilToFloat(Paint.Extent(Choice.Note, Mono).X);
                    Paint.Box(4, {bTall ? NoteX : NoteX - Underline, NoteY + 7.5f}, {Underline, 1.f},
                        TextColor.CopyWithNewOpacity(bSelected ? .5f : .6f));
                }
                Cells.Add({FSlateRect(Left, Y, Left + Inner, Y + Height), Choice.Value});
                Y += Height;
            }
            const auto Line = Paper.CopyWithNewOpacity(.5f);
            Paint.Box(4, {Left, ListTop}, {1.f, Y - ListTop}, Line);
            Paint.Box(4, {Left + Inner - 1.f, ListTop}, {1.f, Y - ListTop}, Line);
            Paint.Box(4, {Left, Y - 1.f}, {Inner, 1.f}, Line);
        }

        struct FPointer
        {
            uint32 User, Id;
            bool bTouch;
            bool bKept;
            int32 Cell;
            ESubject Subject;
            FVector2D Start;
        };

        FVector2D At(const FGeometry& Geometry, const FPointerEvent& Event) const
        {
            return Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) / PointScale;
        }

        int32 CellAt(FVector2D Where) const
        {
            return Cells.IndexOfByPredicate([Where](const FCellHit& Cell) { return Cell.Rect.ContainsPoint(Where); });
        }

        bool Owns(const FPointerEvent& Event) const
        {
            return Pointer && Pointer->User == Event.GetUserIndex() && Pointer->Id == Event.GetPointerIndex() &&
                Pointer->bTouch == Event.IsTouchEvent();
        }

        FReply Begin(const FGeometry& Geometry, const FPointerEvent& Event)
        {
            const auto Now = State.Get(TOptional<FState>{});
            if (!Now || !Now->bInteractive || !Card) return FReply::Unhandled();
            const FVector2D Where = At(Geometry, Event);
            if (!Card->ContainsPoint(Where)) return FReply::Unhandled();
            if (Pointer) return FReply::Handled();
            Pointer = FPointer{Event.GetUserIndex(), Event.GetPointerIndex(), Event.IsTouchEvent(), true,
                CellAt(Where), Now->Phone.Subject, Where};
            Invalidate(EInvalidateWidgetReason::Paint);
            return FReply::Handled().CaptureMouse(AsShared());
        }

        FReply Move(const FGeometry& Geometry, const FPointerEvent& Event)
        {
            if (!Owns(Event)) return FReply::Unhandled();
            const auto Where = At(Geometry, Event);
            Pointer->bKept = Pointer->bKept && (Where - Pointer->Start).SizeSquared() <= FMath::Square(8.);
            Invalidate(EInvalidateWidgetReason::Paint);
            return FReply::Handled();
        }

        FReply Finish(const FGeometry& Geometry, const FPointerEvent& Event)
        {
            if (!Owns(Event)) return FReply::Unhandled();
            const FPointer Pressed = *Pointer;
            Pointer.Reset();
            Invalidate(EInvalidateWidgetReason::Paint);
            const auto Now = State.Get(TOptional<FState>{});
            const auto Where = At(Geometry, Event);
            const int32 Released = CellAt(Where);
            if (Now && Now->bInteractive && Now->Phone.Subject == Pressed.Subject && Pressed.bKept &&
                (Where - Pressed.Start).SizeSquared() <= FMath::Square(8.) && Released == Pressed.Cell && Cells.IsValidIndex(Released))
                OnSelect.ExecuteIfBound(Cells[Released].Value);
            return FReply::Handled().ReleaseMouseCapture();
        }

        TWeakObjectPtr<APlayerController> Player;
        TAttribute<TOptional<FState>> State;
        TAttribute<float> Alpha;
        FOnSelect OnSelect;
        mutable FVector2D PointScale = FVector2D::UnitVector;
        mutable TOptional<FSlateRect> Card;
        mutable TArray<FCellHit, TInlineAllocator<5>> Cells;
        TOptional<FPointer> Pointer;
    };
}

TSharedRef<SWidget> FrontRoomsHandheldSettingsPhoneCard::Create(APlayerController& Player,
    TAttribute<TOptional<FState>> State, FOnSelect OnSelect, TAttribute<float> Alpha)
{
    return SNew(SPhoneCard, Player).State(MoveTemp(State)).OnSelect(MoveTemp(OnSelect)).Alpha(MoveTemp(Alpha));
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneCardBlendTest, "FrontRooms.Settings.Handheld.PhoneCardBlend",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPhoneCardBlendTest::RunTest(const FString&)
{
    // Scene and canvas pixels from the source iPhone's PHONE SCREEN, PHONE TEXT SIZE and PHONE MAP ARROW peeks.
    const FColor SceneSamples[] = {FColor(57, 50, 22), FColor(43, 37, 17), FColor(53, 45, 21)};
    const FColor SourcePixels[] = {FColor(75, 74, 70), FColor(74, 73, 69), FColor(75, 74, 69)};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(SceneSamples); ++Index)
    {
        const auto Scene = FLinearColor::FromSRGBColor(SceneSamples[Index]);
        for (const float Opacity : {0.f, .25f, .5f, .75f, 1.f})
        {
            const auto Tint = CardBackground(Opacity);
            const float Coverage = Tint.A * Opacity;
            const auto Expected = FMath::Lerp(FMath::Lerp(Scene, CardInk, .88f * Opacity), Paper, .07f * Opacity);
            const auto Output = FMath::Lerp(Scene, Tint, Coverage);
            TestTrue(TEXT("Card tint reproduces both authored canvas layers across the peek fade"),
                Output.CopyWithNewOpacity(1.f).Equals(Expected.CopyWithNewOpacity(1.f), .00001f));
            TestTrue(TEXT("The composite retains the scene transmission of both author layers"),
                FMath::IsNearlyEqual(1.f - Coverage, (1.f - .88f * Opacity) * (1.f - .07f * Opacity), .00001f));
            if (Opacity == 1.f)
            {
                const FColor Actual = Output.ToFColorSRGB();
                const FColor Reference = SourcePixels[Index];
                TestTrue(TEXT("Card color agrees with a captured source pixel within one 8-bit level"),
                    FMath::Abs(int32(Actual.R) - Reference.R) <= 1 && FMath::Abs(int32(Actual.G) - Reference.G) <= 1 &&
                    FMath::Abs(int32(Actual.B) - Reference.B) <= 1);
            }
        }
    }
    return true;
}

TOptional<FVector2D> FrontRoomsHandheldSettingsPhoneCard::ChoiceCenterForTest(const SWidget& Widget, int32 Value)
{
    if (Widget.GetTag() != TEXT("FrontRooms.Pause.HandheldPhonePeek.RowCard")) return {};
    return static_cast<const SPhoneCard&>(Widget).ChoiceCenter(Value);
}
#endif
