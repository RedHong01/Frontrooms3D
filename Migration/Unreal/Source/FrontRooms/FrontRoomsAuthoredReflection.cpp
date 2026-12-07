#include "FrontRoomsAuthoredReflection.h"

#include "Components/PostProcessComponent.h"
#include "Engine/TextureCube.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsAuthoredReflection
{
    namespace
    {
        constexpr TCHAR MaterialName[]=TEXT("M_AuthoredEnvironmentSpecular");
        constexpr TCHAR Folder[]=TEXT("/Game/FrontRooms/RuntimeMaterials/Reflection/");
        const FName EnvironmentName(TEXT("Environment"));
        const FName GainName(TEXT("EnvironmentLinearGain"));

        FString PackageName() { return FString(Folder)+MaterialName; }
        FString ObjectPath() { return PackageName()+TEXT(".")+MaterialName; }
    }

    UMaterialInstanceDynamic* Bind(UPostProcessComponent& Volume,UTextureCube& Environment,float LinearGain)
    {
        auto* Base=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,*ObjectPath(),nullptr,LOAD_NoWarn|LOAD_Quiet));
        if (!Base) return nullptr;
        auto* Material=UMaterialInstanceDynamic::Create(Base,&Volume);
        auto* Blendable=NewObject<UFrontRoomsAmbientToneBlendable>(&Volume,NAME_None,RF_Transient);
        Blendable->Bind(*Material);
        Update(*Material,Environment,LinearGain);
        Volume.Settings.AddBlendable(Blendable,1.f);
        return Material;
    }

    void Update(UMaterialInstanceDynamic& Material,UTextureCube& Environment,float LinearGain)
    {
        Material.SetTextureParameterValue(EnvironmentName,&Environment);
        Material.SetScalarParameterValue(GainName,FMath::Max(0.f,LinearGain));
    }

#if WITH_EDITOR
    namespace
    {
        const FName GeneratorTag(TEXT("FrontRoomsAuthoredEnvironmentSpecularVersion"));
        constexpr TCHAR Version[]=TEXT("1-urp-opaque-reflection");
        template<class T> T& Node(UMaterial& Material,int32 Y)
        {
            auto* Expression=NewObject<T>(&Material,NAME_None,RF_Transactional);
            Expression->Material=&Material;
            Expression->MaterialExpressionEditorX=-450;
            Expression->MaterialExpressionEditorY=Y;
            Material.GetExpressionCollection().AddExpression(Expression);
            return *Expression;
        }

        void Input(UMaterialExpressionCustom& Graph,FName Name,UMaterialExpression& Expression)
        {
            auto& Item=Graph.Inputs.AddDefaulted_GetRef();
            Item.InputName=Name;
            Item.Input.Connect(0,&Expression);
        }

        void Buffer(UMaterial& Material,UMaterialExpressionCustom& Graph,const TCHAR* Name,ESceneTextureId Type,int32 Y)
        {
            auto& Sample=Node<UMaterialExpressionSceneTexture>(Material,Y);
            Sample.SceneTextureId=Type;
            Input(Graph,FName(Name),Sample);
        }
    }

    bool Generate(UTextureCube& Fallback)
    {
        auto* Material=LoadObject<UMaterial>(nullptr,*ObjectPath(),nullptr,LOAD_NoWarn|LOAD_Quiet);
        auto* Package=Material?Material->GetOutermost():CreatePackage(*PackageName());
        const bool bNew=!Material;
        if (!bNew)
        {
            const FString Existing=Package->GetMetaData().GetValue(Material,GeneratorTag);
            if (Existing.IsEmpty()) return false;
            if (Existing==Version) return true;
        }
        if (bNew) Material=NewObject<UMaterial>(Package,FName(MaterialName),RF_Public|RF_Standalone|RF_Transactional);
        Material->PreEditChange(nullptr);
        Material->MaterialDomain=MD_PostProcess;
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendableLocation=BL_SceneColorBeforeDOF;
        Material->BlendablePriority=2;
        Material->GetExpressionCollection().Empty();

        auto& Graph=Node<UMaterialExpressionCustom>(*Material,0);
        Graph.Description=TEXT("Authored Unity opaque environment specular");
        Graph.OutputType=CMOT_Float3;
        Graph.Code=TEXT(R"FR(
float3 n = Normal.xyz;
float n2 = dot(n,n);
if (Model.r < 0.5 || FirstPerson.r > 0.5 || n2 < 1e-6 || Gain <= 0.0) return Scene.rgb;
n *= rsqrt(n2);
float3 eye = IsOrthoProjection(ResolvedView) ? -ResolvedView.ViewForward.xyz :
    normalize(LWCToFloat(CameraCm) - LWCToFloat(WorldCm));
float3 r = reflect(-eye,n);
float pr = saturate(Roughness.r);
float sourceMip = pr * (1.7 - 0.7 * pr) * 6.0;
float3 radiance = TextureCubeSampleLevel(Environment,EnvironmentSampler,r,sourceMip).rgb;
float reflectivity = 0.04 + 0.96 * saturate(Metal.r);
float grazing = saturate(1.0 - pr + reflectivity);
float f = 1.0 - saturate(dot(n,eye));
f *= f;
f *= f;
float rough = max(pr*pr,0.0078125);
float3 response = lerp(F0.rgb,grazing.xxx,f) / (1.0 + rough*rough);
return Scene.rgb + radiance * response * Gain * saturate(AO.r);
)FR");
        Buffer(*Material,Graph,TEXT("Scene"),PPI_PostProcessInput0,-520);
        Buffer(*Material,Graph,TEXT("Normal"),PPI_WorldNormal,-410);
        Buffer(*Material,Graph,TEXT("F0"),PPI_SpecularColor,-300);
        Buffer(*Material,Graph,TEXT("Roughness"),PPI_Roughness,-190);
        Buffer(*Material,Graph,TEXT("Metal"),PPI_Metallic,-135);
        Buffer(*Material,Graph,TEXT("AO"),PPI_MaterialAO,-80);
        Buffer(*Material,Graph,TEXT("Model"),PPI_ShadingModelID,30);
        Buffer(*Material,Graph,TEXT("FirstPerson"),PPI_IsFirstPerson,140);
        Input(Graph,TEXT("WorldCm"),Node<UMaterialExpressionWorldPosition>(*Material,250));
        Input(Graph,TEXT("CameraCm"),Node<UMaterialExpressionCameraPositionWS>(*Material,360));
        auto& Cube=Node<UMaterialExpressionTextureObjectParameter>(*Material,470);
        Cube.ParameterName=EnvironmentName;
        Cube.Texture=&Fallback;
        Cube.SamplerType=SAMPLERTYPE_LinearColor;
        Input(Graph,TEXT("Environment"),Cube);
        auto& Gain=Node<UMaterialExpressionScalarParameter>(*Material,580);
        Gain.ParameterName=GainName;
        Gain.DefaultValue=0.f;
        Input(Graph,TEXT("Gain"),Gain);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0,&Graph);
        Material->PostEditChange();
        Package->GetMetaData().SetValue(Material,GeneratorTag,Version);
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        return UPackage::SavePackage(Package,Material,
            *FPackageName::LongPackageNameToFilename(PackageName(),FPackageName::GetAssetPackageExtension()),Args);
    }
#endif
}
