#include "FrontRoomsStructuresSP3Materials.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "FrontRoomsLampLensMaterial.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

bool FrontRoomsStructuresSP3Materials::BakeEasternWitness()
{
    const FString Path=FPackageName::ObjectPathToPackageName(FString(WitnessMaterial));
    UPackage* Package=CreatePackage(*Path);
    auto* Material=LoadObject<UMaterial>(nullptr,WitnessMaterial,nullptr,LOAD_Quiet|LOAD_NoWarn);
    const bool bNew=Material==nullptr;
    if (bNew)
        Material=NewObject<UMaterial>(Package,TEXT("M_SP3RelayWitness"),RF_Public|RF_Standalone|RF_Transactional);
    if (!Material) return false;

    Material->PreEditChange(nullptr);
    Material->MaterialDomain=MD_Surface;
    Material->BlendMode=BLEND_Opaque;
    Material->SetShadingModel(MSM_DefaultLit);
    Material->TwoSided=false;
    Material->GetExpressionCollection().Empty();

    auto* Color=NewObject<UMaterialExpressionConstant3Vector>(Material);
    Color->Material=Material;
    Color->Constant=FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.05f,.05f,.06f));
    Material->GetExpressionCollection().AddExpression(Color);

    auto* Roughness=NewObject<UMaterialExpressionConstant>(Material);
    Roughness->Material=Material;
    Roughness->R=.8f; // Original Lit smoothness .2, default dielectric metallic zero.
    Material->GetExpressionCollection().AddExpression(Roughness);

    auto& Data=*Material->GetEditorOnlyData();
    Data.BaseColor.Connect(0,Color);
    Data.Roughness.Connect(0,Roughness);
    Material->PostEditChange();
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();

    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    return UPackage::SavePackage(Package,Material,
        *FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension()),Args);
}
#endif
