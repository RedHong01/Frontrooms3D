#include "FrontRoomsPhoneCardPrint.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPhoneCardPrint
{
    namespace
    {
        struct FLocale
        {
            const TCHAR* Code;
            const TCHAR* Suffix;
            const TCHAR* PngSha1;
        };

        // Authored Unity source 2472238a264878a0605becb3e54d2cc5e88e6bca.
        constexpr FLocale English = {TEXT("en"), nullptr, TEXT("A265ACF6A15A0B997F2046B4B2EA28B56A5A3938")};
        constexpr FLocale Locales[] = {
            {TEXT("de"), TEXT("de"), TEXT("1A5424A97ACC006AFEE1ED4AD182F4FFE1577AD0")},
            {TEXT("es"), TEXT("es"), TEXT("289B3A66519D82A8459C55DE1C281998DEF7650F")},
            {TEXT("fr"), TEXT("fr"), TEXT("8214A0D2B493C340B1A6CE0B6ED10B054FF74B26")},
            {TEXT("ja"), TEXT("ja"), TEXT("A259FD07E83CB90F625675A7486F20B236AD6D9A")},
            {TEXT("ko"), TEXT("ko"), TEXT("B0037A3161FD8F854A0AA89E5E0697A3B2DFAFB9")},
            {TEXT("pt-BR"), TEXT("pt_BR"), TEXT("CF6464C80AD4663150B098D282130E4065744C0C")},
            {TEXT("ru"), TEXT("ru"), TEXT("63295140BFC53566B2EDEDF1CAC7C2CA0790B65A")},
            {TEXT("zh-Hans"), TEXT("zh_Hans"), TEXT("FDBFAE613F20DCCE92D10937C494C0EDB9279069")},
            {TEXT("zh-Hant"), TEXT("zh_Hant"), TEXT("563D562B472A9381BDDCD74CD7B94AAF07C35FBA")},
        };

        constexpr TCHAR EnglishMaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Print_PhoneCard.M_Print_PhoneCard");
        constexpr TCHAR OutputFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/PhoneCard/");

        FSoftObjectPath MaterialPath(const FLocale& Locale)
        {
            const FString Name = FString(TEXT("M_Print_PhoneCard_")) + Locale.Suffix;
            return FSoftObjectPath(OutputFolder + Name + TEXT(".") + Name);
        }

#if WITH_EDITOR
        constexpr TCHAR RelativePrint[] = TEXT("Print/PhoneCard/phone_card_print");
        const FName FingerprintTag(TEXT("FrontRoomsPhoneCardPrintSource"));

        FSoftObjectPath ImportedTexturePath(const FLocale& Locale)
        {
            FString Path(TEXT("/Game/FrontRooms/UnityImported/Textures/"));
            if (Locale.Suffix) Path += FString(TEXT("WorldText/")) + Locale.Suffix + TEXT("/");
            return FSoftObjectPath(Path + RelativePrint + TEXT(".phone_card_print"));
        }

        FString SourcePngPath(const FLocale& Locale)
        {
            FString Path(TEXT("Assets/Resources/"));
            if (Locale.Suffix) Path += FString(TEXT("WorldText/")) + Locale.Code + TEXT("/");
            return Path + RelativePrint + TEXT(".png");
        }

        bool VerifyImport(const UTexture2D& Texture, const FString& RelativePng, const TArray64<uint8>& OriginalFile)
        {
            if (!Texture.AssetImportData) return false;
            const auto& Files = Texture.AssetImportData->GetSourceData().SourceFiles;
            if (Files.Num() != 1 || !Files[0].FileHash.IsValid()) return false;

            FString ImportPath = Files[0].RelativeFilename;
            FPaths::NormalizeFilename(ImportPath);
            return (ImportPath == RelativePng || ImportPath.EndsWith(TEXT("/") + RelativePng, ESearchCase::CaseSensitive)) &&
                LexToString(Files[0].FileHash).Equals(
                    FMD5::HashBytes(OriginalFile.GetData(), OriginalFile.Num()), ESearchCase::IgnoreCase);
        }

        bool VerifySourcePixels(UTexture2D& Texture, const TArray64<uint8>& OriginalFile)
        {
            FImage Image;
            if (!FImageUtils::DecompressImage(OriginalFile.GetData(), OriginalFile.Num(), Image) ||
                Image.SizeX != 1524 || Image.SizeY != 916 || Image.NumSlices != 1)
                return false;

            // Retain the encoded sRGB channel values and scanline order.
            Image.ChangeFormat(ERawImageFormat::BGRA8, Image.GammaSpace);
            TArray64<uint8> Pixels;
            return Texture.Source.IsValid() && Texture.Source.GetSizeX() == Image.SizeX &&
                Texture.Source.GetSizeY() == Image.SizeY && Texture.Source.GetNumSlices() == 1 &&
                Texture.Source.GetFormat() == TSF_BGRA8 && Texture.Source.GetMipData(Pixels, 0) &&
                Pixels.Num() == Image.RawData.Num() &&
                FMemory::Memcmp(Pixels.GetData(), Image.RawData.GetData(), Pixels.Num()) == 0;
        }

        UTexture2D* ReadAdmittedTexture(const FString& Root, const FLocale& Locale, FString& Error)
        {
            const FString RelativePng = SourcePngPath(Locale);
            const FString OriginalPath = Root / RelativePng;
            TArray64<uint8> Original;
            if (!FFileHelper::LoadFileToArray(Original, *OriginalPath) ||
                !FSHA1::HashBuffer(Original.GetData(), Original.Num()).ToString().Equals(
                    Locale.PngSha1, ESearchCase::IgnoreCase))
            {
                Error = FString::Printf(TEXT("Phone-card PNG differs from its pinned source: %s"), *OriginalPath);
                return nullptr;
            }

            const FSoftObjectPath Path = ImportedTexturePath(Locale);
            auto* Texture = Cast<UTexture2D>(Path.TryLoad());
            if (!Texture || Texture->GetPathName() != Path.ToString() || !Texture->SRGB ||
                Texture->CompressionSettings != TC_Default || !VerifyImport(*Texture, RelativePng, Original) ||
                !VerifySourcePixels(*Texture, Original))
            {
                Error = FString::Printf(TEXT("Phone-card texture does not match its admitted source: %s"), *Path.ToString());
                return nullptr;
            }
            return Texture;
        }

        bool SameTextureSettings(const UTexture2D& Base, const UTexture2D& Variant)
        {
            return Variant.SRGB == Base.SRGB && Variant.CompressionSettings == Base.CompressionSettings &&
                Variant.CompressionNoAlpha == Base.CompressionNoAlpha && Variant.CompressionQuality == Base.CompressionQuality &&
                Variant.bFlipGreenChannel == Base.bFlipGreenChannel &&
                Variant.VirtualTextureStreaming == Base.VirtualTextureStreaming &&
                Variant.LODGroup == Base.LODGroup && Variant.Filter == Base.Filter &&
                Variant.AddressX == Base.AddressX && Variant.AddressY == Base.AddressY &&
                Variant.PowerOfTwoMode == Base.PowerOfTwoMode && Variant.MipGenSettings == Base.MipGenSettings &&
                Variant.AdjustBrightness == Base.AdjustBrightness && Variant.AdjustBrightnessCurve == Base.AdjustBrightnessCurve &&
                Variant.AdjustVibrance == Base.AdjustVibrance && Variant.AdjustSaturation == Base.AdjustSaturation &&
                Variant.AdjustRGBCurve == Base.AdjustRGBCurve && Variant.AdjustHue == Base.AdjustHue &&
                Variant.AdjustMinAlpha == Base.AdjustMinAlpha && Variant.AdjustMaxAlpha == Base.AdjustMaxAlpha;
        }

        UMaterialExpressionTextureSample* FindPrintSample(UMaterial& Material, const UTexture2D& Texture)
        {
            UMaterialExpressionTextureSample* Sample = nullptr;
            for (UMaterialExpression* Expression : Material.GetExpressions())
            {
                const auto* TextureNode = Cast<UMaterialExpressionTextureBase>(Expression);
                if (!TextureNode || TextureNode->Texture != &Texture) continue;
                if (Sample || TextureNode->GetClass() != UMaterialExpressionTextureSample::StaticClass())
                    return nullptr;
                Sample = CastChecked<UMaterialExpressionTextureSample>(Expression);
            }
            return Sample;
        }

        using FTextureSwaps = TMap<const UTexture*, UTexture2D*>;

        bool SameInput(const FExpressionInput* Base, const FExpressionInput* Variant,
            const TMap<const UMaterialExpression*, const UMaterialExpression*>& Copies)
        {
            if (!Base || !Variant) return Base == Variant;
            if (Base->Expression && !Copies.Contains(Base->Expression)) return false;
            return Copies.FindRef(Base->Expression) == Variant->Expression &&
                Base->OutputIndex == Variant->OutputIndex && Base->Mask == Variant->Mask &&
                Base->MaskR == Variant->MaskR && Base->MaskG == Variant->MaskG &&
                Base->MaskB == Variant->MaskB && Base->MaskA == Variant->MaskA;
        }

        bool SameGraph(UMaterial& Base, UMaterial& Variant, const FTextureSwaps& Swaps)
        {
            const auto BaseExpressions = Base.GetExpressions();
            const auto VariantExpressions = Variant.GetExpressions();
            if (BaseExpressions.Num() != VariantExpressions.Num() ||
                Base.MaterialDomain != Variant.MaterialDomain || Base.GetBlendMode() != Variant.GetBlendMode() ||
                Base.GetShadingModels() != Variant.GetShadingModels() || Base.IsTwoSided() != Variant.IsTwoSided())
                return false;

            TMap<const UMaterialExpression*, const UMaterialExpression*> Copies;
            for (int32 Index = 0; Index < BaseExpressions.Num(); ++Index)
            {
                UMaterialExpression* A = BaseExpressions[Index];
                UMaterialExpression* B = VariantExpressions[Index];
                if (!A || !B || A == B || A->GetClass() != B->GetClass() || A->GetFName() != B->GetFName())
                    return false;
                Copies.Add(A, B);
                if (const auto* Original = Cast<UMaterialExpressionTextureBase>(A))
                {
                    const auto* Duplicate = CastChecked<UMaterialExpressionTextureBase>(B);
                    const UTexture* Expected = Original->Texture.Get();
                    if (auto* Replacement = Swaps.FindRef(Expected)) Expected = Replacement;
                    if (Duplicate->Texture != Expected || Duplicate->SamplerType != Original->SamplerType)
                        return false;
                }
            }

            for (int32 Index = 0; Index < BaseExpressions.Num(); ++Index)
            {
                FExpressionInputIterator Original(BaseExpressions[Index]);
                FExpressionInputIterator Localized(VariantExpressions[Index]);
                for (; Original && Localized; ++Original, ++Localized)
                    if (!SameInput(Original.Input, Localized.Input, Copies)) return false;
                if (static_cast<bool>(Original) != static_cast<bool>(Localized)) return false;
            }
            for (int32 Index = MP_BaseColor; Index < MP_MAX; ++Index)
            {
                const auto Output = static_cast<EMaterialProperty>(Index);
                if (!SameInput(Base.GetExpressionInputForProperty(Output), Variant.GetExpressionInputForProperty(Output),
                        Copies))
                    return false;
            }
            return true;
        }

        bool LoadExisting(const FSoftObjectPath& Path, const FString& Fingerprint, UMaterial*& Out)
        {
            if (!FPackageName::DoesPackageExist(Path.GetLongPackageName()))
                return Path.ResolveObject() == nullptr;
            Out = Cast<UMaterial>(Path.TryLoad());
            return Out && Out->GetPathName() == Path.ToString() &&
                Fingerprint == Out->GetOutermost()->GetMetaData().GetValue(Out, FingerprintTag);
        }

        bool SaveNew(UMaterial& Material, const FString& Fingerprint)
        {
            auto* Package = Material.GetOutermost();
            Package->GetMetaData().SetValue(&Material, FingerprintTag, *Fingerprint);
            Package->MarkPackageDirty();
            Material.SetFlags(RF_Public | RF_Standalone);
            const FString Filename = FPackageName::LongPackageNameToFilename(
                Package->GetName(), FPackageName::GetAssetPackageExtension());
            if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)) return false;
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            if (!UPackage::SavePackage(Package, &Material, *Filename, Args)) return false;
            FAssetRegistryModule::AssetCreated(&Material);
            return true;
        }
#endif
    }

    bool Apply(UStaticMeshComponent& Card, FStringView Language)
    {
        const UStaticMesh* Mesh = Card.GetStaticMesh();
        if (!Mesh) return false;

        const auto& Slots = Mesh->GetStaticMaterials();
        int32 Front = INDEX_NONE;
        UMaterialInterface* Stock = nullptr;
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            auto* Material = Slots[Index].MaterialInterface.Get();
            if (!Material || Material->GetPathName() != EnglishMaterialPath) continue;
            if (Front != INDEX_NONE) return false;
            Front = Index;
            Stock = Material;
        }
        if (!Stock) return false;

        UMaterialInterface* Current = Card.GetMaterial(Front);
        if (Current && Current != Stock &&
            !Current->GetOutermost()->GetName().StartsWith(OutputFolder, ESearchCase::CaseSensitive))
            return false;

        UMaterialInterface* Selected = Stock;
        for (const FLocale& Locale : Locales)
        {
            if (!Language.Equals(Locale.Code, ESearchCase::CaseSensitive)) continue;
            if (auto* Localized = Cast<UMaterialInterface>(MaterialPath(Locale).TryLoad()))
                Selected = Localized;
            break;
        }
        if (Current != Selected) Card.SetMaterial(Front, FrontRoomsSurfaceBinding::PrepareForDraw(Selected));
        return true;
    }

    void Follow(UStaticMeshComponent& Card, FString& AppliedLanguage)
    {
        const FString Language = FrontRoomsPhoneText::Language();
        if (AppliedLanguage == Language) return;
        Apply(Card, Language);
        AppliedLanguage = Language;
    }

#if WITH_EDITOR
    bool Bake(const FString& UnityRoot, FString& Error)
    {
        const FString Root = FPaths::ConvertRelativePathToFull(UnityRoot);
        auto* Base = LoadObject<UMaterial>(nullptr, EnglishMaterialPath);
        if (!Base || Base->GetPathName() != EnglishMaterialPath)
        {
            Error = TEXT("The original phone-card front material is missing.");
            return false;
        }

        auto* EnglishTexture = ReadAdmittedTexture(Root, English, Error);
        if (!EnglishTexture) return false;
        const auto* BaseSample = FindPrintSample(*Base, *EnglishTexture);
        if (!BaseSample || BaseSample->SamplerType != MaterialExpressionUtils::GetSamplerTypeForTexture(EnglishTexture))
        {
            Error = TEXT("The stock phone card must sample its original printed color texture once.");
            return false;
        }

        struct FBakeEntry
        {
            FTextureSwaps Swaps;
            FString Fingerprint;
            UMaterial* Material = nullptr;
        };

        FBakeEntry Entries[UE_ARRAY_COUNT(Locales)];
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Locales); ++Index)
        {
            const FLocale& Locale = Locales[Index];
            auto& Entry = Entries[Index];
            auto* Texture = ReadAdmittedTexture(Root, Locale, Error);
            if (!Texture) return false;
            if (!SameTextureSettings(*EnglishTexture, *Texture))
            {
                Error = FString::Printf(TEXT("Phone-card texture settings differ from the English card: %s"), Locale.Code);
                return false;
            }
            Entry.Swaps.Add(EnglishTexture, Texture);
            Entry.Fingerprint = FString(TEXT("PhoneCardPrint/1/")) + Base->GetLightingGuid().ToString() +
                TEXT("/") + English.PngSha1 + TEXT("/") + Locale.PngSha1;
            if (!LoadExisting(MaterialPath(Locale), Entry.Fingerprint, Entry.Material) ||
                (Entry.Material && !SameGraph(*Base, *Entry.Material, Entry.Swaps)))
            {
                Error = FString::Printf(TEXT("An existing localized phone-card material differs from the bake: %s"), Locale.Code);
                return false;
            }
        }

        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Locales); ++Index)
        {
            const FLocale& Locale = Locales[Index];
            auto& Entry = Entries[Index];
            if (!Entry.Material)
            {
                const auto Path = MaterialPath(Locale);
                Entry.Material = DuplicateObject<UMaterial>(Base, CreatePackage(*Path.GetLongPackageName()),
                    FName(*Path.GetAssetName()));
                auto* Print = FindPrintSample(*Entry.Material, *EnglishTexture);
                if (!Print)
                {
                    Error = FString::Printf(TEXT("The cloned phone-card graph is missing its color sample: %s"), Locale.Code);
                    return false;
                }
                Entry.Material->PreEditChange(nullptr);
                Print->Texture = Entry.Swaps.FindChecked(EnglishTexture);
                Entry.Material->PostEditChange();
                if (!SameGraph(*Base, *Entry.Material, Entry.Swaps) || !SaveNew(*Entry.Material, Entry.Fingerprint))
                {
                    Error = FString::Printf(TEXT("Could not save an equivalent phone-card front material: %s"), Locale.Code);
                    return false;
                }
            }
            UE_LOG(LogTemp, Display, TEXT("Phone-card front %s: source pixels and copied graph verified."), Locale.Code);
        }
        return true;
    }
#endif
}
