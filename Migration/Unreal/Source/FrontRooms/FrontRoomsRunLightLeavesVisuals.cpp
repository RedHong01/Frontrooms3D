#include "FrontRoomsRunLightLeavesVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsRunLightLeaves.hpp"
#include "../../../UnrealCore/FrontRoomsRunLookBackLifecycle.hpp"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace Run = frontrooms::migration::run_recede;
namespace Leaves = Run::light_leaves;

namespace FrontRoomsRunLightLeavesVisuals
{
    const FName DriveName(TEXT("FrontRoomsLightLeavesEmission"));

    namespace
    {
        constexpr TCHAR Folder[]=TEXT("/Game/FrontRooms/RuntimeMaterials/RunStudy/");
        constexpr TCHAR Guide[]=TEXT("M_RunLightLeavesGuideSlot");
        constexpr TCHAR White[]=TEXT("M_RunLightLeavesWhiteTube");
        constexpr TCHAR Red[]=TEXT("M_RunLightLeavesRedTube");

        FString AssetPath(const TCHAR* Name)
        {
            return FString::Printf(TEXT("%s%s.%s"),Folder,Name,Name);
        }

        UMaterialInterface* BakedSurface(const TCHAR* Name)
        {
            const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
        }

        UStaticMesh* Cube()
        {
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        }

        template<typename T> FVector Point(T Pos)
        {
            return FVector(Pos.z,Pos.x,Pos.y)*100.;
        }

        UStaticMeshComponent* Box(AActor& Owner,USceneComponent& Root,UStaticMesh& Mesh,UMaterialInterface& Material,
            FVector Min,FVector Max,bool bVisible=true)
        {
            auto* Piece=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Piece);
            Piece->SetupAttachment(&Root);
            Piece->SetMobility(EComponentMobility::Movable);
            Piece->SetStaticMesh(&Mesh);
            Piece->SetMaterial(0,&Material);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetRelativeLocation((Min+Max)*.5);
            Piece->SetRelativeScale3D((Max-Min)/100.);
            Piece->SetVisibility(bVisible);
            Piece->RegisterComponent();
            return Piece;
        }
    }

    bool BuildRails(AActor& Owner,USceneComponent& Root,TArray<TWeakObjectPtr<UStaticMeshComponent>>& Rails)
    {
        if (!Rails.IsEmpty()) return Rails.Num()==59;
        auto* Mesh=Cube();
        auto* Metal=BakedSurface(TEXT("Prop_StainlessSatin"));
        auto* Slot=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*AssetPath(Guide)));
        if (!Mesh || !Metal || !Slot) return false;
        Leaves::RailGeometry([&](const Leaves::RailBox& Shape)
        {
            auto* Finish=Shape.finish==Leaves::Finish::GuideSlot ? Slot : Metal;
            Rails.Add(Box(Owner,Root,*Mesh,*Finish,Point(Shape.minimum),Point(Shape.maximum)));
        });
        return Rails.Num()==59;
    }

    bool BuildAnchors(AActor& Owner,USceneComponent& Root,FGroups& Ghosts,FGroups& Magnets)
    {
        auto* Mesh=Cube();
        auto* Metal=BakedSurface(TEXT("Prop_StainlessSatin"));
        UMaterialInterface* Finishes[]={
            BakedSurface(TEXT("RunB_BlockLower_Ghost")),BakedSurface(TEXT("RunB_BlockUpper_Ghost")),
            BakedSurface(TEXT("RunB_Soffit_Ghost")),BakedSurface(TEXT("RunB_FloorWax_Ghost"))
        };
        if (!Mesh || !Metal) return false;
        for (const auto* Finish : Finishes) if (!Finish) return false;
        for (float Line : Run::look_back::GhostLines)
        {
            auto& Row=Ghosts.Add(FMath::RoundToInt(Line));
            for (const auto& Shape : Run::look_back::GhostBand(Line))
                Row.Add(Box(Owner,Root,*Mesh,*Finishes[static_cast<uint8>(Shape.finish)],
                    Point(Shape.minimum),Point(Shape.maximum),false));
        }
        // The authored visible subset is driven by the active option and the shown-cell mask.
        for (int32 Line=27;Line<=42;Line+=3)
        {
            auto& Row=Magnets.Add(Line);
            for (float Sign : {-1.f,1.f})
            {
                const FVector Center=Point(Leaves::Point{Sign*(1.42f-.025f),2.02f,static_cast<float>(Line)-.16f});
                const FVector Half(4.,2.5,6.);
                Row.Add(Box(Owner,Root,*Mesh,*Metal,Center-Half,Center+Half,false));
            }
        }
        return true;
    }

    UMaterialInstanceDynamic* BindLamp(UStaticMeshComponent& Component,bool bRed)
    {
        auto* Surface=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*AssetPath(bRed?Red:White)));
        return Surface ? Component.CreateDynamicMaterialInstance(0,Surface) : nullptr;
    }

#if WITH_EDITOR
    namespace
    {
        const FName VersionKey(TEXT("FrontRooms.RunLightLeavesVisualRevision"));

        bool SaveMaterial(const TCHAR* Name,const TCHAR* Source)
        {
            const FString PackageName=FString(Folder)+Name;
            auto* Existing=LoadObject<UMaterial>(nullptr,*AssetPath(Name),nullptr,LOAD_Quiet|LOAD_NoWarn);
            auto* Package=Existing ? Existing->GetOutermost() : CreatePackage(*PackageName);
            const FString ParentPath=Source ? FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Source,Source) : FString();
            auto* Parent=Source ? LoadObject<UMaterial>(nullptr,*ParentPath) : nullptr;
            if (Source && !Parent) return false;
            const FString Version=FString(TEXT("1"))+(Parent ? Parent->GetLightingGuid().ToString() : FString());
            if (Existing && Version==Package->GetMetaData().GetValue(Existing,VersionKey)) return true;
            if (Existing)
            {
                const FName Previous=MakeUniqueObjectName(GetTransientPackage(),UMaterial::StaticClass(),FName(TEXT("OldRunLightLeaves")));
                if (!Existing->Rename(*Previous.ToString(),GetTransientPackage(),REN_DontCreateRedirectors|REN_NonTransactional))
                    return false;
                Existing->ClearFlags(RF_Public|RF_Standalone);
            }
            auto* Material=Parent ? Cast<UMaterial>(StaticDuplicateObject(Parent,Package,FName(Name))) :
                NewObject<UMaterial>(Package,FName(Name),RF_Public|RF_Standalone);
            if (!Material) return false;
            Material->SetFlags(RF_Public|RF_Standalone);
            Material->PreEditChange(nullptr);
            auto& Outputs=*Material->GetEditorOnlyData();
            if (Parent)
            {
                auto* Drive=NewObject<UMaterialExpressionVectorParameter>(Material);
                Drive->Material=Material;
                Drive->ParameterName=DriveName;
                Drive->DefaultValue=FLinearColor::Black;
                Material->GetExpressionCollection().AddExpression(Drive);
                Outputs.EmissiveColor.UseConstant=false;
                Outputs.EmissiveColor.Connect(0,Drive);
            }
            else
            {
                const float Gray=.03f/12.92f;
                auto* Base=NewObject<UMaterialExpressionVectorParameter>(Material);
                Base->Material=Material;
                Base->ParameterName=TEXT("GuideSlotLinearColor");
                Base->DefaultValue=FLinearColor(Gray,Gray,Gray);
                Material->GetExpressionCollection().AddExpression(Base);
                Outputs.BaseColor.UseConstant=false;
                Outputs.BaseColor.Connect(0,Base);
                Outputs.Roughness.UseConstant=true;
                Outputs.Roughness.Constant=.8f;
            }
            Material->PostEditChange();
            if (!Existing) FAssetRegistryModule::AssetCreated(Material);
            Package->GetMetaData().SetValue(Material,VersionKey,*Version);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags=RF_Public|RF_Standalone;
            return UPackage::SavePackage(Package,Material,
                *FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension()),Args);
        }
    }

    bool BakeMaterials()
    {
        return SaveMaterial(Guide,nullptr) && SaveMaterial(White,TEXT("ZL_STRIP_Lens")) &&
            SaveMaterial(Red,TEXT("ZL_STRIP_Red"));
    }
#endif
}
