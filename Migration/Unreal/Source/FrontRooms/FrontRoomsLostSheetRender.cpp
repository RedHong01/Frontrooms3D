#include "FrontRoomsLostSheetRender.h"

#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PixelFormat.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsLostSheetRender
{
    struct FAtlasData
    {
        std::vector<uint8> Ink, Colours;
        std::vector<Paper::AtlasBand> InkBands, ColourBands;
        std::vector<Paper::AtlasWord> Words;
        std::vector<std::string> Text;
        Paper::Atlas View;
    };

    namespace
    {
        const TCHAR* const FilenameBase = TEXT("Prop_EvacPlan_Live_");

        template<size_t Count>
        bool ReadInts(const FJsonObject& Object, const TCHAR* Name, std::array<int32, Count>& Values, bool bSigned = false)
        {
            const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
            if (!Object.TryGetArrayField(Name, List) || List->Num() != static_cast<int32>(Count)) return false;
            for (size_t i = 0; i < Count; ++i)
            {
                double Value;
                if (!(*List)[static_cast<int32>(i)]->TryGetNumber(Value) || !FMath::IsFinite(Value) || Value < (bSigned ? -8192. : 0.) || Value > 8192. ||
                    Value != FMath::FloorToDouble(Value)) return false;
                Values[i] = static_cast<int32>(Value);
            }
            return true;
        }

        bool ReadWord(const FJsonObject& Row, FAtlasData& Data, const FIntPoint Extent, Paper::AtlasWord& Word)
        {
            std::array<int32, 4> Rect;
            FString Key, Style;
            double Advance, X, Y;
            const TArray<TSharedPtr<FJsonValue>>* Origin = nullptr;
            if (!Row.TryGetStringField(TEXT("key"), Key) || !Row.TryGetStringField(TEXT("style"), Style) ||
                Key.IsEmpty() || Style.IsEmpty() || !ReadInts(Row, TEXT("rect"), Rect) ||
                !Row.TryGetArrayField(TEXT("origin"), Origin) || Origin->Num() != 2 ||
                !(*Origin)[0]->TryGetNumber(X) || !(*Origin)[1]->TryGetNumber(Y) ||
                !Row.TryGetNumberField(TEXT("adv"), Advance)) return false;
            if (Rect[2] <= 0 || Rect[3] <= 0 || Rect[0] + Rect[2] > Extent.X || Rect[1] + Rect[3] > Extent.Y ||
                !FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Advance) ||
                FMath::Abs(X) > 8192. || FMath::Abs(Y) > 8192. || Advance <= 0. || Advance > 432.) return false;
            Word.key = Data.Text.emplace_back(TCHAR_TO_UTF8(*Key));
            Word.style = Data.Text.emplace_back(TCHAR_TO_UTF8(*Style));
            Word.pixels = {{}, Paper::Black, Rect[0], Rect[1], Rect[2], Rect[3], 0, 0};
            // FrontRoomsEgressSheet's LayoutWord stores these fields as floats.
            Word.origin = {static_cast<float>(X), static_cast<float>(Y)};
            Word.advance = static_cast<float>(Advance);
            return true;
        }

        bool ReadBand(const FJsonObject& Row, FAtlasData& Data, const FIntPoint Extent, bool bColour, Paper::AtlasBand& Band)
        {
            FString Block, Ink;
            std::array<int32, 4> Rect;
            std::array<int32, 2> Target;
            if (!Row.TryGetStringField(TEXT("block"), Block) || Block.IsEmpty() ||
                !ReadInts(Row, TEXT("rect"), Rect) || !ReadInts(Row, TEXT("texel"), Target, true) ||
                (!bColour && !Row.TryGetStringField(TEXT("ink"), Ink))) return false;
            if (Rect[2] <= 0 || Rect[3] <= 0 || Rect[0] + Rect[2] > Extent.X || Rect[1] + Rect[3] > Extent.Y)
                return false;
            Paper::Rgb Colour = Paper::Black;
            if (!bColour)
            {
                if (Ink == TEXT("red")) Colour = Paper::Red;
                else if (Ink == TEXT("white")) Colour = Paper::Paper;
                else if (Ink != TEXT("print")) return false;
            }
            Band = {Data.Text.emplace_back(TCHAR_TO_UTF8(*Block)), Colour,
                Rect[0], Rect[1], Rect[2], Rect[3], Target[0], Target[1]};
            return true;
        }

        TSharedPtr<const FAtlasData, ESPMode::ThreadSafe> ReadAtlas()
        {
            const FString Root = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/LostPrint");
            const auto Path = [&](const TCHAR* File) { return Root / (FString(FilenameBase) + File); };
            FString Text;
            TSharedPtr<FJsonObject> Json;
            FImage WordsImage, SwatchImage;
            if (!FFileHelper::LoadFileToString(Text, *Path(TEXT("Layout.json"))) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json ||
                !FImageUtils::LoadImage(*Path(TEXT("Words.png")), WordsImage) ||
                !FImageUtils::LoadImage(*Path(TEXT("Swatch.png")), SwatchImage))
                return {};

            std::array<int32, 2> InkSize, ColourSize;
            const TArray<TSharedPtr<FJsonValue>>* Words = nullptr;
            const TArray<TSharedPtr<FJsonValue>>* Bands = nullptr;
            const TArray<TSharedPtr<FJsonValue>>* Swatches = nullptr;
            if (!ReadInts(*Json, TEXT("wordsAtlas"), InkSize) || !ReadInts(*Json, TEXT("swatchAtlas"), ColourSize) ||
                !Json->TryGetArrayField(TEXT("words"), Words) || !Json->TryGetArrayField(TEXT("bands"), Bands) ||
                !Json->TryGetArrayField(TEXT("swatches"), Swatches) || Words->IsEmpty() || Bands->IsEmpty() ||
                Words->Num() > 4096 || Bands->Num() > 512 || Swatches->Num() > 512 ||
                InkSize[0] != WordsImage.SizeX || InkSize[1] != WordsImage.SizeY || WordsImage.NumSlices != 1 ||
                ColourSize[0] != SwatchImage.SizeX || ColourSize[1] != SwatchImage.SizeY || SwatchImage.NumSlices != 1 ||
                WordsImage.Format != ERawImageFormat::G8 || SwatchImage.Format != ERawImageFormat::BGRA8)
                return {};

            auto Data = MakeShared<FAtlasData, ESPMode::ThreadSafe>();
            Data->Text.reserve(Words->Num() * 2 + Bands->Num() + Swatches->Num());
            Data->Words.reserve(Words->Num());
            Data->InkBands.reserve(Bands->Num());
            Data->ColourBands.reserve(Swatches->Num());
            for (const auto& Value : *Words)
            {
                const TSharedPtr<FJsonObject>* Row = nullptr;
                Paper::AtlasWord Word;
                if (!Value->TryGetObject(Row) || !ReadWord(**Row, *Data, {InkSize[0], InkSize[1]}, Word)) return {};
                Data->Words.push_back(Word);
            }
            for (const auto& Value : *Bands)
            {
                const TSharedPtr<FJsonObject>* Row = nullptr;
                Paper::AtlasBand Band;
                if (!Value->TryGetObject(Row) || !ReadBand(**Row, *Data, {InkSize[0], InkSize[1]}, false, Band)) return {};
                Data->InkBands.push_back(Band);
            }
            for (const auto& Value : *Swatches)
            {
                const TSharedPtr<FJsonObject>* Row = nullptr;
                Paper::AtlasBand Band;
                if (!Value->TryGetObject(Row) || !ReadBand(**Row, *Data, {ColourSize[0], ColourSize[1]}, true, Band)) return {};
                Data->ColourBands.push_back(Band);
            }

            const auto Gray = WordsImage.AsG8();
            Data->Ink.assign(Gray.GetData(), Gray.GetData() + Gray.Num());
            const auto Pixels = SwatchImage.AsBGRA8();
            Data->Colours.reserve(Pixels.Num() * 4);
            for (const FColor Pixel : Pixels)
            {
                Data->Colours.push_back(Pixel.R);
                Data->Colours.push_back(Pixel.G);
                Data->Colours.push_back(Pixel.B);
                Data->Colours.push_back(Pixel.A);
            }
            Data->View.wordsWidth = InkSize[0];
            Data->View.swatchWidth = ColourSize[0];
            Data->View.words = Data->Ink;
            Data->View.swatches = Data->Colours;
            Data->View.bands = Data->InkBands;
            Data->View.swatchBands = Data->ColourBands;
            Data->View.letters = Data->Words;
            return Data;
        }

        UTexture2D* UploadChain(const FTextureData& Data, bool bBC1, bool bSRGB)
        {
            if (Data.Width < 4 || Data.Height < 4 || Data.Offsets.empty() || Data.Offsets.front() != 0 ||
                Data.Width > 4096 || Data.Height > 2048 ||
                Data.Offsets.size() != 1u + FMath::FloorLog2(FMath::Max(Data.Width, Data.Height)))
                return nullptr;
            const auto Format = bBC1 ? PF_DXT1 : PF_R8G8B8A8;
            int32 Width = Data.Width, Height = Data.Height;
            for (size_t Level = 0; Level < Data.Offsets.size(); ++Level)
            {
                const auto Offset = Data.Offsets[Level];
                const auto End = Level + 1 == Data.Offsets.size() ? Data.Bytes.size() : Data.Offsets[Level + 1];
                const size_t Needed = bBC1 ? size_t((Width + 3) / 4) * ((Height + 3) / 4) * 8
                    : size_t(Width) * Height * 4;
                if (End < Offset || End > Data.Bytes.size() || End - Offset != Needed ||
                    (Width == 1 && Height == 1 && Level + 1 != Data.Offsets.size()))
                    return nullptr;
                Width = FMath::Max(1, Width / 2);
                Height = FMath::Max(1, Height / 2);
            }

            auto* Texture = UTexture2D::CreateTransient(Data.Width, Data.Height, Format);
            if (!Texture) return nullptr;
            Texture->SRGB = bSRGB;
            Texture->Filter = TF_Trilinear;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->NeverStream = true;

            Width = Data.Width;
            Height = Data.Height;
            auto& Mips = Texture->GetPlatformData()->Mips;
            for (size_t Level = 0; Level < Data.Offsets.size(); ++Level)
            {
                const auto Offset = Data.Offsets[Level];
                const auto End = Level + 1 == Data.Offsets.size() ? Data.Bytes.size() : Data.Offsets[Level + 1];
                if (Level > 0) Mips.Add(new FTexture2DMipMap(Width, Height, 1));
                auto& Bulk = Mips[static_cast<int32>(Level)].BulkData;
                Bulk.Lock(LOCK_READ_WRITE);
                void* Bytes = Bulk.Realloc(static_cast<int64>(End - Offset));
                FMemory::Memcpy(Bytes, Data.Bytes.data() + Offset, End - Offset);
                Bulk.Unlock();
                Width = FMath::Max(1, Width / 2);
                Height = FMath::Max(1, Height / 2);
            }
            Texture->UpdateResource();
            return Texture;
        }
    }

    TSharedPtr<const FAtlasData, ESPMode::ThreadSafe> LoadAtlas()
    {
        check(IsInGameThread());
        // A retained atlas is shared by active worlds and workers. A failed load
        // does not keep later sessions from using newly staged source assets.
        static TWeakPtr<const FAtlasData, ESPMode::ThreadSafe> Cached;
        auto Data = Cached.Pin();
        if (!Data)
        {
            Data = ReadAtlas();
            Cached = Data;
        }
        return Data;
    }

    bool FPrintJob::Begin(const FSheetKey& InKey, const Paper::Plan& Plan, TSharedRef<const FAtlasData, ESPMode::ThreadSafe> Atlas,
        int32 Tier, bool bUseBC1)
    {
        check(IsInGameThread());
        if (Task.IsValid() || !Plan.IsValid() || Plan.route.size() > 256 || Tier < 0 || Tier > 2) return false;
        Key = InKey;
        bDiscard = false;
        Task = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Metadata = Plan, Atlas = MoveTemp(Atlas), Tier, bUseBC1,
            Cells = std::vector<Paper::Cell>(Plan.cells.begin(), Plan.cells.end()),
            Route = std::vector<frontrooms::migration::GridCoord>(Plan.route.begin(), Plan.route.end())]() mutable
        {
            Metadata.cells = Cells;
            Metadata.route = Route;
            auto Result = MakeUnique<FTextures>();
            Paper::Raster Raster(Tier);
            const auto Marks = Paper::DrawArtwork(Raster, Metadata, Atlas->View);
            auto Textures = Paper::FinishTextures(std::move(Raster), Marks);
            Result->bBC1 = bUseBC1;
            if (bUseBC1)
            {
                auto Print = Paper::EncodeBc1(Textures.print), Glow = Paper::EncodeBc1(Textures.glow);
                Result->Print = {Print.width, Print.height, std::move(Print.offsets), std::move(Print.blocks)};
                Result->Glow = {Glow.width, Glow.height, std::move(Glow.offsets), std::move(Glow.blocks)};
            }
            else
            {
                auto& Print = Textures.print;
                auto& Glow = Textures.glow;
                Result->Print = {Print.width, Print.height, std::move(Print.offsets), std::move(Print.rgba)};
                Result->Glow = {Glow.width, Glow.height, std::move(Glow.offsets), std::move(Glow.rgba)};
            }
            return Result;
        }, UE::Tasks::ETaskPriority::BackgroundLow);
        return true;
    }

    void FPrintJob::Invalidate()
    {
        check(IsInGameThread());
        bDiscard = true;
    }

    ECompletion FPrintJob::Consume(const FSheetKey& CurrentKey, FTextures& Result)
    {
        check(IsInGameThread());
        if (!Task.IsValid()) return ECompletion::Idle;
        if (!Task.IsCompleted()) return ECompletion::Painting;
        auto Completed = MoveTemp(Task.GetResult());
        Task = {};
        if (bDiscard || CurrentKey != Key) return ECompletion::Dropped;
        if (!Completed) return ECompletion::Failed;
        Result = MoveTemp(*Completed);
        return ECompletion::Ready;
    }

    bool DesktopBC1Available()
    {
        check(IsInGameThread());
        return GPixelFormats[PF_DXT1].Supported;
    }

    bool Upload(const FTextures& Data, FUploaded& Textures)
    {
        check(IsInGameThread());
        FUploaded Result;
        Result.Print.Reset(UploadChain(Data.Print, Data.bBC1, true));
        if (!Result.Print) return false;
        Result.Glow.Reset(UploadChain(Data.Glow, Data.bBC1, false));
        if (!Result.Glow) return false;
        Textures = MoveTemp(Result);
        return true;
    }
}
