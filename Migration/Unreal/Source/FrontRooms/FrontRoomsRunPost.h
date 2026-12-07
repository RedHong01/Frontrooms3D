#pragma once

#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
#include "Interfaces/Interface_PostProcessVolume.h"
#include "FrontRoomsRunPost.generated.h"

UCLASS()
class UFrontRoomsRunPostComponent final : public USceneComponent, public IInterface_PostProcessVolume
{
    GENERATED_BODY()

public:
    void Initialize(FVector Extent, float Blend) { BoxExtent = Extent; BlendRadius = Blend; }
    virtual FPostProcessVolumeProperties GetProperties() const override;
    virtual bool EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint) override;
#if DEBUG_POST_PROCESS_VOLUME_ENABLE
    virtual FString GetDebugName() const override { return GetName(); }
#endif
    FPostProcessSettings Settings;

protected:
    virtual void OnRegister() override;
    virtual void OnUnregister() override;

private:
    FVector BoxExtent = FVector::ZeroVector;
    float BlendRadius = 0.f;
};

namespace FrontRoomsRunPost
{
    using FVolumes = TArray<TWeakObjectPtr<UFrontRoomsRunPostComponent>, TInlineAllocator<3>>;

    FVolumes Attach(AActor& Owner, USceneComponent& Parent, const FTransform& RoomPose,
        float Length, float EntranceHalfWidth);
    void Remove(FVolumes& Volumes);
}
