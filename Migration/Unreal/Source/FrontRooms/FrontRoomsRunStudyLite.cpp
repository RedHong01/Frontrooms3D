#include "FrontRoomsRunStudyLite.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunStudyLite
{
    namespace
    {
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/RunStudy/");
        constexpr TCHAR GlowName[] = TEXT("M_RunStudy_C42Lite");
        constexpr TCHAR DriverName[] = TEXT("M_RunStudy_C42Driver");
        const FName EmissionName(TEXT("RunGoalLiteEmission"));
        const FName OriginalGlass(TEXT("Glass_Wired"));
        const FVector GlowCenter(34., 2.60, 138.43);
        const FVector DriverCenter(34., -7.25, 175.);

        FString Path(const TCHAR* Name)
        {
            return FString::Printf(TEXT("%s%s.%s"), Folder, Name, Name);
        }

        FLinearColor GlowEmission(float Scale)
        {
            return FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f, .96f, .88f)
                * (2.4f * FMath::Max(0.f, Scale)));
        }

        int32 FindGlass(const UStaticMeshComponent& Door)
        {
            const UStaticMesh* Mesh = Door.GetStaticMesh();
            if (!Mesh) return INDEX_NONE;
            return Mesh->GetStaticMaterials().IndexOfByPredicate([](const FStaticMaterial& Slot)
            {
#if WITH_EDITORONLY_DATA
                if (Slot.ImportedMaterialSlotName == OriginalGlass) return true;
#endif
                return Slot.MaterialSlotName == OriginalGlass;
            });
        }

        UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Hinge, UStaticMesh& Mesh, UMaterialInterface& Material,
            const FVector& Center, const FRotator& Rotation, const FVector& Scale)
        {
            auto* Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Hinge);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeTransform(FTransform(Rotation, Center, Scale));
            Component->SetStaticMesh(&Mesh);
            Component->SetMaterial(0, &Material);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCanEverAffectNavigation(false);
            Component->SetAffectDistanceFieldLighting(false);
            Component->SetCastShadow(false);
            Component->RegisterComponent();
            return Component;
        }
    }

    bool FLite::Build(AActor& Owner, USceneComponent& DoorHinge, UStaticMeshComponent& Door)
    {
        if (Glow.IsValid()) return true;
        const int32 GlassSlot = FindGlass(Door);
        auto* Glass = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Glass_Window.M_Glass_Window")));
        auto* Emissive = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path(GlowName)));
        auto* Cabinet = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path(DriverName)));
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        if (GlassSlot == INDEX_NONE || !Glass || !Emissive || !Cabinet || !Plane || !Cube) return false;

        // Scene 4 uses its plain clear Glass_Window, in place of the production kit's wired coating.
        Door.SetMaterial(GlassSlot, Glass);
        // Engine plane normal +Z becomes hinge-local +Y, which points into the corridor.
        auto* Panel = Mount(Owner, DoorHinge, *Plane, *Emissive, GlowCenter, FRotator(0., 0., 90.),
            FVector(.381, .381, 1.));
        Glow = Panel;
        GlowMaterial = Panel->CreateDynamicMaterialInstance(0, Emissive);
        Driver = Mount(Owner, DoorHinge, *Cube, *Cabinet, DriverCenter, FRotator::ZeroRotator,
            FVector(.38, .10, .18));
        return GlowMaterial.IsValid();
    }

    void FLite::SetGlowScale(float Scale) const
    {
        if (auto* Material = GlowMaterial.Get())
            Material->SetVectorParameterValue(EmissionName, GlowEmission(Scale));
    }

#if WITH_EDITOR
    namespace
    {
        template <typename T>
        T* Expression(UMaterial& Material)
        {
            auto* Value = NewObject<T>(&Material);
            Value->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Value);
            return Value;
        }

        bool Save(const TCHAR* Name, bool bGlow)
        {
            const FString PackageName = FString(Folder) + Name;
            auto* Material = LoadObject<UMaterial>(nullptr, *Path(Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
            auto* Package = Material ? Material->GetOutermost() : CreatePackage(*PackageName);
            const FName VersionKey(TEXT("FrontRooms.SP7.C42"));
            constexpr TCHAR Version[] = TEXT("1");
            if (Material && Package->GetMetaData().GetValue(Material, VersionKey) == Version) return true;
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
            if (!Material) return false;
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_Surface;
            Material->BlendMode = BLEND_Opaque;
            Material->TwoSided = false;
            auto* Data = Material->GetEditorOnlyData();
            if (bGlow)
            {
                Material->SetShadingModel(MSM_Unlit);
                auto* Emission = Expression<UMaterialExpressionVectorParameter>(*Material);
                Emission->ParameterName = EmissionName;
                Emission->DefaultValue = GlowEmission(1.f);
                Data->EmissiveColor.Connect(0, Emission);
            }
            else
            {
                Material->SetShadingModel(MSM_DefaultLit);
                auto* Color = Expression<UMaterialExpressionConstant3Vector>(*Material);
                Color->Constant = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.25f, .25f, .24f));
                auto* Metal = Expression<UMaterialExpressionConstant>(*Material);
                Metal->R = .4f;
                auto* Roughness = Expression<UMaterialExpressionConstant>(*Material);
                Roughness->R = .7f;
                Data->BaseColor.Connect(0, Color);
                Data->Metallic.Connect(0, Metal);
                Data->Roughness.Connect(0, Roughness);
            }
            Material->PostEditChange();
            if (bNew) FAssetRegistryModule::AssetCreated(Material);
            Package->GetMetaData().SetValue(Material, VersionKey, Version);
            Package->MarkPackageDirty();
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package, Material, *Filename, Args);
        }
    }

    bool Generate()
    {
        return Save(GlowName, true) && Save(DriverName, false);
    }
#endif
}
