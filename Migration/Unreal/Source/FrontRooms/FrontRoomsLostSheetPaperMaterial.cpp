#include "FrontRoomsLostSheetPaperMaterial.h"

#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

UMaterialInterface* FrontRoomsLostSheetPaperMaterial::Load()
{
    return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
}

bool FrontRoomsLostSheetPaperMaterial::Bind(UMaterialInstanceDynamic& Sheet, UTexture2D& Albedo, UTexture2D& Glow)
{
    if (!Albedo.SRGB || Glow.SRGB) return false;
    Sheet.SetTextureParameterValue(PrintParameter, &Albedo);
    Sheet.SetTextureParameterValue(GlowParameter, &Glow);
    // Keep the original bottom-up BC1 bytes intact. The baseline stock UE FBX
    // import converts Unity mesh v to 1-v. The real frame test must verify it.
    Sheet.SetScalarParameterValue(FlipVParameter, 1.f);
    return true;
}

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
    template<class T> T* Node(UMaterial& Owner)
    {
        auto* Expression = NewObject<T>(&Owner, NAME_None, RF_Transactional);
        Expression->Material = &Owner;
        Owner.GetExpressionCollection().AddExpression(Expression);
        return Expression;
    }

    void CustomInput(UMaterialExpressionCustom& Owner, FName Name, UMaterialExpression* Expression)
    {
        auto& Input = Owner.Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(0, Expression);
    }
}

bool FrontRoomsLostSheetPaperMaterial::Generate()
{
    auto* Paper = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A.Prop_EvacPlan_A"));
    auto* Ink = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_E.Prop_EvacPlan_E"));
    if (!Paper || !Ink || !Paper->SRGB || Ink->SRGB ||
        MaterialExpressionUtils::GetSamplerTypeForTexture(Paper) != SAMPLERTYPE_Color ||
        MaterialExpressionUtils::GetSamplerTypeForTexture(Ink) != SAMPLERTYPE_LinearColor)
        return false;

    const FString PackageName = FPackageName::ObjectPathToPackageName(FString(Path));
    auto* Package = CreatePackage(*PackageName);
    auto* Material = LoadObject<UMaterial>(nullptr, Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
    const bool bNew = !Material;
    if (bNew)
        Material = NewObject<UMaterial>(Package, TEXT("M_LostEvacuationPaper"), RF_Public | RF_Standalone | RF_Transactional);
    if (!Material) return false;
    Material->PreEditChange(nullptr);
    Material->MaterialDomain = MD_Surface;
    Material->BlendMode = BLEND_Opaque;
    Material->SetShadingModel(MSM_DefaultLit);
    Material->TwoSided = false;
    Material->GetExpressionCollection().Empty();
    auto* Data = Material->GetEditorOnlyData();

    auto* UV = Node<UMaterialExpressionTextureCoordinate>(*Material);
    auto* Flip = Node<UMaterialExpressionScalarParameter>(*Material);
    Flip->ParameterName = FlipVParameter;
    Flip->DefaultValue = 0.f;
    auto* Coordinates = Node<UMaterialExpressionCustom>(*Material);
    Coordinates->OutputType = CMOT_Float2;
    Coordinates->Code = TEXT("return float2(UV.x, lerp(UV.y, 1.0 - UV.y, Flip));");
    CustomInput(*Coordinates, TEXT("UV"), UV);
    CustomInput(*Coordinates, TEXT("Flip"), Flip);
    Coordinates->RebuildOutputs();
    const auto Sample = [&](UTexture2D& Default, FName Name, EMaterialSamplerType Type)
    {
        auto* Expression = Node<UMaterialExpressionTextureSampleParameter2D>(*Material);
        Expression->Texture = &Default;
        Expression->ParameterName = Name;
        Expression->SamplerType = Type;
        Expression->Coordinates.Connect(0, Coordinates);
        return Expression;
    };
    auto* Base = Sample(*Paper, PrintParameter, SAMPLERTYPE_Color);
    auto* Mask = Sample(*Ink, GlowParameter, SAMPLERTYPE_LinearColor);
    auto* Tint = Node<UMaterialExpressionVectorParameter>(*Material);
    Tint->ParameterName = TEXT("FrontRoomsPlacardEmission");
    Tint->DefaultValue = FLinearColor::Black;
    auto* Emission = Node<UMaterialExpressionMultiply>(*Material);
    Emission->A.Connect(0, Tint);
    Emission->B.Connect(0, Mask);
    auto* Roughness = Node<UMaterialExpressionConstant>(*Material);
    Roughness->R = .85f;
    Data->BaseColor.Connect(0, Base);
    Data->Roughness.Connect(0, Roughness);
    Data->EmissiveColor.Connect(0, Emission);
    Material->PostEditChange();
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(Package, Material, *Filename, Args);
}
#endif
