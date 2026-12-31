#include "FrontRoomsDisplayRules.h"

namespace FrontRoomsDisplayRules
{
    namespace
    {
        constexpr int32 FloorHeight = 720;
        constexpr int32 PickerLetters = 12;
        constexpr int32 UsualHeights[] = {720, 900, 1080, 1200, 1440, 1600, 1800, 2160, 2880};

        double Shape(FIntPoint Size) { return double(Size.X) / FMath::Max(1, Size.Y); }

        int32 EvenAtMost(double Side, int32 Most)
        {
            const int32 Even = 2 * FMath::RoundToInt(Side * .5);
            return FMath::Max(2, Even > Most ? Most - (Most & 1) : Even);
        }

        /** The largest size of a shape that fits into a box. */
        FIntPoint Fit(FIntPoint Box, double Ratio)
        {
            if (Ratio >= Shape(Box)) return {Box.X, EvenAtMost(Box.X / Ratio, Box.Y)};
            return {EvenAtMost(Box.Y * Ratio, Box.X), Box.Y};
        }

        /** The letters of IBM Plex Mono: Latin, Cyrillic, and the signs a product name uses. */
        bool FaceHas(const FString& Name)
        {
            for (const TCHAR Letter : Name)
                if (Letter >= 0x250 && (Letter < 0x400 || Letter > 0x4FF) && (Letter < 0x1E00 || Letter > 0x1EFF) &&
                    (Letter < 0x2000 || Letter > 0x22FF)) return false;
            return true;
        }
    }

    TArray<FIntPoint> Sizes(const FScreen& Screen, EMode Mode)
    {
        const FIntPoint Native = Screen.Native;
        const double Ratio = Shape(Native);
        FIntPoint Top = Native;
        if (Mode == EMode::Windowed && (Native.X > Screen.Room.X || Native.Y > Screen.Room.Y))
            Top = Fit(FIntPoint(FMath::Min(Screen.Room.X, Native.X), FMath::Min(Screen.Room.Y, Native.Y)), Ratio);

        const int32 Floor = FMath::Min(FloorHeight, Top.Y);
        TArray<FIntPoint> Found;
        if (Mode == EMode::Windowed)
            for (const int32 Height : UsualHeights)
                if (Height >= Floor && Height <= Top.Y) Found.AddUnique({EvenAtMost(Height * Ratio, Top.X), Height});
        for (const FIntPoint Size : Screen.Listed)
            if (Size.X <= Top.X && Size.Y <= Top.Y && Size.Y >= Floor && FMath::Abs(Shape(Size) - Ratio) <= Ratio * .01)
                Found.AddUnique(Size);
        Found.AddUnique(Top);
        Found.Sort([](FIntPoint A, FIntPoint B) { return A.Y != B.Y ? A.Y < B.Y : A.X < B.X; });
        return Found;
    }

    int32 Nearest(TConstArrayView<FIntPoint> Sizes, FIntPoint Size)
    {
        int32 Best = INDEX_NONE;
        for (int32 Index = 0; Index < Sizes.Num(); ++Index)
        {
            if (Best == INDEX_NONE) { Best = Index; continue; }
            const int32 Closer = FMath::Abs(Sizes[Index].Y - Size.Y) - FMath::Abs(Sizes[Best].Y - Size.Y);
            if (Closer < 0 || (Closer == 0 && FMath::Abs(Sizes[Index].X - Size.X) < FMath::Abs(Sizes[Best].X - Size.X))) Best = Index;
        }
        return Best;
    }

    FSetup Move(TConstArrayView<FScreen> Screens, FSetup Draft, int32 Screen, EMode Mode, const FSetup& Shown, FIntPoint LastWindow)
    {
        if (!Screens.IsValidIndex(Screen)) return Draft;
        const auto Before = Screens.IsValidIndex(Draft.Screen) ? Sizes(Screens[Draft.Screen], Draft.Mode) : TArray<FIntPoint>();
        const bool bWasLargest = !Before.IsEmpty() && Before.Last() == Draft.Size;
        const bool bModeChanged = Draft.Mode != Mode;
        const auto After = Sizes(Screens[Screen], Mode);

        FSetup Moved{Screen, Mode, Draft.Size};
        if (Screen == Shown.Screen && Mode == Shown.Mode) Moved.Size = Shown.Size;
        else if (bModeChanged && Mode == EMode::Windowed && After.Contains(LastWindow)) Moved.Size = LastWindow;
        else if (bModeChanged && Mode == EMode::FullScreen) Moved.Size = After.Last();
        else if (!After.Contains(Draft.Size)) Moved.Size = bWasLargest ? After.Last() : After[Nearest(After, Draft.Size)];
        return Moved;
    }

    FString ScreenWord(int32 Index, const FString& Name)
    {
        const FString Number = FString::FromInt(Index + 1);
        FString Word = Name.TrimStartAndEnd().ToUpper();
        if (Word.IsEmpty() || !FaceHas(Word)) return Number;

        const int32 Room = FMath::Max(1, PickerLetters - Number.Len() - 3);
        if (Word.Len() > Room)
        {
            int32 Cut = 0;
            for (int32 At = FMath::Min(Room, Word.Len() - 1); At > 0 && !Cut; --At)
                if (Word[At] == TEXT(' ') || Word[At] == TEXT('-')) Cut = At;
            Word.LeftInline(Cut ? Cut : Room);
            while (Word.EndsWith(TEXT(" ")) || Word.EndsWith(TEXT("-"))) Word.LeftChopInline(1);
        }
        return Number + TEXT(" \u00b7 ") + Word;
    }

    FString SizeWord(FIntPoint Size) { return FString::Printf(TEXT("%d\u00d7%d"), Size.X, Size.Y); }

    FPacing Pace(bool bVSync, int32 Rate, int32 Refresh)
    {
        Refresh = FMath::Max(30, Refresh);
        if (!bVSync)
        {
            if (Rate == NoCap) return {1, 0, FMath::Max(60, Refresh)};
            const int32 Limit = Rate > 0 ? Rate : Refresh;
            return {1, Limit, Limit};
        }

        // Under VSYNC a cap is a whole number of refreshes, so that every picture stands equally long.
        const int32 Every = Rate > 0 ? FMath::Max(1, FMath::RoundToInt(double(Refresh) / Rate)) : 1;
        if (Every <= 4) return {Every, 0, Refresh / Every};

        // A screen waits four refreshes at most. This many are short enough for the engine's own limit to keep the beat.
        return {1, Rate, Rate};
    }
}
