#include "FrontRoomsStationPaperDates.h"

#include "Dom/JsonObject.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Misc/Timespan.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"

namespace FrontRoomsStationPaperDates
{
    namespace
    {
        // Unity 2472238a264878a0605becb3e54d2cc5e88e6bca. The source JSON contains
        // rasterized glyph coverage, page coordinates and undecorated paper pixels.
        constexpr TCHAR SourceDigest[] = TEXT("C990C2EDEB513243FA6DA9AA8402136CC92D9728");
        constexpr int32 CellSize = 1024;
        constexpr int32 Grid = AtlasSize / CellSize;

        struct FGlyph
        {
            FIntPoint Size;
            FIntPoint Offset;
            float Advance;
            TArray<uint8> Coverage;
        };

        struct FFilter
        {
            int32 Start;
            TArray<float> Weights;
        };

        struct FSlot
        {
            FName Id;
            FIntPoint AtlasOrigin;
            FIntRect CellPatch;
            FIntPoint PageSize;
            FColor Ink;
            float PenX;
            int32 Baseline;
            bool bRoundPen;
            TMap<TCHAR, FGlyph> Glyphs;
            TMap<uint32, float> Kerning;
            TArray<uint8> Background;
        };

        uint32 PairKey(TCHAR Previous, TCHAR Next)
        {
            return (static_cast<uint32>(Previous) << 16) | static_cast<uint32>(Next);
        }

        double Sinc(double Angle)
        {
            if (Angle == 0.) return 1.;
            Angle *= UE_DOUBLE_PI;
            return FMath::Sin(Angle) / Angle;
        }

        double Lanczos(double Position)
        {
            return Position < -3. || Position >= 3. ? 0. : Sinc(Position) * Sinc(Position / 3.);
        }

        TArray<FFilter> Weights(int32 InSize, int32 First, int32 Count)
        {
            TArray<FFilter> Result;
            Result.Reserve(Count);
            const double Scale = double(InSize) / CellSize;
            const double FilterScale = FMath::Max(Scale, 1.);
            const double Support = 3. * FilterScale;
            const double InverseFilterScale = 1. / FilterScale;
            for (int32 Out = 0; Out < Count; ++Out)
            {
                const double Centre = (First + Out + .5) * Scale;
                const int32 Start = FMath::Max(0, static_cast<int32>(Centre - Support + .5));
                const int32 End = FMath::Min(InSize, static_cast<int32>(Centre + Support + .5));
                TArray<double, TInlineAllocator<32>> Raw;
                double Sum = 0.;
                for (int32 In = Start; In < End; ++In)
                {
                    const double Value = Lanczos((In - Centre + .5) * InverseFilterScale);
                    Raw.Add(Value);
                    Sum += Value;
                }
                auto& Filter = Result.AddDefaulted_GetRef();
                Filter.Start = Start;
                Filter.Weights.Reserve(Raw.Num());
                for (double Value : Raw)
                    Filter.Weights.Add(Sum == 0. ? 0.f : static_cast<float>(Value / Sum));
            }
            return Result;
        }

        FIntPoint SampleRange(const TArray<FFilter>& Filters)
        {
            FIntPoint Range(Filters[0].Start, Filters[0].Start + Filters[0].Weights.Num());
            for (const FFilter& Filter : Filters)
            {
                Range.X = FMath::Min(Range.X, Filter.Start);
                Range.Y = FMath::Max(Range.Y, Filter.Start + Filter.Weights.Num());
            }
            return Range;
        }

        bool ReadSlot(const FJsonObject& Object, FSlot& Slot)
        {
            Slot.Id = FName(*Object.GetStringField(TEXT("id")));
            const int32 Cell = Object.GetIntegerField(TEXT("cell"));
            Slot.AtlasOrigin = FIntPoint(Cell % Grid, Cell / Grid) * CellSize;
            const auto& Rectangle = Object.GetArrayField(TEXT("patch"));
            if (Rectangle.Num() != 4) return false;
            const FIntPoint TopLeft(int32(Rectangle[0]->AsNumber()), int32(Rectangle[1]->AsNumber()));
            const FIntPoint Size(int32(Rectangle[2]->AsNumber()), int32(Rectangle[3]->AsNumber()));
            Slot.CellPatch = FIntRect(TopLeft, TopLeft + Size);
            Slot.PageSize = {Object.GetIntegerField(TEXT("pageWpx")), Object.GetIntegerField(TEXT("pageHpx"))};
            Slot.PenX = static_cast<float>(Object.GetNumberField(TEXT("penX")));
            Slot.Baseline = Object.GetIntegerField(TEXT("baseInt"));
            Slot.bRoundPen = Object.GetStringField(TEXT("penRound")) != TEXT("floor");

            const auto& Ink = Object.GetArrayField(TEXT("ink"));
            if (Ink.Num() != 3 || !FBase64::Decode(Object.GetStringField(TEXT("bg")), Slot.Background) ||
                Slot.Background.Num() != 3 * Size.X * Size.Y) return false;
            Slot.Ink = FColor(uint8(Ink[0]->AsNumber()), uint8(Ink[1]->AsNumber()), uint8(Ink[2]->AsNumber()), 255);

            for (const auto& Entry : Object.GetArrayField(TEXT("glyphs")))
            {
                const auto& Source = *Entry->AsObject();
                const FString Character = Source.GetStringField(TEXT("c"));
                FGlyph Glyph;
                Glyph.Size = {Source.GetIntegerField(TEXT("w")), Source.GetIntegerField(TEXT("h"))};
                Glyph.Offset = {Source.GetIntegerField(TEXT("ox")), Source.GetIntegerField(TEXT("oy"))};
                Glyph.Advance = static_cast<float>(Source.GetNumberField(TEXT("adv")));
                if (Character.Len() != 1 || Glyph.Size.X < 1 || Glyph.Size.Y < 1 ||
                    !FBase64::Decode(Source.GetStringField(TEXT("a")), Glyph.Coverage) ||
                    Glyph.Coverage.Num() != Glyph.Size.X * Glyph.Size.Y) return false;
                Slot.Glyphs.Add(Character[0], MoveTemp(Glyph));
            }
            for (const auto& Entry : Object.GetArrayField(TEXT("kern")))
            {
                const auto& Source = *Entry->AsObject();
                const FString Pair = Source.GetStringField(TEXT("p"));
                if (Pair.Len() != 2) return false;
                Slot.Kerning.Add(PairKey(Pair[0], Pair[1]), static_cast<float>(Source.GetNumberField(TEXT("k"))));
            }
            return Slot.Glyphs.Num() == 11;
        }

        uint8 InkChannel(uint8 Background, uint8 Ink, float Coverage)
        {
            return static_cast<uint8>(FMath::Clamp(FMath::RoundHalfToEven(Background - Coverage * (255 - Ink)), 0.f, 255.f));
        }

        bool Draw(const FSlot& Slot, FStringView Stamp, FPatch& Patch)
        {
            const FIntPoint OutSize = Slot.CellPatch.Size();
            const auto Horizontal = Weights(Slot.PageSize.X, Slot.CellPatch.Min.X, OutSize.X);
            const auto Vertical = Weights(Slot.PageSize.Y, Slot.CellPatch.Min.Y, OutSize.Y);
            const auto XRange = SampleRange(Horizontal);
            const auto YRange = SampleRange(Vertical);
            const int32 Width = XRange.Y - XRange.X, Height = YRange.Y - YRange.X;
            TArray<float> Coverage;
            Coverage.SetNumZeroed(Width * Height);
            float Pen = Slot.PenX;
            TCHAR Previous = 0;
            for (const TCHAR Character : Stamp)
            {
                if (Previous) Pen += Slot.Kerning.FindRef(PairKey(Previous, Character));
                const FGlyph* Glyph = Slot.Glyphs.Find(Character);
                if (!Glyph) return false;
                const int32 X = FMath::FloorToInt(Pen + (Slot.bRoundPen ? .5f : 0.f)) + Glyph->Offset.X - XRange.X;
                const int32 Y = Slot.Baseline + Glyph->Offset.Y - YRange.X;
                for (int32 Row = 0; Row < Glyph->Size.Y; ++Row)
                for (int32 Column = 0; Column < Glyph->Size.X; ++Column)
                {
                    if (X + Column < 0 || X + Column >= Width || Y + Row < 0 || Y + Row >= Height) continue;
                    auto& Value = Coverage[(Y + Row) * Width + X + Column];
                    Value = FMath::Max(Value, Glyph->Coverage[Row * Glyph->Size.X + Column] * (1.f / 255.f));
                }
                Pen += Glyph->Advance;
                Previous = Character;
            }

            TArray<float> Rows;
            Rows.SetNumUninitialized(OutSize.X * Height);
            for (int32 Y = 0; Y < Height; ++Y)
            for (int32 X = 0; X < OutSize.X; ++X)
            {
                const FFilter& Filter = Horizontal[X];
                const int32 Start = Y * Width + Filter.Start - XRange.X;
                float Sum = 0.f;
                for (int32 Tap = 0; Tap < Filter.Weights.Num(); ++Tap)
                    Sum += Filter.Weights[Tap] * Coverage[Start + Tap];
                Rows[Y * OutSize.X + X] = Sum;
            }

            Patch.Slot = Slot.Id;
            Patch.AtlasTexels = FIntRect(Slot.AtlasOrigin + Slot.CellPatch.Min, Slot.AtlasOrigin + Slot.CellPatch.Max);
            Patch.Pixels.SetNumUninitialized(OutSize.X * OutSize.Y);
            for (int32 Y = 0; Y < OutSize.Y; ++Y)
            for (int32 X = 0; X < OutSize.X; ++X)
            {
                const FFilter& Filter = Vertical[Y];
                const int32 Start = Filter.Start - YRange.X;
                float Sum = 0.f;
                for (int32 Tap = 0; Tap < Filter.Weights.Num(); ++Tap)
                    Sum += Filter.Weights[Tap] * Rows[(Start + Tap) * OutSize.X + X];
                const int32 Index = Y * OutSize.X + X;
                const int32 Background = Index * 3;
                Patch.Pixels[Index] = FColor(InkChannel(Slot.Background[Background], Slot.Ink.R, Sum),
                    InkChannel(Slot.Background[Background + 1], Slot.Ink.G, Sum),
                    InkChannel(Slot.Background[Background + 2], Slot.Ink.B, Sum), 255);
            }
            return true;
        }
    }

    FString DateStamp(FDateTime Clock)
    {
        constexpr int32 Year = 1990;
        const int32 Month = Clock.GetMonth();
        const int32 Day = FMath::Min(Clock.GetDay(), FDateTime::DaysInMonth(Year, Month));
        const FDateTime Shift = FDateTime(Year, Month, Day) - FTimespan::FromDays(Clock.GetHour() >= 7 ? 1. : 2.);
        return FString::Printf(TEXT("%02d-%02d-%02d"), Shift.GetMonth(), Shift.GetDay(), Shift.GetYear() % 100);
    }

    bool Compose(FDateTime Clock, FRunPrint& Result, FString& Error)
    {
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/StationPaper/Prop_StationPaper_Dates.json");
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Path) ||
            !FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString().Equals(SourceDigest, ESearchCase::IgnoreCase))
        {
            Error = TEXT("The station paper dates differ from their pinned Unity glyph source.");
            return false;
        }
        FString Text;
        FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
        TSharedPtr<FJsonObject> Root;
        const TArray<TSharedPtr<FJsonValue>>* Slots = nullptr;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root ||
            Root->GetIntegerField(TEXT("version")) != 1 || Root->GetIntegerField(TEXT("cellPx")) != CellSize ||
            Root->GetIntegerField(TEXT("grid")) != Grid || !Root->TryGetArrayField(TEXT("slots"), Slots) || Slots->Num() != 3)
        {
            Error = TEXT("The station paper date source must describe the three authored slots.");
            return false;
        }

        FRunPrint Produced;
        Produced.Stamp = DateStamp(Clock);
        for (const auto& Entry : *Slots)
        {
            FSlot Slot;
            if (!ReadSlot(*Entry->AsObject(), Slot) || !Draw(Slot, Produced.Stamp, Produced.Patches.AddDefaulted_GetRef()))
            {
                Error = TEXT("An authored station date glyph or background could not be composed.");
                return false;
            }
        }
        Result = MoveTemp(Produced);
        Error.Reset();
        return true;
    }
}
