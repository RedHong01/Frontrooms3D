#include "FrontRoomsLampSpecialMaterials.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "MaterialShared.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsLampSpecialMaterials
{
    namespace
    {
        const TCHAR MaterialRoot[] = TEXT("/Game/FrontRooms/UnityImported/LampEffects/");
        const FName GlowDriveParameter(TEXT("LampGlowDrive"));

        struct FProfile
        {
            const TCHAR* Mesh;
            const TCHAR* Slot;
            const TCHAR* Asset;
            FLinearColor DefaultDrive;
            FVector4f Shape;
            float Gain;
            float Hot;
        };

        const FProfile& Profile(EPart Part)
        {
            static const FProfile Profiles[] = {
                {TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Pendant/Models/ZL_PEND/ZL_PEND_Glow.ZL_PEND_Glow"),
                    TEXT("ZL_PEND_Glow"), TEXT("M_ZL_PEND_Glow"), FLinearColor(1.f, .96f, .88f),
                    FVector4f(.5f, .5f, .30f, .36f), .42f, .35f},
                {TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/WallBox/Models/ZL_WALLBOX/ZL_WALLBOX_Glow.ZL_WALLBOX_Glow"),
                    TEXT("ZL_WALLBOX_Glow"), TEXT("M_ZL_WALLBOX_Glow"), FLinearColor(1.5f, 1.62f, 1.68f),
                    FVector4f(.5f, .30f, .30f, .26f), .30f, .25f},
                {TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Soil.Troffer_L03_Soil"),
                    TEXT("LampOpt_L03_Soil"), TEXT("M_Troffer_L03_Soil"), FLinearColor::White,
                    FVector4f(0.f, 0.f, 0.f, 0.f), 0.f, 0.f},
                {TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L11/Troffer_L11_Soil.Troffer_L11_Soil"),
                    TEXT("LampOpt_L11_Soil"), TEXT("M_Troffer_L11_Soil"), FLinearColor::White,
                    FVector4f(0.f, 0.f, 0.f, 0.f), 0.f, 0.f}
            };
            return Profiles[static_cast<uint8>(Part)];
        }

        bool IsSoil(EPart Part) { return Part == EPart::TrofferSoil || Part == EPart::SquareSoil; }
    }

    UStaticMesh* LoadMesh(EPart Part)
    {
        return LoadObject<UStaticMesh>(nullptr, Profile(Part).Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    UMaterialInterface* LoadMaterial(EPart Part)
    {
        const auto& Data = Profile(Part);
        return LoadObject<UMaterialInterface>(nullptr,
            *FString::Printf(TEXT("%s%s.%s"), MaterialRoot, Data.Asset, Data.Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    int32 FindSlot(const UStaticMesh& Mesh, EPart Part)
    {
        const FName Authored(Profile(Part).Slot);
        return Mesh.GetStaticMaterials().IndexOfByPredicate([Authored](const FStaticMaterial& Slot)
        {
#if WITH_EDITORONLY_DATA
            if (Slot.ImportedMaterialSlotName == Authored) return true;
#endif
            return Slot.MaterialSlotName == Authored;
        });
    }

    FLinearColor RelativeGlowDrive(EPart Part, FLinearColor FixtureEmission)
    {
        const FLinearColor Tint = Profile(Part).DefaultDrive;
        return FLinearColor(FixtureEmission.R / Tint.R, FixtureEmission.G / Tint.G, FixtureEmission.B / Tint.B);
    }

    void SetGlowDrive(UMaterialInstanceDynamic& Material, EPart Part, FLinearColor FixtureEmission)
    {
        Material.SetVectorParameterValue(GlowDriveParameter, RelativeGlowDrive(Part, FixtureEmission));
    }

    float GlowWeight(EPart Part, FVector2D ImportedUv)
    {
        if (IsSoil(Part)) return 0.f;
        const auto& Data = Profile(Part);
        const FVector2D Uv(ImportedUv.X, 1. - ImportedUv.Y); // FBX V is flipped on Unreal import.
        const FVector2D D((Uv.X - Data.Shape.X) / Data.Shape.Z, (Uv.Y - Data.Shape.Y) / Data.Shape.W);
        const double R2 = D.SizeSquared();
        const auto Edge = [](double V) { return FMath::SmoothStep(0., .1, FMath::Min(V, 1. - V)); };
        return Data.Gain * ((1.f - Data.Hot) * FMath::Exp(-R2) + Data.Hot * FMath::Exp(-6. * R2)) *
            Edge(Uv.X) * Edge(Uv.Y);
    }

#if WITH_EDITOR
    namespace
    {
        template<typename T>
        T* Node(UMaterial& Material, int32 Y)
        {
            auto* Expr = NewObject<T>(&Material, NAME_None, RF_Transactional);
            Expr->Material = &Material;
            Expr->MaterialExpressionEditorX = -420;
            Expr->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Expr);
            return Expr;
        }

        void Input(UMaterialExpressionCustom& Node, FName Name, UMaterialExpression& Expression, int32 Output = 0)
        {
            auto& Slot = Node.Inputs.AddDefaulted_GetRef();
            Slot.InputName = Name;
            Slot.Input.Connect(Output, &Expression);
        }

        bool Save(UObject& Asset)
        {
            auto* Package = Asset.GetOutermost();
            Package->MarkPackageDirty();
            const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package, &Asset, *File, Args);
        }

        UMaterial* MakeMaterial(EPart Part)
        {
            const auto& Data = Profile(Part);
            const FString PackageName = FString(MaterialRoot) + Data.Asset;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = LoadObject<UMaterial>(nullptr, *(PackageName + TEXT(".") + Data.Asset), nullptr, LOAD_NoWarn);
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(Data.Asset), RF_Public | RF_Standalone | RF_Transactional);
            if (!Material) return nullptr;
            const bool bSoil = IsSoil(Part);

            auto* Soil = bSoil ? LoadObject<UTexture2D>(nullptr, Part == EPart::SquareSoil
                ? TEXT("/Game/FrontRooms/UnityImported/Textures/Props/Troffer/Textures/Troffer_L11_Soil_A.Troffer_L11_Soil_A")
                : TEXT("/Game/FrontRooms/UnityImported/Textures/Props/Troffer/Textures/Troffer_L03_Soil_A.Troffer_L03_Soil_A"),
                nullptr, LOAD_NoWarn) : nullptr;
            if (bSoil && !Soil)
            {
                UE_LOG(LogTemp, Error, TEXT("Missing imported troffer soil texture."));
                return nullptr;
            }

            Material->PreEditChange(nullptr);
            Material->MaterialDomain = MD_Surface;
            Material->BlendMode = bSoil ? BLEND_Modulate : BLEND_Additive;
            Material->SetShadingModel(MSM_Unlit);
            Material->TranslucencyPass = MTP_BeforeDOF;
            Material->TwoSided = false;
            Material->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
            Material->GetExpressionCollection().Empty();

            auto* Pixel = Node<UMaterialExpressionCustom>(*Material, 0);
            Pixel->MaterialExpressionEditorX = -60;
            Pixel->Description = bSoil ? TEXT("Authored RGB ceiling stain") : TEXT("Authored additive lamp glow");
            Pixel->OutputType = CMOT_Float3;
            Input(*Pixel, TEXT("Uv"), *Node<UMaterialExpressionTextureCoordinate>(*Material, -180));
            if (bSoil)
            {
                auto* Texture = Node<UMaterialExpressionTextureObject>(*Material, -25);
                Texture->Texture = Soil;
                Texture->SamplerType = SAMPLERTYPE_Color;
                Input(*Pixel, TEXT("Soil"), *Texture);
                Pixel->Code = TEXT("return Texture2DSample(Soil, SoilSampler, Uv).rgb;");
            }
            else
            {
                const auto Vector = [&](FName Param, FLinearColor Value, int32 Y)
                {
                    auto* Expression = Node<UMaterialExpressionVectorParameter>(*Material, Y);
                    Expression->ParameterName = Param;
                    Expression->DefaultValue = Value;
                    return Expression;
                };
                Input(*Pixel, TEXT("Shape"), *Vector(TEXT("GlowShape"),
                    FLinearColor(Data.Shape.X, Data.Shape.Y, Data.Shape.Z, Data.Shape.W), 30), 5);
                Input(*Pixel, TEXT("GainHot"), *Vector(TEXT("GainHot"),
                    FLinearColor(Data.Gain, Data.Hot, 0.f, 0.f), 150));
                Input(*Pixel, TEXT("SourceTint"), *Vector(TEXT("SourceTint"), Data.DefaultDrive, 270));
                Input(*Pixel, TEXT("Drive"), *Vector(GlowDriveParameter, FLinearColor::White, 390));
                // The UE 5.8 desktop local vertex factory provides the GPU scene instance payload
                // to the pixel material. Read it at the additive pass instead of interpolating it.
                auto* InstanceDrive = Node<UMaterialExpressionPerInstanceCustomData3Vector>(*Material, 510);
                InstanceDrive->DataIndex = 0;
                InstanceDrive->ConstDefaultValue = FLinearColor::White;
                Input(*Pixel, TEXT("InstanceDrive"), *InstanceDrive);
                Pixel->Code = TEXT(R"FR(
float2 uv = float2(Uv.x, 1.0 - Uv.y);
float2 d = (uv - Shape.xy) / Shape.zw;
float r2 = dot(d, d);
float profile = lerp(exp(-r2), exp(-6.0 * r2), GainHot.y);
float2 fade = smoothstep(0.0, 0.10, min(uv, 1.0 - uv));
return SourceTint * Drive * InstanceDrive * (GainHot.x * profile * fade.x * fade.y);
)FR");
            }
            auto* Opacity = Node<UMaterialExpressionConstant>(*Material, 570);
            Opacity->R = 1.f;
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Pixel);
            Material->GetEditorOnlyData()->Opacity.Connect(0, Opacity);
            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Lamp material %s failed shader compilation: %s."),
                            Data.Asset, *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return nullptr;
                    }
                }
            if (bNew) FAssetRegistryModule::AssetCreated(Material);
            return Save(*Material) ? Material : nullptr;
        }

        bool Bind(EPart Part, UMaterial& Material)
        {
            auto* Mesh = LoadMesh(Part);
            const int32 Slot = Mesh ? FindSlot(*Mesh, Part) : INDEX_NONE;
            if (Slot == INDEX_NONE)
            {
                UE_LOG(LogTemp, Error, TEXT("Missing imported lamp mesh slot %s on %s."), Profile(Part).Slot, Profile(Part).Mesh);
                return false;
            }
            if (Mesh->GetMaterial(Slot) == &Material) return true;
            FProperty* Property = FindFProperty<FProperty>(UStaticMesh::StaticClass(), UStaticMesh::GetStaticMaterialsName());
            Mesh->Modify();
            Mesh->PreEditChange(Property);
            Mesh->GetStaticMaterials()[Slot].MaterialInterface = &Material;
            FPropertyChangedEvent Event(Property);
            Mesh->PostEditChangeProperty(Event);
            return Save(*Mesh);
        }

        bool GeneratePart(EPart Part)
        {
            auto* Material = MakeMaterial(Part);
            const bool bBound = Material && Bind(Part, *Material);
            UE_LOG(LogTemp, Display, TEXT("Lamp slot %s: %s."), Profile(Part).Slot, bBound ? TEXT("bound") : TEXT("failed"));
            return bBound;
        }
    }

    bool Generate()
    {
        bool bOk = true;
        for (EPart Part : {EPart::PendantGlow, EPart::WallBoxGlow, EPart::TrofferSoil, EPart::SquareSoil})
            bOk &= GeneratePart(Part);
        return bOk;
    }

    bool GenerateSquareSoil()
    {
        return GeneratePart(EPart::SquareSoil);
    }
#endif
}