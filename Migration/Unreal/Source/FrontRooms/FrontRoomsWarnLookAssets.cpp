#include "FrontRoomsWarnLookAssets.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsWarnLookAssets
{
    namespace
    {
        FString PackageOf(const TCHAR* Name)
        {
            return FString(TEXT("/Game/FrontRooms/RuntimeMaterials/WarnLook/T_")) + Name;
        }
    }

    FString ObjectPath(const TCHAR* Name)
    {
        return PackageOf(Name) + TEXT(".T_") + Name;
    }

#if WITH_EDITOR
    FString SourcePath(const TCHAR* Name)
    {
        FString Source = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),
            TEXT("../../Assets/Resources/Rendering/WarnLook"), FString(Name) + TEXT(".png")));
        FPaths::NormalizeFilename(Source);
        return Source;
    }

    namespace
    {
        constexpr int32 Size = 1024;

        // Four channels of numbers: no colour space, no compression, plain averages for the smaller sizes, as the original imports them.
        bool HasSettings(const UTexture2D& Texture)
        {
            return !Texture.SRGB && Texture.CompressionSettings == TC_VectorDisplacementmap && Texture.MipGenSettings == TMGS_SimpleAverage &&
                Texture.Filter == TF_Trilinear && Texture.AddressX == TA_Wrap && Texture.AddressY == TA_Wrap && Texture.NeverStream;
        }

        bool Import(const TCHAR* Name)
        {
            const FString Source = SourcePath(Name);
            const auto Hash = FMD5Hash::HashFile(*Source);
            if (!Hash.IsValid())
            {
                UE_LOG(LogTemp, Error, TEXT("Missing glass texture of the warn look: %s"), *Source);
                return false;
            }
            auto* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath(Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (Texture && Texture->AssetImportData && HasSettings(*Texture))
            {
                const auto& Files = Texture->AssetImportData->GetSourceData().SourceFiles;
                if (!Files.IsEmpty() && Files[0].FileHash == Hash) return true;
            }

            FImage Image;
            if (!FImageUtils::LoadImage(*Source, Image) || Image.Format != ERawImageFormat::BGRA8 || Image.SizeX != Size || Image.SizeY != Size)
            {
                UE_LOG(LogTemp, Error, TEXT("Glass texture %s of the warn look must be a %d-square picture of 8 bits a channel."), Name, Size);
                return false;
            }
            auto* Package = CreatePackage(*PackageOf(Name));
            const bool bNew = Texture == nullptr;
            if (bNew) Texture = NewObject<UTexture2D>(Package, FName(FString(TEXT("T_")) + Name), RF_Public | RF_Standalone);
            Texture->PreEditChange(nullptr);
            Texture->SRGB = false;
            Texture->CompressionSettings = TC_VectorDisplacementmap;
            Texture->MipGenSettings = TMGS_SimpleAverage;
            Texture->Filter = TF_Trilinear;
            Texture->AddressX = TA_Wrap;
            Texture->AddressY = TA_Wrap;
            Texture->NeverStream = true;
            Texture->Source.Init(Size, Size, 1, 1, TSF_BGRA8, Image.RawData.GetData());
            if (!Texture->AssetImportData)
                Texture->AssetImportData = NewObject<UAssetImportData>(Texture, TEXT("AssetImportData"));
            Texture->AssetImportData->Update(Source, Hash);
            Texture->PostEditChange();

            if (bNew) FAssetRegistryModule::AssetCreated(Texture);
            Package->MarkPackageDirty();
            FString Filename;
            if (!FPackageName::TryConvertLongPackageNameToFilename(Package->GetName(), Filename, FPackageName::GetAssetPackageExtension()) ||
                !IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)) return false;
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package, Texture, *Filename, Args);
        }
    }

    bool Generate()
    {
        bool bSaved = true;
        for (const TCHAR* Name : Names) bSaved &= Import(Name);
        return bSaved;
    }
#endif
}
