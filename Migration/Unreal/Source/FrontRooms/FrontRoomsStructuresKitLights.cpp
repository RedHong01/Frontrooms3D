#include "FrontRoomsStructuresKitLights.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialCachedData.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsStructuresKitLights
{
    namespace
    {
        namespace Special=FrontRoomsLampSpecialMaterials;
        namespace Policy=frontrooms::migration::structures_sp3::lighting;
        using Source::Point;

        constexpr const TCHAR* PrimitiveFolder=TEXT("/Game/FrontRooms/UnityImported/Structures/KitRow/");
        constexpr const TCHAR* WallLensName=TEXT("M_KitRowWallBoxLens");
        constexpr const TCHAR* DownLensName=TEXT("M_KitRowDownFillLens");

        FVector Axis(Point P) { return FVector(P.z,P.x,P.y); }
        FVector Cm(Point P) { return Axis(P)*100.; }
        FLinearColor Colour(Point P) { return FLinearColor(P.x,P.y,P.z); }

        FString LensPath(const TCHAR* Name) { return FString::Printf(TEXT("%s%s.%s"),PrimitiveFolder,Name,Name); }

        template<class T>
        T& Add(AActor& Owner,USceneComponent& Root,const TCHAR* Label)
        {
            auto* Part=NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),FName(Label)),RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Root);
            return *Part;
        }

        UStaticMesh* TrofferMesh(const TCHAR* Name)
        {
            constexpr const TCHAR* Folder=TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/");
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("%s%s.%s"),Folder,Name,Name)));
        }

        UMaterialInterface* Surface(const TCHAR* Path)
        {
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,Path));
        }

        UStaticMeshComponent& Part(AActor& Owner,USceneComponent& Root,UStaticMesh& Mesh,
            const FTransform& Xf,const TCHAR* Label,UMaterialInterface* Material=nullptr,int32 Slot=0)
        {
            auto& Draw=Add<UStaticMeshComponent>(Owner,Root,Label);
            Draw.SetMobility(EComponentMobility::Movable);
            Draw.SetRelativeTransform(Xf);
            Draw.SetStaticMesh(&Mesh);
            if (Material) Draw.SetMaterial(Slot,Material);
            Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Draw.SetCanEverAffectNavigation(false);
            Draw.SetCastShadow(false);
            Draw.RegisterComponent();
            return Draw;
        }

        UFrontRoomsPanelLightComponent& Emit(AActor& Owner,USceneComponent& Root,const Source::Fixture& F)
        {
            auto& Lamp=Add<UFrontRoomsPanelLightComponent>(Owner,Root,TEXT("KitRowSourceSpot"));
            Lamp.SetMobility(EComponentMobility::Movable);
            Lamp.SetRelativeLocationAndRotation(Cm(F.emitter),Axis(F.aim).Rotation());
            Lamp.SetOuterConeAngle(F.outer*.5f);
            Lamp.SetInnerConeAngle(F.inner*.5f);
            Lamp.SetAttenuationRadius(F.range*100.f);
            Lamp.SetIntensityUnits(ELightUnits::Candelas);
            Lamp.SetIntensity(F.intensity*CandelaPerUnityIntensity);
            Lamp.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(Colour(F.lightTint)));
            Lamp.SetCastShadows(false);
            if (F.kind==Source::Kind::DownFill) Lamp.SetLens(F.lensSize.x*100.,F.lensSize.y*100.);
            Lamp.RegisterComponent();
            return Lamp;
        }

#if WITH_EDITOR
        bool BakeLens(const TCHAR* Name,const Source::Fixture& F)
        {
            const auto Linear=FrontRoomsLampLens::LinearPropertyBlockEmission(Colour(F.lensTint));
            if (const auto* Material=LoadObject<UMaterial>(nullptr,*LensPath(Name),nullptr,LOAD_Quiet | LOAD_NoWarn))
            {
                const auto* Node=Cast<UMaterialExpressionConstant3Vector>(Material->GetEditorOnlyData()->EmissiveColor.Expression);
                return Node && Node->Constant.Equals(Linear,.00001f);
            }
            const FString PackageName=FString(PrimitiveFolder)+Name;
            UPackage* Package=CreatePackage(*PackageName);
            auto* Material=NewObject<UMaterial>(Package,FName(Name),RF_Public | RF_Standalone);
            Material->SetShadingModel(MSM_Unlit);
            auto* Emission=NewObject<UMaterialExpressionConstant3Vector>(Material);
            Emission->Material=Material;
            Emission->Constant=Linear;
            Material->GetExpressionCollection().AddExpression(Emission);
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0,Emission);
            Material->PostEditChange();
            FAssetRegistryModule::AssetCreated(Material);
            Package->MarkPackageDirty();
            const FString Filename=FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
            if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true)) return false;
            FSavePackageArgs Save;
            Save.TopLevelFlags=RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package,Material,*Filename,Save);
        }
#endif
    }

    bool FState::Build(UWorld& World,int32 FirstShadowOrdinal)
    {
        Reset();
        auto* Housing0=TrofferMesh(TEXT("Troffer_L03_Housing_L0"));
        auto* Housing1=TrofferMesh(TEXT("Troffer_L03_Housing_L1"));
        auto* LensMesh=TrofferMesh(TEXT("Troffer_L03_Lens"));
        auto* SoilMesh=FrontRoomsSurfaceBinding::PrepareMeshForDraw(Special::LoadMesh(Special::EPart::TrofferSoil));
        auto* SoilMaterial=FrontRoomsSurfaceBinding::PrepareForDraw(Special::LoadMaterial(Special::EPart::TrofferSoil));
        auto* TrofferMaterial=Surface(TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L03_Lens.M_Troffer_L03_Lens"));
        auto* Steel=Surface(TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin"));
        auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* WallLens=Surface(*LensPath(WallLensName));
        auto* DownLens=Surface(*LensPath(DownLensName));
        if (!Housing0 || !Housing1 || !LensMesh || !SoilMesh || !SoilMaterial || !TrofferMaterial || !Steel ||
            !Cube || !Plane || !WallLens || !DownLens || !TrofferMaterial->GetCachedExpressionData().bHasPerInstanceCustomData)
        {
            UE_LOG(LogTemp,Error,TEXT("KIT dry fixtures need the original L03 parts, base primitives and two scoped source glow assets."));
            return false;
        }
        const auto& LensSlots=LensMesh->GetStaticMaterials();
        const int32 LensSlot=LensSlots.Num()==1?0:LensSlots.IndexOfByPredicate([](const FStaticMaterial& Slot)
            {return Slot.MaterialSlotName.ToString().Contains(TEXT("Lens"));});
        const int32 SoilSlot=Special::FindSlot(*SoilMesh,Special::EPart::TrofferSoil);
        if (LensSlot==INDEX_NONE || SoilSlot==INDEX_NONE) return false;
        FActorSpawnParameters Params;
        Params.ObjectFlags|=RF_Transient;
        auto* Actor=World.SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if (!Actor) return false;
        Owner=Actor;
        auto* Root=NewObject<USceneComponent>(Actor,TEXT("KitRowDryFixtures"),RF_Transient);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->RegisterComponent();

        HousingDetailBias=World.WorldType==EWorldType::PIE?1.f:2.f;
        Lighting.Emplace(FirstShadowOrdinal,Policy::Position{Source::Row::Site.x,Source::Row::Site.y,Source::Row::Site.z},Source::District);
        auto& Batch=Add<UInstancedStaticMeshComponent>(*Actor,*Root,TEXT("KitRowL03TrueLenses"));
        Batch.SetStaticMesh(LensMesh);
        Batch.SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
        Batch.SetMaterial(LensSlot,TrofferMaterial);
        Batch.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch.SetCanEverAffectNavigation(false);
        Batch.SetCastShadow(false);
        Batch.RegisterComponent();
        const double Hang=LensMesh->GetBoundingBox().Max.Z+.1;
        Source::Layout([&](const Source::Fixture& F)
        {
            FSlot Entry;
            Entry.Fixture=F;
            auto& Light=Emit(*Actor,*Root,F);
            Entry.Light=&Light;
            Policy::Spec Spec;
            Spec.view=F.view;
            Spec.hasLens=F.IsTroffer();
            if (F.IsTroffer())
            {
                const FTransform Hung(Cm(F.mount)-FVector(0.,0.,Hang));
                Entry.LensInstance=Batch.AddInstance(Hung);
                Light.SetLens(LensMesh->GetBoundingBox().TransformBy(Hung));
                Entry.NearHousing=&Part(*Actor,*Root,*Housing0,Hung,TEXT("L03Housing0"));
                Entry.FarHousing=&Part(*Actor,*Root,*Housing1,Hung,TEXT("L03Housing1"));
                Entry.FarHousing->SetVisibility(false);
                Entry.Soil=&Part(*Actor,*Root,*SoilMesh,FTransform(Cm(F.mount)),TEXT("L03Soil"),SoilMaterial,SoilSlot);
                const auto Drive=Colour(F.lensTint);
                Lighting->Add(Light,Cm(F.emitter),Spec,&Batch,Entry.LensInstance,&Drive);
            }
            else
            {
                // KIT leaves PoolLamps false. These are the primitive fixtures produced by Kit.Lamp.
                const auto BodyRot=FRotationMatrix::MakeFromXZ(Axis(F.fixtureForward),Axis(F.fixtureUp)).ToQuat();
                const auto PlaneRot=FRotationMatrix::MakeFromXZ(Axis(Source::Row::Cross(F.fixtureUp,F.fixtureForward)),Axis(F.fixtureForward)).ToQuat();
                Entry.Body=&Part(*Actor,*Root,*Cube,FTransform(BodyRot,Cm(F.body),Axis(F.size)),TEXT("KitRowPrimitiveBody"),Steel);
                Entry.PrimitiveLens=&Part(*Actor,*Root,*Plane,
                    FTransform(PlaneRot,Cm(F.lens),FVector(F.lensSize.x,F.lensSize.y,1.)),TEXT("KitRowPrimitiveGlow"),
                    F.kind==Source::Kind::WallBox?WallLens:DownLens);
                Lighting->Add(Light,Cm(F.emitter),Spec);
            }
            Slots.Add(MoveTemp(Entry));
        });
        UE_LOG(LogTemp,Display,TEXT("KIT mounted %d original dry fixtures in source shadow registration order."),Slots.Num());
        return true;
    }

    void FState::Tick(float Seconds,FVector Eye,bool bCurrent,bool bReduceFlashing,TFunctionRef<bool(FVector)> IsLensVisible,
        bool bForceCapture,bool bGameModes)
    {
        if (!Lighting || !Owner.IsValid()) return;
        Owner->SetActorHiddenInGame(!bCurrent);
        Lighting->Tick(Seconds,Eye,bCurrent,bForceCapture,bReduceFlashing,bGameModes,IsLensVisible);
        if (!bCurrent) return;
        const double NearEnd=Source::HousingL0Metres*100.*HousingDetailBias;
        const double SoilEnd=Source::SoilCullMetres*100.*HousingDetailBias;
        for (const auto& Entry:Slots)
        {
            if (!Entry.Fixture.IsTroffer()) continue;
            const double Distance2=FVector::DistSquared(Eye,Cm(Entry.Fixture.mount));
            if (auto* Near=Entry.NearHousing.Get()) Near->SetVisibility(Distance2<FMath::Square(NearEnd));
            if (auto* Far=Entry.FarHousing.Get()) Far->SetVisibility(Distance2>=FMath::Square(NearEnd));
            if (auto* Soil=Entry.Soil.Get()) Soil->SetVisibility(Distance2<FMath::Square(SoilEnd));
        }
    }

    void FState::Reset()
    {
        Lighting.Reset();
        Slots.Reset();
        if (auto* Actor=Owner.Get()) Actor->Destroy();
        Owner.Reset();
    }

#if WITH_EDITOR
    bool BakePrimitiveLenses()
    {
        return BakeLens(WallLensName,Source::WallBox({},Source::Ahead)) &&
            BakeLens(DownLensName,Source::DownFill(Source::Location::TileGrid,{},true,11.f));
    }
#endif
}