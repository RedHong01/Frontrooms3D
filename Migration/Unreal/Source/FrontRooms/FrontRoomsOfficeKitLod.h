#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../../UnrealCore/FrontRoomsOfficeLodPlan.hpp"
#include "FrontRoomsOfficeKitLod.generated.h"

class FJsonObject;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

namespace FrontRoomsOfficeKitLod
{
    TArray<FSoftObjectPath> Siblings(const UStaticMesh& Lod0);
    FSoftObjectPath FadeMaterialPath(const UMaterialInterface& Source);
    inline const FName FadeProgress(TEXT("OfficeKitLodProgress"));
    inline const FName FadeIncoming(TEXT("OfficeKitLodIncoming"));

#if WITH_EDITOR
    bool BakeMaterials();
    TOptional<bool> BakeAvailableMaterials();
#endif
}

/** Render-only siblings for the normal Office furniture assembly. */
UCLASS()
class FRONTROOMS_API UFrontRoomsOfficeKitLodSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    void Track(UStaticMeshComponent& Source, const FJsonObject& Authored,
        TArray<TObjectPtr<UStaticMeshComponent>>& OwnedComponents);
    void UpdateForView(FVector Eye, float VerticalTanHalfFov, float LodBias, float Seconds);
    /** The level was moved or the camera was cut: every kit takes its next detail level at once instead of fading to it. */
    void ForgetView();
    void Tick(float DeltaSeconds) override;
    TStatId GetStatId() const override;

protected:
    bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    struct FDraw
    {
        TWeakObjectPtr<UStaticMeshComponent> Component;
        TArray<TWeakObjectPtr<UMaterialInstanceDynamic>, TInlineAllocator<4>> Masks;
        int32 Level = INDEX_NONE;
        bool bMasked = false;
    };

    struct FEntry
    {
        TWeakObjectPtr<UStaticMeshComponent> Source;
        TArray<FSoftObjectPath> Levels;
        TArray<float> Heights;
        FVector CentreCm = FVector::ZeroVector;
        float SizeMetres = 0.f;
        frontrooms::migration::office_lod::Transition Transition;
        FDraw Draws[2];
        bool bHasView = false;
    };

    TArray<FEntry> Entries;
    TMap<TObjectKey<UStaticMesh>, TArray<FSoftObjectPath>> KnownLevels;   // looking for the packages is slow
    static bool Draw(FEntry& Entry, int32 DrawIndex, int32 Level, bool bFade, bool bIncoming, float Progress);
};

#if WITH_EDITOR
namespace FrontRoomsOfficeKitLod
{
    bool BakeMaterialsFor(TConstArrayView<UStaticMesh*> Meshes);
    bool BakeMaterialInterfaces(TConstArrayView<UMaterialInterface*> Materials);
}
#endif
