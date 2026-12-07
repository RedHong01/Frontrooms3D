#include "FrontRoomsStructuresSP5Commandlet.h"

#if WITH_EDITOR
#include "FrontRoomsStructuresSP5Mode.h"
#include "../../../UnrealCore/FrontRoomsSP5TodayArt.hpp"
#include "../../../UnrealCore/FrontRoomsSP5TodayWire.hpp"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/SavePackage.h"

namespace
{
    bool SaveAsset(UObject& Asset)
    {
        auto* Package = Asset.GetOutermost();
        FAssetRegistryModule::AssetCreated(&Asset);
        Package->MarkPackageDirty();
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Save;
        Save.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, &Asset, *File, Save);
    }

    bool BakeSourceMaterial(const TCHAR* Name, const FLinearColor& Colour, bool bGlow, float LitRoughness = .75f)
    {
        const FString PackageName = FString(FrontRoomsStructuresSP5::MaterialFolder) + Name;
        const FString Asset = PackageName + TEXT(".") + Name;
        if (LoadObject<UMaterial>(nullptr, *Asset, nullptr, LOAD_Quiet | LOAD_NoWarn)) return true;
        UPackage* Package = CreatePackage(*PackageName);
        auto* Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone);
        Material->SetShadingModel(bGlow ? MSM_Unlit : MSM_DefaultLit);
        auto* RGB = NewObject<UMaterialExpressionConstant3Vector>(Material);
        RGB->Material = Material;
        RGB->Constant = Colour;
        Material->GetExpressionCollection().AddExpression(RGB);
        auto& Graph = *Material->GetEditorOnlyData();
        if (bGlow) Graph.EmissiveColor.Connect(0, RGB);
        else
        {
            auto* Roughness = NewObject<UMaterialExpressionConstant>(Material);
            Roughness->Material = Material;
            Roughness->R = LitRoughness;
            Material->GetExpressionCollection().AddExpression(Roughness);
            Graph.BaseColor.Connect(0, RGB);
            Graph.Roughness.Connect(0, Roughness);
            Graph.Metallic.UseConstant = true;
            Graph.Metallic.Constant = 0.f;
        }
        Material->PostEditChange();
        return SaveAsset(*Material);
    }

    bool BakeTodayClosetWedge()
    {
        return BakeSourceMaterial(TEXT("M_SP5ClosetTodayWedge"), FLinearColor(.15f, .15f, .15f), false, .70f);
    }

    bool BakeTodayChainLink()
    {
        namespace Wire = frontrooms::migration::sp5_today_wire;
        const FString Folder(FrontRoomsStructuresSP5::MaterialFolder);
        const FString TexPath = Folder + TEXT("T_SP5TodayChainLink");
        const FString MatPath = Folder + TEXT("M_SP5TodayChainLink");
        auto* Texture = LoadObject<UTexture2D>(nullptr, *(TexPath + TEXT(".T_SP5TodayChainLink")), nullptr, LOAD_Quiet | LOAD_NoWarn);
        if (!Texture)
        {
            UPackage* Package = CreatePackage(*TexPath);
            Texture = NewObject<UTexture2D>(Package, TEXT("T_SP5TodayChainLink"), RF_Public | RF_Standalone);
            Texture->Source.Init(Wire::Size, Wire::Size, 1, Wire::Mips, TSF_BGRA8);
            Wire::ForEachMip([&](int32 Mip, int32 Dim, const Wire::Bytes& Alpha)
            {
                auto* Pixels = reinterpret_cast<FColor*>(Texture->Source.LockMip(Mip));
                // Our mesh carries the original numeric Unity UVs, so v=0 still addresses source row 0.
                for (int32 Index = 0; Index < Dim * Dim; ++Index)
                    Pixels[Index] = FColor(Wire::R, Wire::G, Wire::B, Alpha[Index]);
                Texture->Source.UnlockMip(Mip);
            });
            Texture->SRGB = true;
            Texture->CompressionNone = true;
            Texture->CompressionNoAlpha = false;
            Texture->MipGenSettings = TMGS_LeaveExistingMips;
            Texture->AddressX = TA_Wrap;
            Texture->AddressY = TA_Wrap;
            Texture->Filter = TF_Default;
            Texture->NeverStream = true;
            Texture->PostEditChange();
            if (!SaveAsset(*Texture)) return false;
        }

        if (LoadObject<UMaterial>(nullptr, *(MatPath + TEXT(".M_SP5TodayChainLink")), nullptr, LOAD_Quiet | LOAD_NoWarn)) return true;
        UPackage* Package = CreatePackage(*MatPath);
        auto* Material = NewObject<UMaterial>(Package, TEXT("M_SP5TodayChainLink"), RF_Public | RF_Standalone);
        Material->SetShadingModel(MSM_DefaultLit);
        Material->BlendMode = BLEND_Masked;
        Material->OpacityMaskClipValue = Wire::Cutoff;
        Material->TwoSided = false;
        auto* UV = NewObject<UMaterialExpressionTextureCoordinate>(Material);
        UV->Material = Material;
        UV->UTiling = Wire::Repeats;
        UV->VTiling = Wire::Repeats;
        Material->GetExpressionCollection().AddExpression(UV);
        auto* Sample = NewObject<UMaterialExpressionTextureSample>(Material);
        Sample->Material = Material;
        Sample->Texture = Texture;
        Sample->SamplerType = SAMPLERTYPE_Color;
        Sample->Coordinates.Connect(0, UV);
        Material->GetExpressionCollection().AddExpression(Sample);
        auto& Graph = *Material->GetEditorOnlyData();
        Graph.BaseColor.Connect(0, Sample);
        Graph.OpacityMask.Connect(4, Sample);
        Graph.Roughness.UseConstant = true;
        Graph.Roughness.Constant = .55f;
        Graph.Metallic.UseConstant = true;
        Graph.Metallic.Constant = .2f;
        Material->PostEditChange();
        return SaveAsset(*Material);
    }

    bool BakeTodayDryMaterials()
    {
        return BakeTodayClosetWedge() &&
            BakeSourceMaterial(TEXT("M_SP5TodayDumpster"), FLinearColor(.15f, .3f, .2f), false, .70f) &&
            BakeSourceMaterial(TEXT("M_SP5TodayRubber"), FLinearColor(.08f, .08f, .08f), false, .70f) &&
            BakeSourceMaterial(TEXT("M_SP5TodayCctv"), FLinearColor(.7f, .68f, .6f), false, .70f) &&
            BakeTodayChainLink();
    }

    template<class AssetCatalog, class SurfaceCatalog>
    bool ValidateCatalog(const AssetCatalog& Assets, const SurfaceCatalog& Surfaces)
    {
        bool bComplete = true;
        for (const auto& Entry : Assets)
            if (!LoadObject<UStaticMesh>(nullptr, UTF8_TO_TCHAR(Entry.objectPath)))
            {
                UE_LOG(LogTemp, Error, TEXT("SP5 unresolved imported kit %hs -> %hs"), Entry.unityName, Entry.objectPath);
                bComplete = false;
            }
        for (const auto& Entry : Surfaces)
            if (!LoadObject<UMaterialInterface>(nullptr, UTF8_TO_TCHAR(Entry.objectPath)))
            {
                UE_LOG(LogTemp, Error, TEXT("SP5 unresolved surface %hs -> %hs"), Entry.unityName, Entry.objectPath);
                bComplete = false;
            }
        return bComplete;
    }
}
#endif

UFrontRoomsStructuresSP5Commandlet::UFrontRoomsStructuresSP5Commandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UFrontRoomsStructuresSP5Commandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (FParse::Param(*Params, TEXT("ClosetTodayMaterialOnly")))
        return BakeTodayClosetWedge() ? 0 : 1;
    if (FParse::Param(*Params, TEXT("DryTodayMaterialsOnly")))
        return BakeTodayDryMaterials() ? 0 : 1;
    FString Level(FrontRoomsStructuresSP5::MapPackage);
    FParse::Value(*Params, TEXT("Level="), Level);
    if (!FPackageName::IsValidLongPackageName(Level) ||
        !Level.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/Structures_SP5")))
    {
        UE_LOG(LogTemp, Error, TEXT("SP5 needs its own named gallery map under /Game/FrontRooms/UnityMapped."));
        return 1;
    }
    namespace Art = frontrooms::migration::sp5_art;
    namespace Today = frontrooms::migration::sp5_today;
    if (!BakeSourceMaterial(TEXT("M_SP5Concrete"), FLinearColor(.52f, .52f, .50f), false) ||
        !BakeSourceMaterial(TEXT("M_SP5GoalLite"), FLinearColor(3.2f, 2.95f, 2.5f), true) ||
        !BakeTodayDryMaterials() || !ValidateCatalog(Art::Assets, Art::Surfaces) ||
        !ValidateCatalog(Today::Assets, Today::Surfaces))
        return 1;
    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsStructuresSP5Mode::StaticClass();
    if (!UEditorLoadingAndSavingUtils::SaveMap(World, Level)) return 1;
    UE_LOG(LogTemp, Display, TEXT("SP5 saved the opt-in authored dry Run B at %s"), *Level);
    return 0;
#else
    return 1;
#endif
}