#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "FrontRoomsRelayDangles.h"
#include "FrontRoomsRelayPose.h"
#include "../../../UnrealCore/FrontRoomsRelayLens.hpp"
#include "FrontRoomsRelayBody.generated.h"

class UMaterialInstanceDynamic;
class USpotLightComponent;

struct FFrontRoomsRelayLensInput
{
    float DeltaSeconds = 0.f;
    frontrooms::migration::relay::LensMotion Motion = frontrooms::migration::relay::LensMotion::IdleListen;
    bool bReducedFlashing = false;
    bool bAllowWalkLight = true;
    /** The lamps of the cell it stands in are out: listening and searching, its lens then stands by a little brighter. */
    bool bInTheDark = false;
    bool bSearchSnap = false;
    bool bDoorBlow = false;
    bool bFinalDoorBlow = false;
};

/**
 * Original Night Shift skeletal mesh, evaluated from the authored pose keys. Attach at the rig's feet.
 * The pose is worked out here and handed to the mesh by its animation (UFrontRoomsRelayAnimation), in the same call.
 * It is evaluated twice: once on the pursuer's own feet and heading, which is what the pursuer looks from and
 * where its steps are heard, and once as it is drawn, turning at its own rate and folding through doorways.
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsRelayBodyComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    explicit UFrontRoomsRelayBodyComponent(const FObjectInitializer& ObjectInitializer);

    bool InitializeBody(FString& Error);
    bool UpdateBody(const FFrontRoomsRelayBodyInput& Input);
    bool UpdateLens(const FFrontRoomsRelayLensInput& Input);
    float LensLevel() const { return Lens.Level(); }
    float LensLightLevel() const { return Lens.LightLevel(); }
    bool ReadFootPlant(int32 Leg, FVector& WorldBall) const { return Perceiving.ReadFootPlant(Leg, WorldBall); }
    float ReadHeadYaw() const { return Drawn.ReadHeadYaw(); }
    float ReadSquareWeight() const { return Drawn.ReadSquareWeight(); }
    float ReadCameraClearanceCm() const { return Drawn.ReadCameraClearanceCm(); }
    void ResetArrival(float CeilingCm);
    bool GetBodyLocator(FName Name, FVector& WorldPosition, FVector& WorldDirection) const;
    /** The way the pursuer's own lens points. The drawn hood may be turned or bowed into a doorway. */
    bool ReadLensForward(FVector& WorldDirection) const;
    bool IsBodyReady() const { return bReady; }
    const FFrontRoomsRelayBindReport& ReadBindReport() const { return Rig->BindReport; }
    const FFrontRoomsRelayCarried& ReadCarried() const { return Carriage.Read(); }
    const FFrontRoomsRelayDangles& ReadDangles() const { return Dangles; }

    struct FLegPart
    {
        FVector From, To;
        float RadiusCm = 0.f;
    };
    /** The drawn legs, thigh, shin and foot of each side, as thick as the mesh is there. */
    TArray<FLegPart, TInlineAllocator<6>> ReadLegs() const;

protected:
    void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LensMaterial;

    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> LensSpot;

    frontrooms::migration::relay::Lens Lens;
    float LastLensLevel = -1.f;

    TSharedPtr<const FFrontRoomsRelayRig> Rig;
    FFrontRoomsRelayPoser Perceiving;
    FFrontRoomsRelayPoser Drawn;
    FFrontRoomsRelayCarriage Carriage;
    FFrontRoomsRelayDangles Dangles;
    FTransform Mount = FTransform::Identity;
    TArray<FTransform> MeshPose;
    bool bCarried = false;
    bool bReady = false;

    /** Where the mesh would hang if it followed the pursuer rigidly. */
    FTransform PlainTransform() const;
    /** What a blow or a footfall in this update does to the cords and keys. */
    void JoltDangles(const FFrontRoomsRelayBodyInput& Input);
    /** Near enough to the player's eye for a key ring to be seen moving. */
    bool IsUpClose() const;
};
