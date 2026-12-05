#include "FrontRoomsDoorLeakMaterial.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

bool FrontRoomsDoorLeakMaterial::Generate()
{
    const FString PackageName = FPackageName::ObjectPathToPackageName(FString(ObjectPath));
    UPackage* Package = CreatePackage(*PackageName);
    auto* Material = LoadObject<UMaterial>(nullptr, ObjectPath, nullptr, LOAD_NoWarn);
    const bool bNew = !Material;
    if (bNew)
        Material = NewObject<UMaterial>(Package, FName(TEXT("M_Door_LeakCard")), RF_Public | RF_Standalone | RF_Transactional);
    if (!Material) return false;

    Material->PreEditChange(nullptr);
    Material->MaterialDomain = MD_Surface;
    Material->BlendMode = BLEND_Opaque;
    Material->SetShadingModel(MSM_Unlit);
    Material->TwoSided = false;
    Material->GetExpressionCollection().Empty();

    // FrontRoomsDoorBreakVisual supplies the far lamp's linear HDR color at runtime.
    auto* Color = NewObject<UMaterialExpressionVectorParameter>(Material, NAME_None, RF_Transactional);
    Color->Material = Material;
    Color->ParameterName = FName(ColorParameter);
    Color->DefaultValue = FLinearColor::Transparent;
    Color->MaterialExpressionEditorX = -300;
    Material->GetExpressionCollection().AddExpression(Color);
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Color);

    Material->PostEditChange();
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();

    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, Material, *Filename, Args);
}
#endif
