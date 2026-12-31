#pragma once

#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
#include "Interfaces/Interface_PostProcessVolume.h"
#include "FrontRoomsGrade.generated.h"

// The original's zone looks (Assets/Resources/Rendering/FrontRoomsPost*.asset) in Unreal's camera controls.
namespace FrontRoomsGrade
{
    // The last two are the grade of the display rooms' own pools (FrontRoomsStructuresLook), seen outside their rooms' looks.
    enum class EZone : uint8 { Level0, Office, PoolClub, PoolHall, PoolLevel, PoolDark, Run, DisplayPool, DisplayPoolDark, Count };

    struct FLook
    {
        float Exposure, WhiteTemp, WhiteTint, Saturation, Contrast;
        FVector3f Gain, Offset, Shadows, Highlights;
        float BloomThreshold, BloomIntensity;
        FVector3f BloomTint;
        float Vignette;
        FVector3f VignetteTint;
        float Grain, Fringe;
        bool bScreenBounce = true;
    };

    const FLook& Look(EZone Zone);
    FLook Mix(const FLook& From, const FLook& To, float Weight);

    // Sets a whole look: fixed exposure, tone curve, colour and lens.
    void Write(FPostProcessSettings& Settings, const FLook& Look);
}

// One zone's look: over a box, blended in as URP blends a local volume, or everywhere when it has no size.
// Every look of a walking player comes from these volumes, because a camera's own settings override them all.
UCLASS()
class UFrontRoomsGradeVolume final : public USceneComponent, public IInterface_PostProcessVolume
{
    GENERATED_BODY()

public:
    static UFrontRoomsGradeVolume* Attach(AActor& Owner, USceneComponent& Parent, FName Name, FrontRoomsGrade::EZone Zone,
        const FTransform& Pose, FVector HalfSize, float BlendDistance, float Priority);
    static void Remove(UFrontRoomsGradeVolume* Volume);

    void SetLook(FrontRoomsGrade::EZone Zone) { FrontRoomsGrade::Write(Settings, FrontRoomsGrade::Look(Zone)); }
    const FPostProcessSettings& GetSettings() const { return Settings; }

    virtual FPostProcessVolumeProperties GetProperties() const override;
    virtual bool EncompassesPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint) override;
#if DEBUG_POST_PROCESS_VOLUME_ENABLE
    virtual FString GetDebugName() const override { return GetName(); }
#endif

protected:
    virtual void OnRegister() override;
    virtual void OnUnregister() override;

private:
    FPostProcessSettings Settings;
    FVector BoxExtent = FVector::ZeroVector;
    float BlendRadius = 0.f;
    float VolumePriority = 0.f;
};
