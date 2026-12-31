#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsTitleLensDrive.h"
#include "../../../UnrealCore/FrontRoomsTitleProgramme.hpp"

class AActor;
class FJsonObject;
class ULocalLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsTitleVignetteArt
{
    struct FLamp
    {
        TWeakObjectPtr<ULocalLightComponent> Direct, Follower;
        TWeakObjectPtr<UPrimitiveComponent> Lens, Second, Halo;
        float Base = 0.f, FollowBase = 0.f, Peak = 0.f;
        FLinearColor LensColor = FLinearColor::White, RedTubeColor = FLinearColor::Black;
        bool bPoolNiche = false, bRedTube = false, bSquarePair = false;
        FrontRoomsTitleLensDrive::FBinding LensDrive, SecondLensDrive;

        void UpdateVisuals(float Level, bool bPortalSeen) const;
    };

    struct FLod
    {
        struct FLevel
        {
            float Fraction = 0.f;
            TArray<TWeakObjectPtr<UPrimitiveComponent>> Renderers;
        };
        TWeakObjectPtr<USceneComponent> Root;
        FVector Reference = FVector::ZeroVector;
        float Size = 0.f;
        int32 Selected = INDEX_NONE;
        TArray<FLevel> Levels;
    };

    inline const FName WaterRippleClockParameter(TEXT("TitleWaterRippleSeconds"));

    struct FInstance
    {
        TWeakObjectPtr<UPrimitiveComponent> Water;
        TWeakObjectPtr<UMaterialInstanceDynamic> WaterRipple;
        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<TWeakObjectPtr<ULocalLightComponent>> Lights;
        TArray<FLamp> Lamps;
        TArray<FLod> Lods;
        UMaterialInterface* Wall = nullptr;
        UMaterialInterface* Floor = nullptr;
        UMaterialInterface* Ceiling = nullptr;
        bool bHideFloor = false, bHideBaseboards = false, bOwnLamps = false, bKeepSlotFixtures = false;
        bool bHasVignette = false, bChase = false;
        int32 SecondDrive = 0;
        float SlotIntensity = 5.2f, SlotRange = 10.f;
        float DeadChance = .02f, UnstableChance = .10f;
        FLinearColor LampColor = FLinearColor::White;
        int32 DeferredMaterials = 0;

        void Destroy();
        void SelectDetail(const FVector& Eye, float VerticalFovDegrees);
        void SetWaterVisible(bool bVisible);
        bool HasVisibleWater() const;
        void SetWaterRippleClock(float Seconds) const;

    private:
        friend class FCatalog;
        void RefreshPrintLanguage();

        TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<3>> KeyPlates;
        TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<2>> Annunciators;
        TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<6>> WaitingPrints;
        TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<3>> AlarmCards;
        TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<6>> PaperPrints;
        FString PrintLanguage;
    };

    class FCatalog final
    {
    public:
        static TSharedPtr<FCatalog> Load(FString& Error);
        frontrooms::migration::TitleFamilyMask BuiltFamilies() const { return Available; }
        bool VerifyDesktopTour(FString& Error) const;
        bool Attach(AActor& Owner, USceneComponent& Room, frontrooms::migration::TitleFamily Family,
            UMaterialInterface* LightFunction, FInstance& Result) const;

    private:
        TArray<FString> Meshes, Materials;
        TMap<int32, TSharedPtr<FJsonObject>> Families;
        frontrooms::migration::TitleFamilyMask Available = 0;
    };
}
