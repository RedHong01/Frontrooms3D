#include "FrontRoomsPhoneLcdOptics.h"

#include "FrontRoomsPhoneVisuals.h"
#include "Engine/Texture2D.h"

namespace FrontRoomsPhoneLcdOptics
{
    FDockCharge FDockCharge::FromFrame(const FFrontRoomsPhoneLcdFrame& Frame)
    {
        const int32 Bars = Frame.bFull ? 8 : FMath::Clamp(Frame.SolidBars, 0, 7);
        const int32 Phase = Frame.bFull || Frame.bSteady ? 0 : FMath::Clamp(Frame.ChargePhase, 0, 3);
        return Frame.bDead ? FDockCharge{0, 0, false, false, true}
            : FDockCharge{Bars, Phase, Frame.bFull, !Frame.bFull && Frame.bSteady, false};
    }

    TArray<uint8> DockedDots(const FDockCharge& State)
    {
        constexpr int32 BatteryWidth = 102;
        constexpr int32 BatteryHeight = 30;
        constexpr int32 Left = (Width - BatteryWidth - 4) / 2;
        constexpr int32 Top = MatrixTop + (Height - MatrixTop - BatteryHeight) / 2;

        TArray<uint8> Mask;
        Mask.SetNumZeroed(Width * Height);
        if (State.bDead) return Mask;
        const auto Fill = [&](int32 X, int32 Y, int32 W, int32 H)
        {
            for (int32 Row = Y; Row < Y + H; ++Row)
                FMemory::Memset(Mask.GetData() + Row * Width + X, 255, W);
        };
        const auto Outline = [&](int32 X, int32 Y, int32 W, int32 H)
        {
            Fill(X, Y, W, 1);
            Fill(X, Y + H - 1, W, 1);
            Fill(X, Y + 1, 1, H - 2);
            Fill(X + W - 1, Y + 1, 1, H - 2);
        };

        Outline(Left, Top, BatteryWidth, BatteryHeight);
        Outline(Left + 1, Top + 1, BatteryWidth - 2, BatteryHeight - 2);
        Fill(Left + BatteryWidth, Top + 9, 4, 12);
        for (int32 Bar = 0; Bar < 8; ++Bar)
        {
            const int32 X = Left + 4 + Bar * 12;
            if (State.bFull || Bar < State.SolidBars) Fill(X, Top + 4, 10, 22);
            else if (Bar == State.SolidBars)
            {
                if (State.bSteady) Outline(X, Top + 4, 10, 22);
                else
                {
                    const int32 Rows = (State.Phase + 1) * 22 / 4;
                    Fill(X, Top + 26 - Rows, 10, Rows);
                }
            }
        }
        return Mask;
    }

    TArray<FMaskMip> MaskMips(FIntPoint Size, int32 Channels, TArray<uint8> Coverage)
    {
        if (Size.X <= 0 || Size.Y <= 0 || Channels < 1 || Channels > 2 ||
            static_cast<int64>(Size.X) * Size.Y * Channels != Coverage.Num()) return {};

        TArray<FMaskMip> Mips;
        Mips.Reserve(1 + FMath::FloorLog2(FMath::Max(Size.X, Size.Y)));
        Mips.Add({Size, MoveTemp(Coverage)});
        FIntPoint Next = Size;
        const int64 WeightTotal = static_cast<int64>(Size.X) * Size.Y;
        while (Next.X > 1 || Next.Y > 1)
        {
            Next = FIntPoint(FMath::Max(Next.X / 2, 1), FMath::Max(Next.Y / 2, 1));
            auto& Mip = Mips.AddDefaulted_GetRef();
            Mip.Size = Next;
            Mip.Coverage.SetNumUninitialized(Next.X * Next.Y * Channels);
            const auto& Source = Mips[0].Coverage;
            for (int32 Y = 0; Y < Next.Y; ++Y)
            for (int32 X = 0; X < Next.X; ++X)
            {
                // The area of this mip texel over the original texels, represented with integer weights.
                const int64 X0 = static_cast<int64>(X) * Size.X, X1 = X0 + Size.X;
                const int64 Y0 = static_cast<int64>(Y) * Size.Y, Y1 = Y0 + Size.Y;
                int64 Sum[2]{};
                for (int64 Row = Y0 / Next.Y; Row <= (Y1 - 1) / Next.Y; ++Row)
                {
                    const int64 LowY = FMath::Max(Y0, Row * Next.Y);
                    const int64 HighY = FMath::Min(Y1, (Row + 1) * Next.Y);
                    for (int64 Col = X0 / Next.X; Col <= (X1 - 1) / Next.X; ++Col)
                    {
                        const int64 LowX = FMath::Max(X0, Col * Next.X);
                        const int64 HighX = FMath::Min(X1, (Col + 1) * Next.X);
                        const int64 Weight = (HighX - LowX) * (HighY - LowY);
                        const int32 Offset = static_cast<int32>((Row * Size.X + Col) * Channels);
                        for (int32 Channel = 0; Channel < Channels; ++Channel)
                            Sum[Channel] += Source[Offset + Channel] * Weight;
                    }
                }
                const int32 Output = (Y * Next.X + X) * Channels;
                for (int32 Channel = 0; Channel < Channels; ++Channel)
                    Mip.Coverage[Output + Channel] = static_cast<uint8>((Sum[Channel] + WeightTotal / 2) / WeightTotal);
            }
        }
        return Mips;
    }

    UTexture2D* MakeMaskTexture(TConstArrayView<FMaskMip> Mips, int32 Channels)
    {
        if (Mips.IsEmpty() || Channels < 1 || Channels > 2) return nullptr;
        const FIntPoint BaseSize = Mips[0].Size;
        auto* Texture = UTexture2D::CreateTransient(BaseSize.X, BaseSize.Y, Channels == 1 ? PF_G8 : PF_R8G8);
        if (!Texture) return nullptr;
        Texture->SRGB = false;
        Texture->Filter = TF_Trilinear;
        Texture->AddressX = TA_Clamp;
        Texture->AddressY = TA_Clamp;
        Texture->NeverStream = true;
        auto& TextureMips = Texture->GetPlatformData()->Mips;
        for (int32 Index = 0; Index < Mips.Num(); ++Index)
        {
            const FMaskMip& Data = Mips[Index];
            if (Index > 0) TextureMips.Add(new FTexture2DMipMap(Data.Size.X, Data.Size.Y, 1));
            auto& Bulk = TextureMips[Index].BulkData;
            Bulk.Lock(LOCK_READ_WRITE);
            void* Bytes = Bulk.Realloc(Data.Coverage.Num());
            FMemory::Memcpy(Bytes, Data.Coverage.GetData(), Data.Coverage.Num());
            Bulk.Unlock();
        }
        Texture->UpdateResource();
        return Texture;
    }
}
