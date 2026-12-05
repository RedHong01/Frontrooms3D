#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsTitleProgramme.hpp"

class AActor;
class FJsonObject;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsTitleDoor
{
    class FCatalog;

    class FInstance final
    {
    public:
        bool IsBuilt() const { return !Parts.IsEmpty(); }
        bool HasLites() const;
        bool AreLiteProxiesReady() const;
        void Destroy();
        void Pose(float Progress, float Swing);
        void TickLites(bool bReady, float DeltaSeconds);
        void SelectDetail(FVector Eye, double VerticalFovDegrees);

    private:
        friend class FCatalog;

        struct FPose
        {
            TWeakObjectPtr<USceneComponent> Node, Parent;
            FTransform Relative = FTransform::Identity;
        };

        struct FLeaf
        {
            TWeakObjectPtr<USceneComponent> Pivot;
            TWeakObjectPtr<UStaticMeshComponent> Glass;
            TWeakObjectPtr<UMaterialInstanceDynamic> Material;
            TArray<FPose, TInlineAllocator<3>> Positive, Negative;
            float Live = 0.f;
            bool bTargetLive = false;
        };

        struct FLod
        {
            struct FLevel
            {
                float Fraction = 0.f;
                TArray<TWeakObjectPtr<UStaticMeshComponent>> Draws;
            };
            TWeakObjectPtr<USceneComponent> Root;
            FVector Reference = FVector::ZeroVector;
            float Size = 0.f;
            int32 Selected = INDEX_NONE;
            TArray<FLevel> Levels;
        };

        TArray<TWeakObjectPtr<USceneComponent>> Parts;
        TArray<FLod> Lods;
        FLeaf Leaves[2];
        int32 HingeSide = 1;
        float LiteFadeSeconds = .4f;
    };

    class FCatalog final
    {
    public:
        static TSharedPtr<FCatalog> Load(FString& Error, bool bTwoSidedProbe = false);
        static FString TwoSidedProbePath();
        bool Attach(AActor& Owner, USceneComponent& Room, FVector Centre, frontrooms::migration::TitleDoorLook Look,
            FInstance& Result) const;

    private:
        TArray<FString> Meshes, Materials;
        TMap<int32, TSharedPtr<FJsonObject>> Profiles;
        float LiteFadeSeconds = .4f;
    };
}
