#include "FrontRoomsStructuresWellUpperFixtures.h"

#include "../../../UnrealCore/FrontRoomsStructuresWellUpperDetails.hpp"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "MaterialCachedData.h"

#include <type_traits>

namespace FrontRoomsStructuresWellUpperFixtures
{
    namespace
    {
        namespace Well=frontrooms::migration::structures_well;
        namespace Upper=Well::upper;
        namespace Special=FrontRoomsLampSpecialMaterials;
        using FrontRoomsPhotometry::CandelaPerUnityIntensity;
        constexpr float SharedTrofferLensScale=1.8f/2.2f;

        FVector Cm(Well::Point P) { return FVector(P.north,P.east,P.up)*100.; }

        template<typename T>
        T* Add(AActor& Owner,USceneComponent& Root)
        {
            auto* Component=NewObject<T>(&Owner);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            return Component;
        }

        UStaticMesh* TrofferMesh(const TCHAR* Name)
        {
            constexpr TCHAR Folder[]=TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/");
            return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("%s%s.%s"),Folder,Name,Name));
        }

        UInstancedStaticMeshComponent& Batch(AActor& Owner,USceneComponent& Root,UStaticMesh& Mesh)
        {
            auto& Part=*Add<UInstancedStaticMeshComponent>(Owner,Root);
            Part.SetStaticMesh(&Mesh);
            Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part.SetCanEverAffectNavigation(false);
            Part.SetCastShadow(false);
            return Part;
        }

        UFrontRoomsPanelLightComponent& Spot(AActor& Owner,USceneComponent& Root,FVector Position,FVector Direction,
            float Intensity,float Range,float Outer,float Inner,FLinearColor SourceColor)
        {
            auto& Light=*Add<UFrontRoomsPanelLightComponent>(Owner,Root);
            Light.SetRelativeLocationAndRotation(Position,Direction.Rotation());
            Light.SetOuterConeAngle(Outer*.5f);
            Light.SetInnerConeAngle(Inner*.5f);
            Light.SetAttenuationRadius(Range*100.f);
            Light.SetIntensityUnits(ELightUnits::Candelas);
            Light.SetIntensity(Intensity*CandelaPerUnityIntensity);
            Light.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(SourceColor));
            Light.SetCastShadows(false);
            Light.RegisterComponent();
            return Light;
        }
    }

    bool FState::Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal)
    {
        auto* LensMesh=TrofferMesh(TEXT("Troffer_L03_Lens"));
        auto* HousingMesh=TrofferMesh(TEXT("Troffer_L03_Housing_L0"));
        auto* SoilMesh=Special::LoadMesh(Special::EPart::TrofferSoil);
        auto* SoilMaterial=FrontRoomsSurfaceBinding::PrepareForDraw(Special::LoadMaterial(Special::EPart::TrofferSoil));
        auto* LensMaterial=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L03_Lens.M_Troffer_L03_Lens")));
        if(!LensMesh || !HousingMesh || !SoilMesh || !SoilMaterial || !LensMaterial ||
            !LensMaterial->GetCachedExpressionData().bHasPerInstanceCustomData)return false;
        const auto& Slots=LensMesh->GetStaticMaterials();
        const int32 LensSlot=Slots.Num()==1?0:Slots.IndexOfByPredicate([](const FStaticMaterial& Slot)
        {
            return Slot.MaterialSlotName.ToString().Contains(TEXT("Lens"));
        });
        const int32 SoilSlot=Special::FindSlot(*SoilMesh,Special::EPart::TrofferSoil);
        if(LensSlot==INDEX_NONE || SoilSlot==INDEX_NONE)return false;

        auto& Lenses=Batch(Owner,Root,*LensMesh);
        Lenses.SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
        Lenses.SetMaterial(LensSlot,LensMaterial);
        Lenses.RegisterComponent();
        auto& Housings=Batch(Owner,Root,*HousingMesh);
        Housings.RegisterComponent();
        auto& Soil=Batch(Owner,Root,*SoilMesh);
        Soil.SetMaterial(SoilSlot,SoilMaterial);
        Soil.SetCullDistances(0,Special::TrofferSoilCullCm);
        Soil.RegisterComponent();

        // The source builds 15 spiral lights and 17 stair core lights before the F2 plate.
        constexpr int32 EarlierDistrictLights=32;
        namespace Policy=frontrooms::migration::structures_sp3::lighting;
        Lighting.Emplace(FirstShadowOrdinal+EarlierDistrictLights,Policy::Position{-768.f,0.f,-768.f},2);
        const float Hang=LensMesh->GetBoundingBox().Max.Z+.1f;
        const FLinearColor OfficeDrive=FLinearColor(1.9888183f,2.121406f,2.209798f)*SharedTrofferLensScale;
        const FLinearColor Level0Drive=FLinearColor(2.2f,2.1f,1.8f)*SharedTrofferLensScale;
        const auto AddTroffer=[&](Well::Point Point,bool bOffice,bool bView)
        {
            const FVector Mount=Cm(Point);
            const FTransform Hung(Mount-FVector(0.,0.,Hang));
            const int32 Index=Lenses.AddInstance(Hung);
            Housings.AddInstance(Hung);
            Soil.AddInstance(FTransform(Mount));
            const FVector Emit=Mount-FVector(0.,0.,6.);
            const auto Tint=bOffice?FLinearColor(.90f,.96f,1.f):FLinearColor(1.f,.96f,.88f);
            auto& Light=Spot(Owner,Root,Emit,FVector::DownVector,bOffice?6.f:5.f,10.f,162.f,96.f,Tint);
            Light.SetLens(LensMesh->GetBoundingBox().TransformBy(Hung));
            Policy::Spec Spec;
            Spec.view=bView;
            Lighting->Add(Light,Emit,Spec,&Lenses,Index,bOffice?&OfficeDrive:&Level0Drive);
            ++(bOffice?OfficeTroffers:Level0Troffers);
        };
        const auto Plate=[&](const Well::Plate& P,bool bOffice)
        {
            Well::EmitPlate(P,[&](Well::Element Cell)
            {
                if(Cell.surface==Well::Surface::Lamp)AddTroffer({Cell.minEast,Cell.low,Cell.minNorth},bOffice,false);
            });
        };

        Plate(Well::OfficePlate(),true);
        Upper::EmitOfficeDetails([&](const auto& Item)
        {
            if constexpr (std::is_same_v<std::remove_cvref_t<decltype(Item)>,Upper::WellSpot>)
            {
                const FVector Position=Cm(Item.mount);
                auto& Light=Spot(Owner,Root,Position,Cm(Item.direction),Item.intensity,Item.range,Item.outer,Item.inner,
                    FLinearColor(Item.color.east,Item.color.up,Item.color.north));
                Policy::Spec Spec;
                Spec.hasLens=false;
                Lighting->Add(Light,Position,Spec);
                ++GlassUplights;
            }
        });
        Plate(Well::Level0Plate(),false);
        Upper::EmitTopDetails([&](const auto& Item)
        {
            if constexpr (std::is_same_v<std::remove_cvref_t<decltype(Item)>,Upper::Troffer>)
                AddTroffer(Item.mount,false,Item.view);
        });
        return true;
    }

    void FState::Tick(float Seconds,FVector Eye,bool bReduceFlashing,TFunctionRef<bool(FVector)> IsVisible,bool bGameModes)
    {
        if(Lighting)Lighting->Tick(Seconds,Eye,true,false,bReduceFlashing,bGameModes,IsVisible);
    }
}
