#include "FrontRoomsPrintAssets.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/Texture2DArray.h"
#include "ImageUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsPrintAssets
{
    namespace
    {
        constexpr int32 Columns = 4;
        constexpr int32 Size = 2048;
        constexpr int32 MipCount = 12;
        constexpr float CreamMix = .55f;
        constexpr TCHAR PackageFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/");

        struct FInkFootprint
        {
            float Weight;
            float WeightedDensity;
            float Cream;
        };

        uint8 Channel(float Value)
        {
            return static_cast<uint8>(FMath::RoundHalfToEven(FMath::Clamp(Value, 0.f, 1.f) * 255.f));
        }

        void CopySlice(const FImage& Sheet, int32 Slice, FColor* Base)
        {
            const int32 SliceTop = Slice / Columns * Size;
            const int32 SliceLeft = Slice % Columns * Size;
            const auto Pixels = Sheet.AsBGRA8();
            for (int32 Row = 0; Row < Size; ++Row)
            {
                const int64 Offset = static_cast<int64>(SliceTop + Row) * Sheet.SizeX + SliceLeft;
                FMemory::Memcpy(Base + Row * Size, Pixels.GetData() + Offset, Size * sizeof(FColor));
            }
        }

        void BuildMips(const FColor* Base, FColor* const* Mips, int32 Slice)
        {
            TArray<FInkFootprint> Footprints;
            Footprints.SetNumUninitialized(Size * Size);
            for (int32 Index = 0; Index < Footprints.Num(); ++Index)
            {
                const float Density = Base[Index].R / 255.f;
                const float Cream = Base[Index].G / 255.f;
                const float Weight = 1.f - CreamMix * Cream;
                Footprints[Index] = {Weight, Weight * Density, Cream};
            }

            for (int32 Mip = 1; Mip < MipCount; ++Mip)
            {
                const int32 Side = Size >> Mip;
                const int32 Parent = Side * 2;
                const int32 Pixels = Side * Side;
                FColor* Colors = Mips[Mip] + static_cast<int64>(Pixels) * Slice;
                for (int32 Y = 0; Y < Side; ++Y)
                    for (int32 X = 0; X < Side; ++X)
                    {
                        const int32 Index = Y * Side + X;
                        const int32 First = 2 * (Y * Parent + X);
                        const auto A = Footprints[First];
                        const auto B = Footprints[First + 1];
                        const auto C = Footprints[First + Parent];
                        const auto D = Footprints[First + Parent + 1];
                        const float Weight = .25f * (A.Weight + B.Weight + C.Weight + D.Weight);
                        const float Density = .25f * (A.WeightedDensity + B.WeightedDensity + C.WeightedDensity + D.WeightedDensity);
                        const float Cream = .25f * (A.Cream + B.Cream + C.Cream + D.Cream);
                        Footprints[Index] = {Weight, Density, Cream};
                        Colors[Index] = FColor(Channel(Density / Weight), Channel(Cream), 0, 255);
                    }
            }
        }

        bool BuildArray(const TCHAR* Name, int32 Slices)
        {
            FString Source = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),
                TEXT("../../Assets/Resources/Print"), FString(Name) + TEXT(".png")));
            FPaths::NormalizeFilename(Source);
            const auto Hash = FMD5Hash::HashFile(*Source);
            if (!Hash.IsValid())
            {
                UE_LOG(LogTemp, Error, TEXT("Missing authored print atlas: %s"), *Source);
                return false;
            }

            const FString PackageName = FString(PackageFolder) + Name;
            const FString ObjectPath = PackageName + TEXT(".") + Name;
            auto* Asset = LoadObject<UTexture2DArray>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (Asset && Asset->AssetImportData && Asset->Source.GetSizeX() == Size &&
                Asset->Source.GetSizeY() == Size && Asset->Source.GetNumSlices() == Slices &&
                Asset->Source.GetNumMips() == MipCount)
            {
                const auto& Files = Asset->AssetImportData->GetSourceData().SourceFiles;
                if (!Files.IsEmpty() && Files[0].FileHash == Hash) return true;
            }

            FImage Sheet;
            if (!FImageUtils::LoadImage(*Source, Sheet) || Sheet.Format != ERawImageFormat::BGRA8 ||
                Sheet.SizeX != Columns * Size || Sheet.SizeY != Slices / Columns * Size)
            {
                UE_LOG(LogTemp, Error, TEXT("Print atlas %s must contain %d encoded %d-square slices in four columns."),
                    Name, Slices, Size);
                return false;
            }

            auto* Package = CreatePackage(*PackageName);
            const bool bNew = Asset == nullptr;
            if (bNew) Asset = NewObject<UTexture2DArray>(Package, FName(Name), RF_Public | RF_Standalone);
            Asset->PreEditChange(nullptr);
            Asset->SRGB = false;
            // These channels are pigment density and cream. Linear BC7 preserves both without normal unpacking.
            Asset->CompressionSettings = TC_BC7;
            Asset->MipGenSettings = TMGS_LeaveExistingMips;
            Asset->Filter = TF_Trilinear;
            Asset->AddressX = TA_Wrap;
            Asset->AddressY = TA_Wrap;
            Asset->AddressZ = TA_Clamp;
            Asset->bSourceGeneratedFromSourceTexturesArray = false;
            Asset->Source.Init(Size, Size, Slices, MipCount, TSF_BGRA8);

            FColor* Mips[MipCount];
            for (int32 Mip = 0; Mip < MipCount; ++Mip)
                Mips[Mip] = reinterpret_cast<FColor*>(Asset->Source.LockMip(Mip));
            for (int32 Slice = 0; Slice < Slices; ++Slice)
            {
                FColor* Base = Mips[0] + static_cast<int64>(Size) * Size * Slice;
                CopySlice(Sheet, Slice, Base);
                BuildMips(Base, Mips, Slice);
            }
            for (int32 Mip = MipCount - 1; Mip >= 0; --Mip)
                Asset->Source.UnlockMip(Mip);
            if (!Asset->AssetImportData)
                Asset->AssetImportData = NewObject<UAssetImportData>(Asset, TEXT("AssetImportData"));
            Asset->AssetImportData->Update(Source, Hash);
            Asset->PostEditChange();
            if (bNew) FAssetRegistryModule::AssetCreated(Asset);
            Package->MarkPackageDirty();

            FString Filename;
            if (!FPackageName::TryConvertLongPackageNameToFilename(PackageName,
                Filename, FPackageName::GetAssetPackageExtension())) return false;
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            if (!UPackage::SavePackage(Package, Asset, *Filename, Args)) return false;
            UE_LOG(LogTemp, Display, TEXT("Saved %s: %d authored slices, %d pigment-weighted mip levels."),
                *PackageName, Slices, MipCount);
            return true;
        }
    }

    bool Generate()
    {
        return BuildArray(TEXT("FR_Print_HardEdge"), 8) && BuildArray(TEXT("FR_Cue_HardEdge"), 16);
    }
}

#endif
