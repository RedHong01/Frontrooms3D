#include "FrontRoomsFirstRoomPrints.h"

#if WITH_EDITOR
#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsStationPlanArt.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureBase.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
    bool SaveAsset(UObject& Asset)
    {
        UPackage* Package = Asset.GetOutermost();
        Package->MarkPackageDirty();
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true) && UPackage::SavePackage(Package, &Asset, *File, Args);
    }

    /** The asset at Path, or a copy of Stock made there. */
    template <typename T>
    T* FindOrCopy(const FSoftObjectPath& Path, const T& Stock)
    {
        if (FPackageName::DoesPackageExist(Path.GetLongPackageName())) return Cast<T>(Path.TryLoad());
        T* Copy = DuplicateObject<T>(&Stock, CreatePackage(*Path.GetLongPackageName()), FName(*Path.GetAssetName()));
        if (Copy)
        {
            Copy->SetFlags(RF_Public | RF_Standalone);
            FAssetRegistryModule::AssetCreated(Copy);
        }
        return Copy;
    }

    bool Print(UTexture2D& Texture, const FString& File)
    {
        FImage Image;
        if (!FImageUtils::LoadImage(*File, Image) || Image.SizeX != Texture.Source.GetSizeX() || Image.SizeY != Texture.Source.GetSizeY())
            return false;
        Texture.PreEditChange(nullptr);
        Texture.Source.Init(Image);
        // The sheets that came with their smaller sizes drawn get them made from the new ink.
        if (Texture.MipGenSettings == TMGS_LeaveExistingMips) Texture.MipGenSettings = TMGS_SimpleAverage;
        Texture.PostEditChange();
        return SaveAsset(Texture);
    }

    bool UsesPaper(UMaterial& Material, const UTexture2D& Stock, UTexture2D& Paper)
    {
        bool bUsed = false, bChanged = false;
        for (UMaterialExpression* Expression : Material.GetExpressions())
        {
            auto* Sample = Cast<UMaterialExpressionTextureBase>(Expression);
            if (!Sample) continue;
            bUsed |= Sample->Texture == &Paper;
            if (Sample->Texture != &Stock) continue;
            if (!bChanged) Material.PreEditChange(nullptr);
            Sample->Texture = &Paper;
            bUsed = bChanged = true;
        }
        if (!bChanged) return bUsed;
        Material.PostEditChange();
        return SaveAsset(Material);
    }
}

bool FrontRoomsFirstRoomPrints::Bake(const FString& Folder)
{
    const auto* StockPaper = Cast<UTexture2D>(FrontRoomsStationPaperArt::TexturePath(TEXTVIEW("en"), 0).TryLoad());
    const auto* StockMaterial = LoadObject<UMaterial>(nullptr, FrontRoomsStationPaperArt::EnglishMaterialPath);
    if (!StockPaper || !StockMaterial) return false;
    int32 Sheets = 0, Failed = 0;
    for (const TCHAR* Language : {TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"), TEXT("ko"), TEXT("pt-BR"), TEXT("ru"),
        TEXT("zh-Hans"), TEXT("zh-Hant")})
    {
        const bool bEnglish = FStringView(Language) == TEXTVIEW("en");
        const auto Fail = [&](const TCHAR* Sheet)
        {
            ++Failed;
            UE_LOG(LogTemp, Error, TEXT("The %s print of %s was not replaced."), Language, Sheet);
        };

        auto* Paper = FindOrCopy(FrontRoomsStationPaperArt::TexturePath(Language, 0), *StockPaper);
        auto* Material = bEnglish ? nullptr : FindOrCopy(FrontRoomsStationPaperArt::MaterialPath(Language), *StockMaterial);
        if (Paper && Print(*Paper, Folder / Language / TEXT("Prop_StationPaper_A.png")) &&
            (bEnglish || (Material && UsesPaper(*Material, *StockPaper, *Paper)))) ++Sheets;
        else Fail(TEXT("the counter's papers"));

        for (const bool bExitLocked : {true, false})
        {
            using namespace FrontRoomsStationPlanArt;
            const auto Path = bEnglish ? EnglishPath(bExitLocked, ELayer::Albedo) : LocalizedPath(Language, bExitLocked, ELayer::Albedo);
            auto* Plan = Cast<UTexture2D>(Path.TryLoad());
            if (Plan && Print(*Plan, Folder / Language / Path.GetAssetName() + TEXT(".png"))) ++Sheets;
            else Fail(*Path.GetAssetName());
        }
    }
    UE_LOG(LogTemp, Display, TEXT("The first room's prints: %d sheets replaced, %d failed."), Sheets, Failed);
    return Failed == 0;
}
#endif
