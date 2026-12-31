#include "FrontRoomsTitleLensDrive.h"
#include "FrontRoomsSquareLensMaterial.h"

#include "Algo/AnyOf.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsTitleLensDrive
{
    namespace
    {
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/UnityImported/TitleLenses/");
        constexpr TCHAR SourceFolder[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");
        const FName EmissionName(TEXT("TitleLensEmission"));
        const FName TintName(TEXT("TitleLensTint"));
        const FName TintWeight(TEXT("TitleLensTintWeight"));

        constexpr const TCHAR* Profiles[] = {
            TEXT("Troffer_L03_Lens"),
            TEXT("Troffer_L11_Lens"),
            TEXT("ZL_PEND_Lens"),
            TEXT("ZL_WrapLens_R1"),
            TEXT("ZL_STRIP_Lens"),
            TEXT("ZL_NICHE_Lens"),
            TEXT("ZL_NICHE_S_Lens"),
            TEXT("ZL_WALLBOX_Lens"),
            TEXT("ZL_FLUSH_Lens"),
            TEXT("ZL_DOCKARM_Lens"),
            TEXT("ZL_WALLPACK_Lens"),
            TEXT("ZL_STRIP_Red")
        };

        FString MaterialPath(const TCHAR* Root, const FString& Name)
        {
            return FString::Printf(TEXT("%s%s.%s"), Root, *Name, *Name);
        }
    }

    void FBinding::Bind(UPrimitiveComponent& Mesh)
    {
        Materials.Reset();
        for (int32 Slot = 0; Slot < Mesh.GetNumMaterials(); ++Slot)
        {
            UMaterialInterface* Surface = Mesh.GetMaterial(Slot);
            if (!Surface || !Surface->GetMaterial()) continue;
            FString Profile = Surface->GetMaterial()->GetName();
            if (!Profile.RemoveFromStart(TEXT("M_"))) continue;
            const bool bRecognized = Algo::AnyOf(Profiles, [&Profile](const TCHAR* Candidate) { return Profile == Candidate; });
            if (!bRecognized) continue;
            const FString Target = MaterialPath(Folder, TEXT("M_TitleLens_") + Profile);
            if (auto* Parent = LoadObject<UMaterialInterface>(nullptr, *Target, nullptr, LOAD_NoWarn | LOAD_Quiet))
                if (auto* Instance = Mesh.CreateDynamicMaterialInstance(Slot, Parent)) Materials.Add(Instance);
        }
    }

    void FBinding::Set(FLinearColor Color, float Level, float Peak, bool bTrofferTint, float RestEmission) const
    {
        for (const auto& Entry : Materials)
        {
            if (auto* Material = Entry.Get())
            {
                const FLinearColor Emission = Color * FMath::Lerp(RestEmission, Peak, Level);
                Material->SetVectorParameterValue(EmissionName, Emission);
                if (bTrofferTint)
                {
                    Material->SetVectorParameterValue(TintName,
                        FMath::Lerp(FLinearColor(.045f, .042f, .035f), FLinearColor::White, Level));
                    Material->SetScalarParameterValue(TintWeight, 1.f);
                }
            }
        }
    }

#if WITH_EDITOR
    namespace
    {
        template<typename T>
        T* AddExpression(UMaterial& Material, int32 X, int32 Y)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Expression->MaterialExpressionEditorX = X;
            Expression->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        // The surface factory's textured colour is a texture sample times a colour input.
        // Replace only that input so the generated title material keeps the authored lens pattern.
        FExpressionInput& ColourInput(FColorMaterialInput& Property)
        {
            if (!Property.UseConstant)
            {
                if (auto* Product = Cast<UMaterialExpressionMultiply>(Property.Expression))
                {
                    const auto IsPattern = [](const UMaterialExpression* Input)
                    {
                        return Cast<UMaterialExpressionTextureSample>(Input) || FrontRoomsSquareLensMaterial::IsDepth(Input);
                    };
                    const bool bTextureA = IsPattern(Product->A.Expression);
                    const bool bTextureB = IsPattern(Product->B.Expression);
                    if (bTextureA != bTextureB) return bTextureA ? Product->B : Product->A;
                }
            }
            return Property;
        }

        void AddTrofferTint(UMaterial& Material)
        {
            auto* Data = Material.GetEditorOnlyData();
            auto* Tint = AddExpression<UMaterialExpressionVectorParameter>(Material, -375, 1500);
            Tint->ParameterName = TintName;
            Tint->DefaultValue = FLinearColor::White;
            auto* Weight = AddExpression<UMaterialExpressionScalarParameter>(Material, -375, 1700);
            Weight->ParameterName = TintWeight;
            Weight->DefaultValue = 0.f;
            auto* Blend = AddExpression<UMaterialExpressionLinearInterpolate>(Material, -125, 1500);
            auto& OriginalColour = ColourInput(Data->BaseColor);
            if (OriginalColour.Expression && !Data->BaseColor.UseConstant)
            {
                Blend->A = OriginalColour;
            }
            else
            {
                auto* Default = AddExpression<UMaterialExpressionConstant3Vector>(Material, -375, 1350);
                Default->Constant = Data->BaseColor.Constant;
                Blend->A.Connect(0, Default);
            }
            Blend->B.Connect(0, Tint);
            Blend->Alpha.Connect(0, Weight);
            Data->BaseColor.UseConstant = false;
            OriginalColour.Connect(0, Blend);
        }

        bool SaveLens(UMaterial& Asset)
        {
            UPackage* Package = Asset.GetOutermost();
            Package->MarkPackageDirty();
            const FString Filename = FPackageName::LongPackageNameToFilename(
                Package->GetName(), FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package, &Asset, *Filename, Args);
        }

        bool UpdatePackedMetallic(UMaterial& Asset, const UMaterial& Original)
        {
            const auto* OriginalProduct = Cast<UMaterialExpressionMultiply>(Original.GetEditorOnlyData()->Metallic.Expression);
            if (!OriginalProduct || OriginalProduct->A.OutputIndex != 3) return true;
            const auto* OriginalMask = Cast<UMaterialExpressionTextureSample>(OriginalProduct->A.Expression);
            const auto* OriginalScale = Cast<UMaterialExpressionConstant>(OriginalProduct->B.Expression);
            if (!OriginalMask || !OriginalScale) return false;

            auto& Metallic = Asset.GetEditorOnlyData()->Metallic;
            auto* Product = Cast<UMaterialExpressionMultiply>(Metallic.Expression);
            if (Product && Product->A.OutputIndex == 3)
            {
                const auto* Mask = Cast<UMaterialExpressionTextureSample>(Product->A.Expression);
                const auto* Scale = Cast<UMaterialExpressionConstant>(Product->B.Expression);
                if (Mask && Mask->Texture == OriginalMask->Texture && Scale && Scale->R == OriginalScale->R) return true;
            }

            UMaterialExpressionTextureSample* CachedMask = nullptr;
            for (UMaterialExpression* Expression : Asset.GetExpressions())
            {
                auto* Sample = Cast<UMaterialExpressionTextureSample>(Expression);
                if (Sample && Sample->Texture == OriginalMask->Texture)
                {
                    CachedMask = Sample;
                    break;
                }
            }
            if (!CachedMask) return false;

            // Keep the lens drive and its existing UV graph, and update only the missing blue-channel metallic input.
            Asset.PreEditChange(nullptr);
            auto* Scale = Cast<UMaterialExpressionConstant>(Product ? Product->B.Expression : Metallic.Expression);
            if (!Scale) Scale = AddExpression<UMaterialExpressionConstant>(Asset, -690, 1230);
            Scale->R = OriginalScale->R;
            if (!Product) Product = AddExpression<UMaterialExpressionMultiply>(Asset, -350, 1230);
            Product->A.Connect(3, CachedMask);
            Product->B.Connect(0, Scale);
            Metallic.UseConstant = false;
            Metallic.Connect(0, Product);
            Asset.PostEditChange();
            UE_LOG(LogTemp, Display, TEXT("FrontRooms updated packed metallic for %s."), *Asset.GetName());
            return SaveLens(Asset);
        }

        bool GenerateProfile(const TCHAR* Profile)
        {
            const FString OriginalPath = MaterialPath(SourceFolder, FString(TEXT("M_")) + Profile);
            auto* Original = LoadObject<UMaterial>(nullptr, *OriginalPath, nullptr, LOAD_NoWarn);
            if (!Original) return false;

            const FString Name = FString(TEXT("M_TitleLens_")) + Profile;
            const FString PackageName = Folder + Name;
            const FString ObjectPath = MaterialPath(Folder, Name);
            if (auto* Existing = LoadObject<UMaterial>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
                return UpdatePackedMetallic(*Existing, *Original);
            const bool bRedTube = FCString::Strcmp(Profile, TEXT("ZL_STRIP_Red")) == 0;
            UTexture2D* RedTubePattern = nullptr;
            if (bRedTube)
            {
                constexpr TCHAR PatternPath[] =
                    TEXT("/Game/FrontRooms/UnityImported/Textures/Props/Lamps/Strip/Textures/ZL_STRIP_Lens_E.ZL_STRIP_Lens_E");
                RedTubePattern = LoadObject<UTexture2D>(nullptr, PatternPath, nullptr, LOAD_NoWarn);
                if (!RedTubePattern) return false;
            }
            auto* Package = CreatePackage(*PackageName);
            auto* Asset = Cast<UMaterial>(StaticDuplicateObject(Original, Package, FName(*Name)));
            if (!Asset) return false;

            Asset->PreEditChange(nullptr);
            auto* Emission = AddExpression<UMaterialExpressionVectorParameter>(*Asset, -125, 1830);
            Emission->ParameterName = EmissionName;
            Emission->DefaultValue = bRedTube ? FLinearColor::Black : FLinearColor(.02f, .02f, .02f);
            auto& Emissive = Asset->GetEditorOnlyData()->EmissiveColor;
            if (RedTubePattern)
            {
                // The base import drops the emission texture because this coating starts black.
                auto* Sample = AddExpression<UMaterialExpressionTextureSample>(*Asset, -425, 1830);
                Sample->Texture = RedTubePattern;
                Sample->AutoSetSampleType();
                auto* Modulation = AddExpression<UMaterialExpressionMultiply>(*Asset, 50, 1830);
                Modulation->A.Connect(0, Sample);
                Modulation->B.Connect(0, Emission);
                Emissive.Connect(0, Modulation);
            }
            else
            {
                ColourInput(Emissive).Connect(0, Emission);
            }
            Emissive.UseConstant = false;
            if (FCString::Strcmp(Profile, TEXT("Troffer_L03_Lens")) == 0 ||
                FCString::Strcmp(Profile, TEXT("Troffer_L11_Lens")) == 0) AddTrofferTint(*Asset);
            Asset->PostEditChange();
            FAssetRegistryModule::AssetCreated(Asset);
            return SaveLens(*Asset);
        }
    }

    bool GeneratePoolNiches()
    {
        return GenerateProfile(TEXT("ZL_NICHE_Lens")) && GenerateProfile(TEXT("ZL_NICHE_S_Lens"));
    }

    bool Generate()
    {
        bool bAllSaved = true;
        for (const TCHAR* Profile : Profiles)
        {
            const bool bSaved = GenerateProfile(Profile);
            if (!bSaved) UE_LOG(LogTemp, Error, TEXT("FrontRooms title lens material unavailable: %s."), Profile);
            bAllSaved &= bSaved;
        }
        return bAllSaved;
    }
#endif
}
