#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4LaylightLighting.hpp"

class AActor;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class USpotLightComponent;

namespace FrontRoomsStructuresSP4LaylightArt { struct FParts; }

namespace FrontRoomsStructuresSP4LaylightLighting
{
    inline constexpr TCHAR LiveDiffuser[]=TEXT("/Game/FrontRooms/UnityImported/Materials/")
        TEXT("M_Prop_LaylightDiffuser_SP4Live.M_Prop_LaylightDiffuser_SP4Live");

    class FState
    {
    public:
        bool Build(AActor& Owner,USceneComponent& Root,const FrontRoomsStructuresSP4LaylightArt::FParts& Art);
        void Tick(float DeltaSeconds,bool bCurrent,bool bForceCapture,bool bReduceFlashing,bool bGameLampModes);
        void SetScale(int32 Driver,float Scale);
        void Reset();
        USpotLightComponent* Light(int32 Driver) const;
        const FString& GetError() const { return Error; }

    private:
        struct FBatch
        {
            TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
            TWeakObjectPtr<UMaterialInterface> BaseDiffuser;
            int32 DiffuserSlot=INDEX_NONE;
        };
        struct FDiffuser
        {
            frontrooms::structures::sp4::laylight::Diffuser Source;
            int32 Batch=INDEX_NONE, Instance=INDEX_NONE, Driver=INDEX_NONE;
        };
        void PublishDiffusers(bool bCurrent);
        frontrooms::structures::sp4::laylight::State Source;
        TArray<TWeakObjectPtr<USpotLightComponent>> Lights;
        TArray<FBatch> Batches;
        TArray<FDiffuser> Diffusers;
        FString Error;
    };
}
