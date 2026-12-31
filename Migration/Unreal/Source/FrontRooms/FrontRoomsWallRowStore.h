#pragma once

#include "Async/ParallelFor.h"
#include "FrontRoomsStreamTimers.h"
#include "FrontRoomsWallRows.h"
#include "Hash/CityHash.h"

namespace FrontRoomsWallRows
{
    /**
     * The baked rows of lamps whose surroundings are still the same.
     *
     * A row depends on its own numbers, the height of the map and the cells from one before its window to one after it.
     * Those make its key, so what comes out equals a fresh bake. Rows that are missing are baked side by side.
     */
    template<typename FRow, int32 WordsPerRow, int32 GridSide>
    class TRowStore final
    {
    public:
        /** Bake writes one row: its pixels, and its raw bins when Raw is not null. It must be safe to call from many threads. */
        template<typename FBakeRow>
        bool Read(TConstArrayView<FCell> Cells, TConstArrayView<FRow> Rows, float RootHeight, TArrayView<uint16> Pixels,
            TArrayView<float> Raw, FBakeRow Bake)
        {
            ++Reads;
            TArray<uint64> Grid;
            Grid.SetNumZeroed(GridSide * GridSide);
            // The solver does not read the theme, which comes last.
            for (const FCell& Cell : Cells)
                Grid[Slot(Cell.X, Cell.Y)] = CityHash64(reinterpret_cast<const char*>(&Cell), STRUCT_OFFSET(FCell, Theme));

            TArray<uint64> Keys;
            Keys.Reserve(Rows.Num());
            TArray<TPair<const FRow*, FBaked*>> Missing;
            for (const FRow& Row : Rows)
            {
                uint64 Key = CityHash64WithSeed(reinterpret_cast<const char*>(&Row), sizeof(FRow), GetTypeHash(RootHeight));
                for (int32 Y = Row.StartY - 1; Y <= Row.StartY + Row.Side; ++Y)
                    for (int32 X = Row.StartX - 1; X <= Row.StartX + Row.Side; ++X)
                        Key = CityHash128to64({Key, Grid[Slot(X, Y)]});
                Keys.Add(Key);
                if (auto* Found = Store.Find(Key))
                {
                    (*Found)->LastRead = Reads;
                    continue;
                }
                auto& Fresh = Store.Add(Key, MakeUnique<FBaked>());
                Fresh->LastRead = Reads;
                Missing.Emplace(&Row, Fresh.Get());
            }

            std::atomic<bool> bFailed = false;
            {
                FR_STREAM_TIMER(WallRowBake);
                ParallelFor(TEXT("FrontRoomsWallRows"), Missing.Num(), 2, [&](int32 Index)
                {
                    FBaked& Into = *Missing[Index].Value;
                    Into.Pixels.SetNumUninitialized(WordsPerRow);
                    Into.Raw.SetNumUninitialized(WordsPerRow);
                    if (!Bake(*Missing[Index].Key, MakeArrayView(Into.Pixels), MakeArrayView(Into.Raw))) bFailed = true;
                });
            }
            if (bFailed)
            {
                Store.Reset();
                return false;
            }

            for (int32 Index = 0; Index < Keys.Num(); ++Index)
            {
                const FBaked& Baked = *Store.FindChecked(Keys[Index]);
                FMemory::Memcpy(Pixels.GetData() + Index * WordsPerRow, Baked.Pixels.GetData(), WordsPerRow * sizeof(uint16));
                if (!Raw.IsEmpty()) FMemory::Memcpy(Raw.GetData() + Index * WordsPerRow, Baked.Raw.GetData(), WordsPerRow * sizeof(float));
            }
            Forget();
            return true;
        }

    private:
        struct FBaked
        {
            TArray<uint16> Pixels;
            TArray<float> Raw;
            uint32 LastRead = 0;
        };

        static int32 Slot(int32 X, int32 Y) { return (X & (GridSide - 1)) + (Y & (GridSide - 1)) * GridSide; }

        void Forget()
        {
            // About 12 kB a row. A door that swings or a step back finds the rows from before.
            constexpr int32 Most = 1024;
            constexpr uint32 Age = 64;
            if (Store.Num() <= Most) return;
            for (auto It = Store.CreateIterator(); It; ++It)
                if (Reads - It.Value()->LastRead > Age) It.RemoveCurrent();
        }

        TMap<uint64, TUniquePtr<FBaked>> Store;
        uint32 Reads = 0;
    };
}
