#include "FrontRoomsOfficeKitLod.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"

namespace
{
    using namespace FrontRoomsOfficeKitLod;
    const FName FingerprintTag(TEXT("FrontRooms.OfficeLodFade"));
    constexpr TCHAR ImportedKits[] = TEXT("/Game/FrontRooms/UnityImported/Props/");
    constexpr TCHAR EngineNoise[] =
        TEXT("/Engine/EngineMaterials/FastBlueNoise_scalar_128x128x8.FastBlueNoise_scalar_128x128x8");

    template<class T>
    T* Node(UMaterial& Material)
    {
        auto* Node = NewObject<T>(&Material);
        Node->Material = &Material;
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }

    void Input(UMaterialExpressionCustom& Graph, const TCHAR* Name, UMaterialExpression& Expression)
    {
        auto& Pin = Graph.Inputs.AddDefaulted_GetRef();
        Pin.InputName = FName(Name);
        Pin.Input.Connect(0, &Expression);
    }

    bool SaveFade(UMaterial& Source, UTexture2D& Noise)
    {
        const EBlendMode Blend = Source.GetBlendMode();
        const bool bTranslucent = IsTranslucentBlendMode(Blend);
        if (Source.MaterialDomain != MD_Surface || (Blend != BLEND_Opaque && Blend != BLEND_Masked && !bTranslucent))
            return true;
        const FSoftObjectPath Path = FadeMaterialPath(Source);
        const FString PackageName = Path.GetLongPackageName();
        auto* Package = CreatePackage(*PackageName);
        auto* Existing = FPackageName::DoesPackageExist(PackageName) ? Cast<UMaterial>(Path.TryLoad()) : nullptr;
        const FString Fingerprint = FString(bTranslucent ? TEXT("OfficeFadeBlueNoiseTranslucent/2/") : TEXT("OfficeFadeBlueNoise/1/")) +
            Source.GetLightingGuid().ToString();
        if (Existing && Fingerprint == Package->GetMetaData().GetValue(Existing, FingerprintTag)) return true;
        if (Existing)
        {
            Existing->ClearFlags(RF_Public | RF_Standalone);
            const FName Retired = MakeUniqueObjectName(GetTransientPackage(), UMaterial::StaticClass(), Existing->GetFName());
            if (!Existing->Rename(*Retired.ToString(), GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional))
                return false;
        }

        const FName Name(*Path.GetAssetName());
        auto* Material = DuplicateObject<UMaterial>(&Source, Package, Name);
        if (!Material) return false;
        Material->SetFlags(RF_Public | RF_Standalone);
        Material->PreEditChange(nullptr);

        auto* Cutout = Node<UMaterialExpressionCustom>(*Material);
        Cutout->Description = TEXT("Office signed LOD coverage");
        Cutout->OutputType = CMOT_Float1;
        // Same signed complement as URP LODFadeCrossFade. Use Unreal's installed fixed scalar blue-noise layer.
        Cutout->Code = bTranslucent ? TEXT(R"(
uint2 pixel = uint2(Parameters.SvPosition.xy) & 127u;
float noise = OfficeLodNoiseTex.Load(int3(pixel, 0)).r;
float threshold = saturate(Progress);
float keep = Incoming > .5 ? 1.0 - step(threshold, noise) : step(threshold, noise);
keep = threshold <= 0.0 ? (Incoming > .5 ? 0.0 : 1.0) :
    threshold >= 1.0 ? (Incoming > .5 ? 1.0 : 0.0) : keep;
clip(keep - 0.5);
return SourceMask;
)") : TEXT(R"(
uint2 pixel = uint2(Parameters.SvPosition.xy) & 127u;
float noise = BlueNoise.Load(int3(pixel, 0)).r;
float threshold = saturate(Progress);
float keep = Incoming > .5 ? 1.0 - step(threshold, noise) : step(threshold, noise);
return threshold <= 0.0 ? (Incoming > .5 ? 0.0 : SourceMask)
    : threshold >= 1.0 ? (Incoming > .5 ? SourceMask : 0.0) : SourceMask * keep;
)");
        auto* Texture = Node<UMaterialExpressionTextureObject>(*Material);
        Texture->Texture = &Noise;
        Texture->AutoSetSampleType();
        // The translucent BasePass defines BlueNoise as a member of its uniform buffer.
        Input(*Cutout, bTranslucent ? TEXT("OfficeLodNoiseTex") : TEXT("BlueNoise"), *Texture);
        const auto Parameter = [&](FName Field, const TCHAR* Pin, float Default)
        {
            auto* Expression = Node<UMaterialExpressionScalarParameter>(*Material);
            Expression->ParameterName = Field;
            Expression->DefaultValue = Default;
            Input(*Cutout, Pin, *Expression);
        };
        Parameter(FadeProgress, TEXT("Progress"), 0.f);
        Parameter(FadeIncoming, TEXT("Incoming"), 0.f);

        auto* Data = Material->GetEditorOnlyData();
        auto& Opacity = bTranslucent ? Data->Opacity : Data->OpacityMask;
        auto& Original = Cutout->Inputs.AddDefaulted_GetRef();
        Original.InputName = TEXT("SourceMask");
        if ((Blend == BLEND_Masked || bTranslucent) && Opacity.IsConnected()) Original.Input = Opacity;
        else
        {
            auto* Full = Node<UMaterialExpressionScalarParameter>(*Material);
            Full->ParameterName = TEXT("OfficeKitLodFullCoverage");
            Full->DefaultValue = bTranslucent && Opacity.UseConstant ? Opacity.Constant : 1.f;
            Original.Input.Connect(0, Full);
        }
        if (!bTranslucent)
        {
            Material->BlendMode = BLEND_Masked;
            if (Blend == BLEND_Opaque || Material->OpacityMaskClipValue <= 0.f) Material->OpacityMaskClipValue = .3333f;
        }
        Opacity.Connect(0, Cutout);
        Material->PostEditChange();
        if (bTranslucent && FApp::CanEverRender())
        {
            Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        }
        if (FApp::CanEverRender())
            if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
            {
                Resource->FinishCompilation();
                if (!Resource->GetCompileErrors().IsEmpty())
                {
                    UE_LOG(LogTemp, Error, TEXT("Office LOD material %s: %s"),
                        *Source.GetName(), *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                    return false;
                }
            }

        FAssetRegistryModule::AssetCreated(Material);
        Package->GetMetaData().SetValue(Material, FingerprintTag, *Fingerprint);
        Package->MarkPackageDirty();
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Material, *Filename, Args);
    }

    bool BakeSurfaces(const TSet<UMaterial*>& Surfaces)
    {
        if (Surfaces.IsEmpty()) return false;
        auto* Noise = LoadObject<UTexture2D>(nullptr, EngineNoise);
        if (!Noise) return false;
        bool bValid = true;
        for (auto* Surface : Surfaces) bValid &= SaveFade(*Surface, *Noise);
        return bValid;
    }
}

bool FrontRoomsOfficeKitLod::BakeMaterialsFor(TConstArrayView<UStaticMesh*> Meshes)
{
    TSet<UMaterial*> Surfaces;
    for (const auto* Mesh : Meshes)
    {
        if (!Mesh) return false;
        for (const auto& Slot : Mesh->GetStaticMaterials())
        {
            auto* Surface = Cast<UMaterial>(Slot.MaterialInterface.Get());
            if (!Surface) return false;
            Surfaces.Add(Surface);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("Run service LOD masks: %d mesh tiers, %d source surfaces"), Meshes.Num(), Surfaces.Num());
    return BakeSurfaces(Surfaces);
}

bool FrontRoomsOfficeKitLod::BakeMaterialInterfaces(TConstArrayView<UMaterialInterface*> Materials)
{
    TSet<UMaterial*> Surfaces;
    for (auto* Surface : Materials)
    {
        auto* Base = Surface ? Surface->GetMaterial() : nullptr;
        if (!Base || Base->MaterialDomain != MD_Surface)
        {
            UE_LOG(LogTemp, Error, TEXT("Door leaf LOD bake has unsupported base %s."), *GetNameSafe(Surface));
            return false;
        }
        const EBlendMode Blend = Base->GetBlendMode();
        if (Blend != BLEND_Opaque && Blend != BLEND_Masked && !IsTranslucentBlendMode(Blend))
        {
            UE_LOG(LogTemp, Error, TEXT("Door leaf LOD bake has unsupported blend for %s."), *Base->GetName());
            return false;
        }
        Surfaces.Add(Base);
    }
    return BakeSurfaces(Surfaces);
}

TOptional<bool> FrontRoomsOfficeKitLod::BakeAvailableMaterials()
{
    const FString Directory = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Office");
    TArray<FString> Sidecars;
    IFileManager::Get().FindFiles(Sidecars, *(Directory / TEXT("Kit_*.json")), true, false);
    Sidecars.Sort();
    TSet<UMaterial*> Surfaces;
    int32 Groups = 0;
    for (const auto& Sidecar : Sidecars)
    {
        const FString Kit = FPaths::GetBaseFilename(Sidecar);
        const FString PackageFolder = FString(ImportedKits) / Kit;
        const FString DiskFolder = FPackageName::LongPackageNameToFilename(PackageFolder);
        TArray<FString> BasePackages;
        IFileManager::Get().FindFiles(BasePackages, *(DiskFolder / TEXT("*_LOD0.uasset")), true, false);
        if (BasePackages.Num() != 1) continue;
        const FString BaseName = FPaths::GetBaseFilename(BasePackages[0]);
        auto* Base = LoadObject<UStaticMesh>(nullptr, *(PackageFolder / (BaseName + TEXT(".") + BaseName)));
        if (!Base) return false;
        const auto Levels = Siblings(*Base);
        if (Levels.Num() < 2) continue;
        ++Groups;
        for (const auto& Level : Levels)
        {
            auto* Mesh = Cast<UStaticMesh>(Level.TryLoad());
            if (!Mesh) return false;
            for (const auto& Slot : Mesh->GetStaticMaterials())
                if (auto* Surface = Cast<UMaterial>(Slot.MaterialInterface.Get())) Surfaces.Add(Surface);
        }
    }

    if (Groups == 0) return {};
    UE_LOG(LogTemp, Display, TEXT("Office LOD masks: %d sibling groups, %d source surfaces"), Groups, Surfaces.Num());
    return BakeSurfaces(Surfaces);
}

bool FrontRoomsOfficeKitLod::BakeMaterials()
{
    return BakeAvailableMaterials().Get(false);
}
#endif
