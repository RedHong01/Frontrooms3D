#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureCube.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsRunDreamRunOptics.hpp"


class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPostProcessComponent;
class USceneComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;


namespace FrontRoomsRunDreamRun
{
    namespace OpticsSource = frontrooms::migration::dream_run;

    class FOptics
    {
    public:
        enum class EFixture : uint8 { Corridor, Hall, ShortRoom };

        void Initialise(USceneComponent& Root);
        void Attach(USceneComponent& Parent,USpotLightComponent& Spot,FVector Socket,EFixture Fixture);
        void SetCorridor(int32 Index,float Lens,float Red,bool bShown) const;
        void SetShortRoom(float Level) const;
        void UpdateShadows(float Delta,const FVector& CameraEye);
        void UpdateFeet(FVector LocalFeet,OpticsSource::Alarm Phase,float Clock,
            OpticsSource::fixed_alarm::Look Look,bool bShortRoomVisible);
        void Shutdown();

    private:
        struct FHalo
        {
            TWeakObjectPtr<UStaticMeshComponent> Mesh;
            TWeakObjectPtr<UMaterialInstanceDynamic> Material;
            void Set(float Lens,float Red,bool bShown=true) const;
        };

        struct FCorridor
        {
            TWeakObjectPtr<USpotLightComponent> Light;
            FHalo Halo;
        };

        void Select(OpticsSource::Ambient Want);
        TWeakObjectPtr<UStaticMesh> HaloMesh;
        TWeakObjectPtr<UMaterialInterface> HaloMaterial;
        TWeakObjectPtr<UPostProcessComponent> Volume;
        TWeakObjectPtr<UMaterialInstanceDynamic> AmbientMaterial,ReflectionMaterial;
        TStrongObjectPtr<UTextureCube> ArmedCube,TrippedCube;
        TArray<FCorridor> Corridor;
        TArray<FHalo> Hall;
        FHalo ShortRoom;
        OpticsSource::StripShadows Shadows;
        TOptional<OpticsSource::Ambient> Preset;
    };

#if WITH_EDITOR
    bool GenerateOptics();
#endif
}
