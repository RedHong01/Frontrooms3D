#include "FrontRoomsStructuresHubCommandlet.h"

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresHubMode.h"
#include "FrontRoomsLampLensMaterial.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "FileHelpers.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
    bool Bake(const TCHAR* Name,FLinearColor Source,float Smoothness,float Metallic,bool bUnlit)
    {
        const FString PackageName=FString(TEXT("/Game/FrontRooms/Structures/Hub/Materials/"))+Name;
        const FString ObjectName=PackageName+TEXT(".")+Name;
        if(LoadObject<UMaterial>(nullptr,*ObjectName,nullptr,LOAD_NoWarn|LOAD_Quiet))return true;
        UPackage* Package=CreatePackage(*PackageName);
        auto* Result=NewObject<UMaterial>(Package,FName(Name),RF_Public|RF_Standalone|RF_Transactional);
        const auto Node=[&](float Value,int32 Y)
        {
            auto* Scalar=NewObject<UMaterialExpressionConstant>(Result);
            Scalar->R=Value;
            Scalar->MaterialExpressionEditorX=-260;
            Scalar->MaterialExpressionEditorY=Y;
            Result->GetExpressionCollection().AddExpression(Scalar);
            return Scalar;
        };
        auto* Color=NewObject<UMaterialExpressionConstant3Vector>(Result);
        Color->Constant=FrontRoomsLampLens::LinearPropertyBlockEmission(Source);
        Color->MaterialExpressionEditorX=-260;
        Result->GetExpressionCollection().AddExpression(Color);
        Result->SetShadingModel(bUnlit?MSM_Unlit:MSM_DefaultLit);
        auto* Data=Result->GetEditorOnlyData();
        if(bUnlit)
            Data->EmissiveColor.Connect(0,Color);
        else
        {
            Data->BaseColor.Connect(0,Color);
            Data->Roughness.Connect(0,Node(1.f-Smoothness,180));
            Data->Metallic.Connect(0,Node(Metallic,355));
        }
        FAssetRegistryModule::AssetCreated(Result);
        Result->PostEditChange();
        Result->MarkPackageDirty();
        FSavePackageArgs Save;
        Save.TopLevelFlags=RF_Public|RF_Standalone;
        const FString File=FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
        return UPackage::SavePackage(Package,Result,*File,Save);
    }
}
#endif

UFrontRoomsStructuresHubCommandlet::UFrontRoomsStructuresHubCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UFrontRoomsStructuresHubCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if(!Bake(TEXT("M_HubPlate"),FLinearColor(.32f,.33f,.34f),.4f,.5f,false) ||
        !Bake(TEXT("M_HubRimReady"),FLinearColor(.957f,.875f,.231f)*1.6f,0.f,0.f,true) ||
        !Bake(TEXT("M_HubRimPending"),FLinearColor(.35f,.35f,.35f),0.f,0.f,true) ||
        !Bake(TEXT("M_HubPanel"),FLinearColor(.086f,.082f,.075f),.1f,0.f,false) ||
        !Bake(TEXT("M_HubPost"),FLinearColor(.2f,.2f,.2f),.3f,.6f,false))return 1;

    auto* World=UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if(!World)return 1;
    World->GetWorldSettings()->DefaultGameMode=AFrontRoomsStructuresHubMode::StaticClass();
    if(!UEditorLoadingAndSavingUtils::SaveMap(World,FrontRoomsStructuresGallery::HubPath))return 1;
    UE_LOG(LogTemp,Display,TEXT("Saved the parametric Structures gallery Hub at %s."),FrontRoomsStructuresGallery::HubPath);
    return 0;
#else
    return 1;
#endif
}
