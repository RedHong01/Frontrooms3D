#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "FrontRoomsRelayRuntime.h"
#include "../../../UnrealCore/FrontRoomsRelayLens.hpp"
#include "FrontRoomsRelayBody.generated.h"

class FJsonObject;
class UMaterialInstanceDynamic;
class USpotLightComponent;

struct FFrontRoomsRelayLensInput
{
    float DeltaSeconds = 0.f;
    frontrooms::migration::relay::LensMotion Motion = frontrooms::migration::relay::LensMotion::IdleListen;
    bool bReducedFlashing = false;
    bool bAllowWalkLight = true;
    bool bInDark = false;  // It stands where it has put out the lamps itself.
    bool bSearchSnap = false;
    bool bDoorBlow = false;
    bool bFinalDoorBlow = false;
};

enum class EFrontRoomsRelayBodyHold : uint8 { None, Almost, LockOn };

struct FFrontRoomsRelayBodyInput
{
    float DeltaSeconds = 0.f;
    float CeilingCm = 290.f;
    float FaceLift = 0.f;
    float DoorWeight = 0.f;
    float DoorTravelCm = 0.f;
    EFrontRoomsRelayRigState State = EFrontRoomsRelayRigState::Listen;
    bool bMoving = false;
    bool bRunning = false;
    EFrontRoomsRelayBodyHold Hold = EFrontRoomsRelayBodyHold::None;
    TOptional<FVector> LookWorld;
    TOptional<FVector> ViewerWorld;
    bool bReducedFlashing = false;
};

struct FFrontRoomsRelayBindReport
{
    int32 Bones = 0;
    int32 Poses = 0;
    int32 Lods = 0;
    double ScaleCm = 0.0;
    double ResidualCm = 0.0;
    FVector OriginCm = FVector::ZeroVector;
    FVector ModelLeft = FVector::ZeroVector;
    FVector ModelForward = FVector::ZeroVector;
    FVector ModelUp = FVector::ZeroVector;
};

/** Original Night Shift skeletal mesh, evaluated from the authored pose keys. Attach at the rig's feet. */
UCLASS()
class FRONTROOMS_API UFrontRoomsRelayBodyComponent : public UPoseableMeshComponent
{
    GENERATED_BODY()

public:
    explicit UFrontRoomsRelayBodyComponent(const FObjectInitializer& ObjectInitializer);

    bool InitializeBody(FString& Error);
    bool UpdateBody(const FFrontRoomsRelayBodyInput& Input);
    bool UpdateLens(const FFrontRoomsRelayLensInput& Input);
    float LensLevel() const { return Lens.Level(); }
    float LensLightLevel() const { return Lens.LightLevel(); }
    bool ReadFootPlant(int32 Leg, FVector& WorldBall) const;
    float ReadHeadYaw() const { return HeadYaw; }
    float ReadSquareWeight() const { return SquareWeight; }
    float ReadCameraClearanceCm() const { return CameraClearanceCm; }
    void ResetArrival(float CeilingCm);
    bool GetBodyLocator(FName Name, FVector& WorldPosition, FVector& WorldDirection) const;
    bool IsBodyReady() const { return bReady; }
    const FFrontRoomsRelayBindReport& ReadBindReport() const { return BindReport; }

protected:
    void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LensMaterial;

    UPROPERTY(Transient)
    TObjectPtr<USpotLightComponent> LensSpot;

    frontrooms::migration::relay::Lens Lens;
    float LastLensLevel = -1.f;

    struct FBone
    {
        FName Name;
        int32 Parent = INDEX_NONE;
        int32 MeshIndex = INDEX_NONE;
        FVector SourceBind;
    };

    struct FPose
    {
        FName Name;
        int32 FaceLift = 0;
        TArray<FQuat> Deltas;
        TArray<FVector> Offsets;
    };

    struct FLocator
    {
        FName Name;
        int32 Bone = INDEX_NONE;
        FVector Offset;
        FVector Direction;
    };

    struct FLeg
    {
        int32 Thigh = INDEX_NONE;
        int32 Shin = INDEX_NONE;
        int32 Foot = INDEX_NONE;
        int32 Toe = INDEX_NONE;
        int32 Ball = INDEX_NONE;
        bool bStance = true;
        bool bLanded = false;
        FVector Locked = FVector::ZeroVector;
        FVector SwingFrom = FVector::ZeroVector;
        FVector LastWorld = FVector::ZeroVector;
        FVector PlantWorld = FVector::ZeroVector;
        FVector PlantFrom = FVector::ZeroVector;
        float PlantYaw = 0.f;
        float PlantTime = 1.f;
    };

    FLeg Legs[2];
    float WalkStepCm[3] = {90.f, 114.f, 130.f};
    float RunStepCm[3] = {110.f, 145.f, 160.f};
    float SwingLiftCm = 14.f;
    double ThighCm = 0.0;
    double ShinCm = 0.0;
    float GaitPhase = 0.f;
    float GaitWeight = 0.f;
    float SpeedCm = 0.f;
    float PlantWeight = 0.f;
    bool bGaitLocked = false;
    bool bPlanted = false;
    bool bFeetKnown = false;
    bool bHasBodyPosition = false;
    FVector LastBodyLocation = FVector::ZeroVector;
    FVector VelocityDirection = FVector::ForwardVector;
    TArray<int32> ChestSubtree;
    TArray<int32> ArmSubtree[2];

    float HeadYaw = 0.f;
    float HeadYawTarget = 0.f;
    float HeadVelocity = 0.f;
    float LatchSeconds = 0.f;
    float SnapStart = 0.f;
    float SnapBlend = 1.f;
    float SquareWeight = 0.f;
    float BeatSeconds = 0.f;
    float CatchWeight = 0.f;
    float CameraClearanceCm = 0.f;
    uint32 LatchCount = 0;
    int32 LensLocator = INDEX_NONE;
    int32 HoodTop = INDEX_NONE;
    int32 HoodLow = INDEX_NONE;
    TArray<int32> SpineSubtree;
    TArray<int32> Neck2Subtree;
    TArray<int32> Neck3Subtree;
    TArray<int32> HeadSubtree;

    bool bReady = false;
    float SmoothHeightCm = 290.f;
    float ListenWeight = 1.f;
    float DoorInCm = -62.f;
    float DoorOutCm = 60.f;
    int32 Shrug = INDEX_NONE;
    int32 Pelvis = INDEX_NONE;
    int32 Standard[2] = {};
    int32 Listen[2] = {};
    int32 Low[2] = {};
    int32 Tall = INDEX_NONE;
    int32 Door[3] = {};
    FFrontRoomsRelayBindReport BindReport;
    TArray<FBone> Bones;
    TArray<FPose> Poses;
    TArray<FLocator> Locators;
    TArray<int32> MeshToSource;
    TArray<bool> UnderPelvis;
    TArray<int32> TopMarkers;
    TArray<FTransform> RefComponent;
    TArray<FTransform> MeshPose;
    TArray<FVector> Positions;
    TArray<FQuat> Deltas;

    bool ReadPoses(const FString& Json, const FReferenceSkeleton& Skeleton, FString& Error);
    int32 FindPose(FName Name, int32 FaceLift = 0) const;
    FVector LocatorPosition(const FLocator& Locator) const;
    bool BindGait(const TMap<FName, int32>& BoneIndices, const FJsonObject& Document, FString& Error);
    void ResetGait();
    bool PrepareGait(const FFrontRoomsRelayBodyInput& Input, float DeltaSeconds);
    void ApplyGaitSwing(bool bRunning, float DoorWeight);
    void ApplyGaitLegs(float DeltaSeconds, bool bWalking, bool bRunning, float StepCm, float DoorWeight, double PinCm);
    FVector PlantFoot(int32 Index, FVector Position, FVector Neutral, float DeltaSeconds);
    void SolveLeg(FLeg& Leg, const FVector& Target);
    void ResetHead();
    void ApplyHead(const FFrontRoomsRelayBodyInput& Input, EFrontRoomsRelayBodyHold Hold, float DeltaSeconds, float DoorWeight);
    void ApplyCatch(const FFrontRoomsRelayBodyInput& Input, EFrontRoomsRelayBodyHold Hold);
    void RotateSubtree(const TArray<int32>& Subtree, const FQuat& Rotation);
};
