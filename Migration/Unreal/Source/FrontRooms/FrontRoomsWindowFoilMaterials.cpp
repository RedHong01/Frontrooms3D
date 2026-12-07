#include "FrontRoomsWindowFoilMaterials.h"

#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsWindowFoilMaterials
{
    namespace
    {
        struct FFinish
        {
            const TCHAR* ObjectPath;
            FLinearColor Srgb;
            float Smoothness;
            float Metallic;
        };

        const FFinish& Profile(ELeadFinish Finish)
        {
            // Runtime swatches in Unity FrontRoomsWindowFoil.
            static const FFinish Pvc{
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_WindowFoilLeadPvc.M_WindowFoilLeadPvc"),
                FLinearColor(.80f, .76f, .66f), .55f, 0.f
            };
            static const FFinish Copper{
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_WindowFoilCopper.M_WindowFoilCopper"),
                FLinearColor(.78f, .48f, .30f), .55f, 1.f
            };
            static const FFinish SlotInk{
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_WindowFoilSlotInk.M_WindowFoilSlotInk"),
                FLinearColor(.06f, .05f, .04f), .15f, 0.f
            };
            static const FFinish TapeOnBlock{
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_WindowFoilTapeOnBlock.M_WindowFoilTapeOnBlock"),
                FLinearColor(.56f, .53f, .47f), .50f, .90f
            };
            switch (Finish)
            {
                case ELeadFinish::Pvc: return Pvc;
                case ELeadFinish::Copper: return Copper;
                case ELeadFinish::SlotInk: return SlotInk;
                case ELeadFinish::TapeOnBlock: return TapeOnBlock;
            }
            return Copper;
        }

#if WITH_EDITOR
        bool Bake(const FFinish& Finish)
        {
            const float Roughness = 1.f - Finish.Smoothness;
            const auto Linear = [](float Channel)
            {
                return Channel <= .04045f ? Channel / 12.92f : FMath::Pow((Channel + .055f) / 1.055f, 2.4f);
            };
            const FLinearColor Base(Linear(Finish.Srgb.R), Linear(Finish.Srgb.G), Linear(Finish.Srgb.B));

            const FString PackageName = FPackageName::ObjectPathToPackageName(FString(Finish.ObjectPath));
            const FString ObjectName = FPackageName::ObjectPathToObjectName(FString(Finish.ObjectPath));
            UMaterial* Material = LoadObject<UMaterial>(nullptr, Finish.ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (Material)
            {
                const auto* Data = Material->GetEditorOnlyData();
                const auto* Color = Cast<UMaterialExpressionConstant3Vector>(Data->BaseColor.Expression);
                if (Material->MaterialDomain == MD_Surface && Material->GetBlendMode() == BLEND_Opaque &&
                    Material->GetShadingModels().HasOnlyShadingModel(MSM_DefaultLit) &&
                    Color && !Data->BaseColor.UseConstant && Color->Constant.Equals(Base, 1.e-6f) &&
                    !Data->Roughness.Expression && Data->Roughness.UseConstant && Data->Roughness.Constant == Roughness &&
                    !Data->Metallic.Expression && Data->Metallic.UseConstant && Data->Metallic.Constant == Finish.Metallic)
                {
                    UE_LOG(LogTemp, Display,
                        TEXT("Window foil finish %s reloaded: base=(%.9f, %.9f, %.9f), roughness=%.9f, metallic=%.9f."),
                        *ObjectName, Color->Constant.R, Color->Constant.G, Color->Constant.B,
                        Data->Roughness.Constant, Data->Metallic.Constant);
                    return true;
                }
            }
            UPackage* Package = CreatePackage(*PackageName);
            if (!Package) return false;
            const bool bNew = Material == nullptr;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(*ObjectName), RF_Public | RF_Standalone);
            if (!Material) return false;
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_Surface;
            Material->BlendMode = BLEND_Opaque;
            Material->SetShadingModel(MSM_DefaultLit);
            auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
            Color->Material = Material;
            Color->Constant = Base;
            Material->GetExpressionCollection().AddExpression(Color);
            auto* Data = Material->GetEditorOnlyData();
            Data->BaseColor = FColorMaterialInput();
            Data->BaseColor.Connect(0, Color);
            Data->Roughness = FScalarMaterialInput();
            Data->Roughness.UseConstant = true;
            Data->Roughness.Constant = Roughness;
            Data->Metallic = FScalarMaterialInput();
            Data->Metallic.UseConstant = true;
            Data->Metallic.Constant = Finish.Metallic;
            Material->PostEditChange();
            if (bNew) FAssetRegistryModule::AssetCreated(Material);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString File = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            if (UPackage::SavePackage(Package, Material, *File, Args)) return true;
            UE_LOG(LogTemp, Error, TEXT("Could not save the authored window foil lead finish %s."), Finish.ObjectPath);
            return false;
        }
#endif
    }

    UMaterialInterface* Load(ELeadFinish Finish)
    {
        return FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr, Profile(Finish).ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet));
    }

#if WITH_EDITOR
    bool Generate()
    {
        return Bake(Profile(ELeadFinish::Pvc)) && Bake(Profile(ELeadFinish::Copper));
    }

    bool GenerateHardware()
    {
        return Bake(Profile(ELeadFinish::SlotInk)) && Bake(Profile(ELeadFinish::TapeOnBlock));
    }
#endif
}
