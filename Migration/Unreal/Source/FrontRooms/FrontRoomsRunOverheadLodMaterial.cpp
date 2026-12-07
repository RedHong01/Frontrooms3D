#include "FrontRoomsRunOverheadLodMaterial.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Misc/App.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunOverheadLod
{
    namespace
    {
        FSoftObjectPath FadePath(const UMaterialInterface& Stock)
        {
            const FString Name = Stock.GetName()+TEXT("_RunOverheadFade");
            return FSoftObjectPath(TEXT("/Game/FrontRooms/RuntimeMaterials/Run/")+Name+TEXT(".")+Name);
        }
    }

    UStaticMesh* LoadTier(const TCHAR* Kit,int32 Tier)
    {
        const FString Name = FString::Printf(TEXT("%s_%s_LOD%d"),Kit,Kit,Tier);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),Kit,*Name,*Name);
        return LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn);
    }

    UMaterialInterface* ResolveStock(const FStaticMaterial& Slot,UMaterialInterface* JunctionIvory)
    {
        if (JunctionIvory)
        {
            const FName Nylon(TEXT("Prop_NylonIvory"));
            const auto* Bound = Slot.MaterialInterface.Get();
            if (Slot.MaterialSlotName == Nylon || (Bound && Bound->GetFName()==TEXT("M_Prop_PlasticPutty")))
                return JunctionIvory;
#if WITH_EDITORONLY_DATA
            if (Slot.ImportedMaterialSlotName == Nylon) return JunctionIvory;
#endif
        }
        return Slot.MaterialInterface.Get();
    }

    UMaterialInterface* LoadFade(const UMaterialInterface& Stock)
    {
        const FSoftObjectPath Path = FadePath(Stock);
        if (!FPackageName::DoesPackageExist(Path.GetLongPackageName())) return nullptr;
        return Cast<UMaterialInterface>(Path.TryLoad());
    }

#if WITH_EDITOR
    namespace
    {
        const FName FingerprintTag(TEXT("FrontRooms.RunOverheadLodFade"));
        constexpr TCHAR NoiseAsset[] =
            TEXT("/Engine/EngineMaterials/FastBlueNoise_scalar_128x128x8.FastBlueNoise_scalar_128x128x8");

        template<class T>
        T* Expr(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        void Input(UMaterialExpressionCustom& Custom,const TCHAR* Name,UMaterialExpression& Expression)
        {
            auto& Port = Custom.Inputs.AddDefaulted_GetRef();
            Port.InputName = FName(Name);
            Port.Input.Connect(0,&Expression);
        }

        void InstanceInput(UMaterial& Material,UMaterialExpressionCustom& Custom,const TCHAR* Name,
            uint32 Index,float Default)
        {
            auto* Stream = Expr<UMaterialExpressionPerInstanceCustomData>(Material);
            Stream->DataIndex = Index;
            Stream->ConstDefaultValue = Default;
            auto* Varying = Expr<UMaterialExpressionVertexInterpolator>(Material);
            Varying->Input.Connect(0,Stream);
            Input(Custom,Name,*Varying);
        }

        bool Save(UMaterial& Stock,UTexture2D& Noise)
        {
            const auto Blend = Stock.GetBlendMode();
            if (Stock.MaterialDomain != MD_Surface || (Blend != BLEND_Opaque && Blend != BLEND_Masked)) return false;
            const FSoftObjectPath Path = FadePath(Stock);
            const FString PackageName = Path.GetLongPackageName();
            const FString Fingerprint = TEXT("signed-by-instance-v1/")+Stock.GetLightingGuid().ToString();
            auto* Package = CreatePackage(*PackageName);
            if (!Package) return false;
            auto* Existing = FPackageName::DoesPackageExist(PackageName) ? Cast<UMaterial>(Path.TryLoad()) : nullptr;
            if (Existing && Fingerprint == Package->GetMetaData().GetValue(Existing,FingerprintTag) && !Package->IsDirty())
                return true;
            if (Existing)
            {
                Existing->ClearFlags(RF_Public | RF_Standalone);
                const FName Retired = MakeUniqueObjectName(GetTransientPackage(),UMaterial::StaticClass(),Existing->GetFName());
                if (!Existing->Rename(*Retired.ToString(),GetTransientPackage(),REN_DontCreateRedirectors | REN_NonTransactional))
                    return false;
            }

            auto* Fade = DuplicateObject<UMaterial>(&Stock,Package,FName(*Path.GetAssetName()));
            if (!Fade) return false;
            Fade->SetFlags(RF_Public | RF_Standalone);
            Fade->PreEditChange(nullptr);
            Fade->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes,true);

            auto* Mask = Expr<UMaterialExpressionCustom>(*Fade);
            Mask->Description = TEXT("Complementary instance LOD coverage");
            Mask->OutputType = CMOT_Float1;
            Mask->Code = TEXT(R"(
uint2 Pixel = uint2(Parameters.SvPosition.xy) & 127u;
float Noise = RunLodNoise.Load(int3(Pixel, 0)).r;
float Cut = saturate(Progress);
float Below = Cut <= 0.0 ? 0.0 : Cut >= 1.0 ? 1.0 : 1.0 - step(Cut, Noise);
return StockOpacity * (TakeBelow > 0.5 ? Below : 1.0 - Below);
)");
            auto* Texture = Expr<UMaterialExpressionTextureObject>(*Fade);
            Texture->Texture = &Noise;
            Texture->AutoSetSampleType();
            Input(*Mask,TEXT("RunLodNoise"),*Texture);
            InstanceInput(*Fade,*Mask,TEXT("Progress"),0,0.f);
            InstanceInput(*Fade,*Mask,TEXT("TakeBelow"),1,0.f);

            auto& Original = Fade->GetEditorOnlyData()->OpacityMask;
            auto& Backing = Mask->Inputs.AddDefaulted_GetRef();
            Backing.InputName = TEXT("StockOpacity");
            if (Blend == BLEND_Masked && Original.IsConnected()) Backing.Input = Original;
            else
            {
                auto* Value = Expr<UMaterialExpressionConstant>(*Fade);
                Value->R = Blend == BLEND_Masked && Original.UseConstant ? Original.Constant : 1.f;
                Backing.Input.Connect(0,Value);
            }
            Original.Connect(0,Mask);
            Fade->BlendMode = BLEND_Masked;
            if (Blend == BLEND_Opaque || Fade->OpacityMaskClipValue <= 0.f) Fade->OpacityMaskClipValue = .3333f;
            Fade->PostEditChange();
            if (FApp::CanEverRender())
            {
                Fade->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
                if (auto* Resource = Fade->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Run overhead LOD %s: %s"),
                            *Stock.GetName(),*FString::Join(Resource->GetCompileErrors(),TEXT(" | ")));
                        return false;
                    }
                }
            }

            FAssetRegistryModule::AssetCreated(Fade);
            Package->GetMetaData().SetValue(Fade,FingerprintTag,*Fingerprint);
            Package->MarkPackageDirty();
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package,Fade,*Filename,Args);
        }
    }

    bool BakeFadeMaterials(TConstArrayView<UMaterialInterface*> Surfaces)
    {
        auto* Noise = LoadObject<UTexture2D>(nullptr,NoiseAsset);
        if (!Noise || Surfaces.IsEmpty()) return false;
        for (auto* Surface : Surfaces)
        {
            auto* Stock = Cast<UMaterial>(Surface);
            if (!Stock || !Save(*Stock,*Noise)) return false;
        }
        UE_LOG(LogTemp, Display, TEXT("Run overhead LOD mask profiles: %d"),Surfaces.Num());
        return true;
    }
#endif
}
