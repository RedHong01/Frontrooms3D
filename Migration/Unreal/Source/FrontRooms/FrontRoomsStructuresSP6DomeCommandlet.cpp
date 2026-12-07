#include "FrontRoomsStructuresSP6DomeCommandlet.h"

#if WITH_EDITOR
#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresSP6Approach.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/SavePackage.h"

namespace
{
    bool BakeRelayStandIn()
    {
        const TCHAR* Name=TEXT("M_SP6RelayStandIn");
        const FString PackagePath=FString(TEXT("/Game/FrontRooms/UnityImported/Structures/SP6/"))+Name;
        const FString AssetPath=PackagePath+TEXT(".")+Name;
        if (LoadObject<UMaterial>(nullptr,*AssetPath,nullptr,LOAD_Quiet|LOAD_NoWarn)) return true;
        auto* Package=CreatePackage(*PackagePath);
        auto* Material=NewObject<UMaterial>(Package,FName(Name),RF_Public|RF_Standalone);
        Material->SetShadingModel(MSM_DefaultLit);
        auto* Color=NewObject<UMaterialExpressionConstant3Vector>(Material);
        Color->Material=Material;
        Color->Constant=FLinearColor(.05f,.05f,.06f);
        Material->GetExpressionCollection().AddExpression(Color);
        auto& Graph=*Material->GetEditorOnlyData();
        Graph.BaseColor.Connect(0,Color);
        Graph.Roughness.UseConstant=true;
        Graph.Roughness.Constant=.8f;
        Graph.Metallic.UseConstant=true;
        Graph.Metallic.Constant=0.f;
        Material->PostEditChange();
        FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        FSavePackageArgs Save;
        Save.TopLevelFlags=RF_Public|RF_Standalone;
        const FString Filename=FPackageName::LongPackageNameToFilename(PackagePath,FPackageName::GetAssetPackageExtension());
        return UPackage::SavePackage(Package,Material,*Filename,Save);
    }
}
#endif

UFrontRoomsStructuresSP6DomeCommandlet::UFrontRoomsStructuresSP6DomeCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UFrontRoomsStructuresSP6DomeCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    const bool bApproach=FParse::Param(*Params,TEXT("Approach"));
    FString Map=bApproach ? FrontRoomsStructuresSP6Approach::MapPackage : FrontRoomsStructuresSP6::MapPackage;
    FParse::Value(*Params,TEXT("Level="),Map);
    if (!FPackageName::IsValidLongPackageName(Map)) return 1;
    if (bApproach)
    {
        if (Map!=FrontRoomsStructuresSP6Approach::MapPackage || !FrontRoomsStructuresSP6Approach::ValidateSourceMaterials()) return 1;
    }
    else if (!Map.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/Structures_SP6_Dome"))) return 1;
    if (!BakeRelayStandIn()) return 1;
    auto* World=UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode=AFrontRoomsStructuresSP6DomeMode::StaticClass();
    return UEditorLoadingAndSavingUtils::SaveMap(World,Map)?0:1;
#else
    return 1;
#endif
}