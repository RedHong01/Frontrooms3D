#include "FrontRoomsPoolRouteCommandlet.h"

#include "FrontRoomsPoolRouteMaterials.h"
#include "FrontRoomsPoolRouteWater.h"
#include "FrontRoomsPoolRouteStandIns.h"
#include "FrontRoomsPoolFixtureScene.h"
#include "FrontRoomsPoolNicheThrow.h"
#include "FrontRoomsTitleEffectsMaterial.h"
#include "FrontRoomsTitleLensDrive.h"
#include "FrontRoomsPoolValanceScene.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsPoolRouteWorld.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "String/LexFromString.h"

#if WITH_EDITOR
#include "FrontRoomsPoolRouteNative.h"
#include "FrontRoomsPoolRuntimeLibrary.h"
#include "../../../UnrealCore/FrontRoomsPoolRepair.hpp"

#include "AssetRegistry/AssetRegistryModule.h"
#include "FileHelpers.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "UObject/SavePackage.h"

namespace
{
    bool VerifyNativePlan(const FrontRoomsPoolRoute::FPlan& UnityPlan, const FFrontRoomsPoolRuntimeLibrary& Library,
        int32& RepairCount, FString& Error)
    {
        using namespace frontrooms::migration;
        using namespace frontrooms::migration::pool;
        if (!UnityPlan.SourceCommit.Equals(Library.SourceCommit, ESearchCase::IgnoreCase) ||
            UnityPlan.UnityVersion != Library.UnityVersion)
        {
            Error = FString::Printf(TEXT("Variant %d source %s on Unity %s differs from library source %s on Unity %s."),
                UnityPlan.Variant, *UnityPlan.SourceCommit, *UnityPlan.UnityVersion, *Library.SourceCommit, *Library.UnityVersion);
            return false;
        }

        constexpr auto Side = MapConstants::ChunkCells;
        if (UnityPlan.Origin.X % Side != 0 || UnityPlan.Origin.Y % Side != 0)
        {
            Error = FString::Printf(TEXT("Variant %d origin must be on a chunk boundary."), UnityPlan.Variant);
            return false;
        }
        const GridCoord Origin{UnityPlan.Origin.X / Side, UnityPlan.Origin.Y / Side};
        const auto Recipe = BuildPoolRecipe(UnityPlan.Seed, Origin, Library.RecipeModules,
            PoolRecipeOptions::Variant(UnityPlan.Variant));
        if (!Recipe)
        {
            Error = FString::Printf(TEXT("Native module placement failed for variant %d."), UnityPlan.Variant);
            return false;
        }
        auto Edges = BuildPoolInitialEdges(*Recipe, Library.Modules);
        if (!Edges)
        {
            Error = FString::Printf(TEXT("Native initial topology failed for variant %d."), UnityPlan.Variant);
            return false;
        }
        const auto Repairs = RepairPoolEdges(*Recipe, Library.Modules, *Edges);
        if (!Repairs || Repairs->missing != 0)
        {
            Error = FString::Printf(TEXT("Native repaired topology did not reach every room cell for variant %d."),
                UnityPlan.Variant);
            return false;
        }

        FrontRoomsPoolRoute::FPlan Native;
        const int32 Length = FMath::Max(0, UnityPlan.ApproachRoute.Num() - 1);
        if (!FrontRoomsPoolRoute::BuildNativeInterior(*Recipe, *Edges, Library,
                UnityPlan.Seed, UnityPlan.Variant, Length, Native, Error) ||
            !FrontRoomsPoolRoute::VerifyNativeInterior(UnityPlan, Native, Error))
            return false;

        RepairCount = static_cast<int32>(Repairs->opened.size());
        return true;
    }

    bool VerifyNativePlans(const FString& LibraryPath, const FString& VariantA, const FString& VariantB, FString& Error)
    {
        FFrontRoomsPoolRuntimeLibrary Library;
        FrontRoomsPoolRoute::FPlan A, B;
        if (!FFrontRoomsPoolRuntimeLibrary::Load(LibraryPath, Library, Error) ||
            !FrontRoomsPoolRoute::ParsePlan(VariantA, A, Error) || !FrontRoomsPoolRoute::ParsePlan(VariantB, B, Error))
            return false;
        if (A.Variant != 0 || B.Variant != 1 || A.Seed != B.Seed)
        {
            Error = TEXT("Native validation requires variant A and variant B from the same accepted seed.");
            return false;
        }
        int32 RepairsA = 0, RepairsB = 0;
        if (!VerifyNativePlan(A, Library, RepairsA, Error) || !VerifyNativePlan(B, Library, RepairsB, Error))
            return false;
        UE_LOG(LogTemp, Display, TEXT("Native pool plans matched Unity %s source %s seed %d. A %s (%d repairs), B %s (%d repairs)."),
            *Library.UnityVersion, *Library.SourceCommit, A.Seed, *A.PlanHash, RepairsA, *B.PlanHash, RepairsB);
        return true;
    }

    bool BuildExitWellPalette()
    {
        // FrontRoomsStairwell.Build supplies a base color, smoothness, and one emissive lens.
        struct FFinish
        {
            const TCHAR* Name;
            FLinearColor Base;
            float Smoothness;
            FLinearColor Emission = FLinearColor::Black;
        };
        const FFinish Finishes[] =
        {
            {TEXT("M_ExitWellWall"), FLinearColor(.62f, .61f, .57f), .10f},
            {TEXT("M_ExitWellFloor"), FLinearColor(.40f, .39f, .37f), .15f},
            {TEXT("M_ExitWellCeiling"), FLinearColor(.72f, .71f, .68f), .05f},
            {TEXT("M_ExitWellHousing"), FLinearColor(.55f, .55f, .53f), .30f},
            {TEXT("M_ExitWellLens"), FLinearColor(1.f, .97f, .9f), .10f, FLinearColor(1.f, .93f, .78f) * 1.6f}
        };
        for (const FFinish& Finish : Finishes)
        {
            const FString PackageName = FString(TEXT("/Game/FrontRooms/PoolRoute/Materials/")) + Finish.Name;
            const FString AssetPath = PackageName + TEXT(".") + Finish.Name;
            if (LoadObject<UMaterial>(nullptr, *AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet)) continue;
            UPackage* Package = CreatePackage(*PackageName);
            auto* Material = NewObject<UMaterial>(Package, Finish.Name, RF_Public | RF_Standalone);
            Material->MaterialDomain = MD_Surface;
            Material->SetShadingModel(MSM_DefaultLit);
            auto* Editor = Material->GetEditorOnlyData();
            const auto Vector = [&](const FLinearColor& Color)
            {
                auto* Result = NewObject<UMaterialExpressionConstant3Vector>(Material);
                Result->Material = Material;
                Result->Constant = Color;
                Material->GetExpressionCollection().AddExpression(Result);
                return Result;
            };
            Editor->BaseColor.Connect(0, Vector(Finish.Base));
            auto* Rough = NewObject<UMaterialExpressionConstant>(Material);
            Rough->Material = Material;
            Rough->R = 1.f - Finish.Smoothness;
            Material->GetExpressionCollection().AddExpression(Rough);
            Editor->Roughness.Connect(0, Rough);
            if (Finish.Emission != FLinearColor::Black)
                Editor->EmissiveColor.Connect(0, Vector(Finish.Emission));
            Material->PostEditChange();
            FAssetRegistryModule::AssetCreated(Material);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString File = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            if (!UPackage::SavePackage(Package, Material, *File, Args)) return false;
        }
        return true;
    }
}
#endif

UFrontRoomsPoolRouteCommandlet::UFrontRoomsPoolRouteCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UFrontRoomsPoolRouteCommandlet::Main(const FString& Params)
{
#if !WITH_EDITOR
    return 1;
#else
    if (FParse::Param(*Params, TEXT("ExitPaletteOnly"))) return BuildExitWellPalette() ? 0 : 1;
    if (FParse::Param(*Params, TEXT("NicheThrowOnly"))) return FrontRoomsPoolNicheThrow::Generate() ? 0 : 1;
    if (FParse::Param(*Params, TEXT("PlanarMaterialsOnly")))
        return FrontRoomsPoolRouteWater::GeneratePlanar() ? 0 : 1;
    if (FParse::Param(*Params, TEXT("WaterSurfacesOnly")))
        return FrontRoomsPoolRouteWater::GenerateSurfaces() && FrontRoomsTitleEffectsMaterial::BakeWater() ? 0 : 1;
    if (FParse::Param(*Params, TEXT("WaterAuxMaterialsOnly")))
        return FrontRoomsPoolRouteWater::GenerateAuxiliaryMaterials() ? 0 : 1;
    if (FParse::Param(*Params, TEXT("RouteMaterialsOnly")))
        return FrontRoomsPoolRouteMaterials::Generate() && FrontRoomsPoolRouteWater::Generate() &&
            FrontRoomsPoolRouteStandIns::Generate() && FrontRoomsPoolValanceScene::GenerateMaterials() &&
            FrontRoomsPoolFixtureScene::GenerateMaterials() && FrontRoomsTitleLensDrive::GeneratePoolNiches() &&
            FrontRoomsPoolNicheThrow::Generate() && BuildExitWellPalette() ? 0 : 1;
    FString PathA;
    FString PathB;
    FString Level;
    FParse::Value(*Params, TEXT("VariantA="), PathA);
    FParse::Value(*Params, TEXT("VariantB="), PathB);
    FParse::Value(*Params, TEXT("OutputMap="), Level);
    if (!Level.StartsWith(TEXT("/Game/FrontRooms/PoolRoute/")) ||
        !FPackageName::IsValidLongPackageName(Level) || FPackageName::DoesPackageExist(Level))
    {
        UE_LOG(LogTemp, Error, TEXT("Provide a fresh -OutputMap under /Game/FrontRooms/PoolRoute/."));
        return 1;
    }
    FString RequestedText, CatalogPath, ModuleLibraryPath;
    int32 Requested = 0;
    const bool bNative = FParse::Value(*Params, TEXT("LiveSeed="), RequestedText);
    FParse::Value(*Params, TEXT("ModuleLibrary="), ModuleLibraryPath);
    FParse::Value(*Params, TEXT("MapCatalog="), CatalogPath);
    if (bNative && (RequestedText.IsEmpty() || !LexTryParseString(Requested, *RequestedText) ||
        CatalogPath.IsEmpty() || ModuleLibraryPath.IsEmpty()))
    {
        UE_LOG(LogTemp, Error, TEXT("LiveSeed needs a signed integer, a ModuleLibrary and the Scene 4 MapCatalog."));
        return 1;
    }
    FString VariantA;
    FString VariantB;
    const bool bVerifyFixtures = !PathA.IsEmpty() || !PathB.IsEmpty();
    if ((!bNative || bVerifyFixtures) &&
        (PathA.IsEmpty() || PathB.IsEmpty() || !FFileHelper::LoadFileToString(VariantA, *PathA) ||
        !FFileHelper::LoadFileToString(VariantB, *PathB)))
    {
        UE_LOG(LogTemp, Error, TEXT("Provide both readable Unity plans with -VariantA and -VariantB."));
        return 1;
    }

    FString Error;
    if (!bNative && !ModuleLibraryPath.IsEmpty() && !VerifyNativePlans(ModuleLibraryPath, VariantA, VariantB, Error))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot validate native pool planning: %s"), *Error);
        return 1;
    }
    FString Library, Catalog;
    if (bNative && (!FFileHelper::LoadFileToString(Library, *ModuleLibraryPath) ||
        !FFileHelper::LoadFileToString(Catalog, *CatalogPath)))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot read the native pool module library or map catalog."));
        return 1;
    }

    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsPoolRouteGameMode::StaticClass();
    auto* Route = World->SpawnActor<AFrontRoomsPoolRouteWorld>();
    if (!Route || !(bNative
        ? Route->SetNativeSources(MoveTemp(Library), MoveTemp(Catalog), Requested, Error)
        : Route->SetPlans(MoveTemp(VariantA), MoveTemp(VariantB), Error)))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot create the pool route map: %s"), *Error);
        return 1;
    }
    if (bNative && bVerifyFixtures)
    {
        FrontRoomsPoolRoute::FPlan A, B;
        if (!FrontRoomsPoolRoute::ParsePlan(VariantA, A, Error) ||
            !FrontRoomsPoolRoute::ParsePlan(VariantB, B, Error) || !Route->VerifyNativeFixtures(A, B, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("Native pool differs from the Unity fixtures: %s"), *Error);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("Both native layouts and outside caches match the Unity fixtures at seed %d."), A.Seed);
    }

    if (!FParse::Param(*Params, TEXT("MapOnly")) &&
        (!FrontRoomsPoolRouteMaterials::Generate() || !FrontRoomsPoolRouteWater::Generate() ||
        !FrontRoomsPoolRouteStandIns::Generate() || !FrontRoomsPoolValanceScene::GenerateMaterials() ||
        !FrontRoomsPoolFixtureScene::GenerateMaterials() || !FrontRoomsTitleLensDrive::GeneratePoolNiches() ||
        !FrontRoomsPoolNicheThrow::Generate() || !BuildExitWellPalette())) return 1;
    if (!UEditorLoadingAndSavingUtils::SaveMap(World, Level)) return 1;
    UE_LOG(LogTemp, Display, TEXT("Saved %s Structures pool route at %s."), bNative ? TEXT("live") : TEXT("standalone"), *Level);
    return 0;
#endif
}
