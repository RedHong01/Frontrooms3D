#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsRelayCarriage.h"
#include "FrontRoomsRelayRuntime.h"

class FJsonObject;
struct FReferenceSkeleton;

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
    /** The walls and doors the drawn body has to respect. Without it the body is drawn exactly where the pursuer stands. */
    TOptional<FFrontRoomsRelayStage> Stage;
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

/** The authored pose file fitted to the mesh. Nothing in it changes after Read. */
struct FFrontRoomsRelayRig
{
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

    struct FLegBones
    {
        int32 Thigh = INDEX_NONE;
        int32 Shin = INDEX_NONE;
        int32 Foot = INDEX_NONE;
        int32 Toe = INDEX_NONE;
        int32 Ball = INDEX_NONE;
    };

    /** The joints of an arm and what hangs from each. */
    struct FArmBones
    {
        TArray<int32> Upper;
        TArray<int32> Fore;
        TArray<int32> Hand;
        TArray<int32> Fingers;
        int32 Thumb = INDEX_NONE;
        /** From wrist to knuckles in the bind pose. Stretched fingers go on that way. */
        FVector FingersAlong = FVector::ForwardVector;
    };

    FFrontRoomsRelayBindReport BindReport;
    TArray<FBone> Bones;
    TArray<FPose> Poses;
    TArray<FLocator> Locators;
    TArray<int32> MeshToSource;
    TArray<bool> UnderPelvis;
    TArray<int32> TopMarkers;
    TArray<FTransform> RefComponent;

    FLegBones Legs[2];
    /** The right one beats on doors. */
    FArmBones Arms[2];
    float WalkStepCm[3] = {90.f, 114.f, 130.f};
    float RunStepCm[3] = {110.f, 145.f, 160.f};
    float SwingLiftCm = 14.f;
    double ThighCm = 0.0;
    double ShinCm = 0.0;
    float DoorInCm = -62.f;
    float DoorOutCm = 60.f;
    TArray<int32> ChestSubtree;
    TArray<int32> SpineSubtree;
    TArray<int32> Neck2Subtree;
    TArray<int32> Neck3Subtree;
    TArray<int32> HeadSubtree;
    int32 LensLocator = INDEX_NONE;
    int32 HoodTop = INDEX_NONE;
    int32 HoodLow = INDEX_NONE;
    int32 Shrug = INDEX_NONE;
    int32 Pelvis = INDEX_NONE;
    int32 Standard[2] = {};
    int32 Listen[2] = {};
    int32 Low[2] = {};
    int32 Tall = INDEX_NONE;
    int32 Door[3] = {};

    bool Read(const FString& Json, const FReferenceSkeleton& Skeleton, FString& Error);
    int32 FindPose(FName Name, int32 FaceLift = 0) const;
    const FLocator* FindLocator(FName Name) const;
    /** How the mesh hangs on the pursuer's feet: component space to a frame that looks along X. */
    FTransform Mount() const;

private:
    bool BindGait(const TMap<FName, int32>& BoneIndices, const FJsonObject& Document, FString& Error);
};

/**
 * One evaluation of the body: walk, boots, head, hold, catch and blows. It keeps its own state, so the
 * pursuer can carry one for what it perceives and another for what is drawn.
 */
class FFrontRoomsRelayPoser
{
public:
    void Bind(TSharedRef<const FFrontRoomsRelayRig> InRig);
    void Reset(const FTransform& Model, float CeilingCm);
    /** Put somewhere else since the last update, rather than walked there. */
    bool HasJumped(const FTransform& Next) const;

    /** Model is the mesh's component transform. Carried is for the drawn body alone; Lead is the walk it keeps in step with. */
    bool Update(const FFrontRoomsRelayBodyInput& Input, const FTransform& Model,
        const FFrontRoomsRelayCarried* Carried = nullptr, const FFrontRoomsRelayPoser* Lead = nullptr);

    bool Locate(FName Name, FVector& Position, FVector& Direction) const;
    bool ReadFootPlant(int32 Leg, FVector& WorldBall) const;
    void WriteMeshPose(const FReferenceSkeleton& Skeleton, TArray<FTransform>& MeshPose, TArray<FTransform>& BoneSpace) const;
    FVector ReadBone(int32 Bone) const { return Positions[Bone]; }
    /** How far a bone has turned from the bind pose, in the frame of the mesh. */
    FQuat ReadTurn(int32 Bone) const { return Deltas[Bone]; }
    /** Turns one bone that no other hangs from. */
    void TurnLeaf(int32 Bone, const FQuat& Rotation) { Deltas[Bone] = (Rotation * Deltas[Bone]).GetNormalized(); }
    float ReadHeadYaw() const { return HeadYaw; }
    float ReadSquareWeight() const { return SquareWeight; }
    float ReadCameraClearanceCm() const { return CameraClearanceCm; }
    /** The head turned to another listening direction in this update; the lamp blinks with it. */
    bool HeadSnapped() const { return bHeadSnapped; }

private:
    struct FLeg
    {
        bool bStance = true;
        bool bLanded = false;
        FVector Locked = FVector::ZeroVector;
        FVector SwingFrom = FVector::ZeroVector;
        FVector LastWorld = FVector::ZeroVector;
        FVector PlantWorld = FVector::ZeroVector;
        FVector PlantFrom = FVector::ZeroVector;
        float PlantYaw = 0.f;
        float PlantTime = 1.f;
        /** Of the drawn body: where in the stride it left the floor, and which way the boot points and pointed then. */
        float LiftPhase = 0.f;
        float LiftYaw = 0.f;
        float Yaw = 0.f;
        /** Of the drawn body: where its knee points, round the line from hip to ankle, against straight ahead. */
        double Swivel = 0.;
    };

    TSharedPtr<const FFrontRoomsRelayRig> Rig;
    FTransform Model = FTransform::Identity;
    TArray<FVector> Positions;
    TArray<FQuat> Deltas;

    FLeg Legs[2];
    float SmoothHeightCm = 290.f;
    float ListenWeight = 1.f;
    float GaitPhase = 0.f;
    float GaitWeight = 0.f;
    float SpeedCm = 0.f;
    float PlantWeight = 0.f;
    bool bGaitLocked = false;
    bool bPlanted = false;
    bool bStandSteps = false;
    bool bFeetKnown = false;
    bool bHasBodyPosition = false;
    /** How far either arm of the drawn body is drawn in from the shoulder. */
    FQuat Tucked[2] = {FQuat::Identity, FQuat::Identity};
    FVector LastBodyLocation = FVector::ZeroVector;
    FVector VelocityDirection = FVector::ForwardVector;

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
    bool bHeadSnapped = false;

    FVector LocatorPosition(const FFrontRoomsRelayRig::FLocator& Locator) const;
    void ResetGait();
    void ResetHead();
    bool PrepareGait(const FFrontRoomsRelayBodyInput& Input, float DeltaSeconds, const FFrontRoomsRelayCarried* Carried);
    void ApplyGaitSwing(bool bRunning, float DoorWeight);
    void ApplyGaitLegs(float DeltaSeconds, bool bWalking, bool bRunning, float StepCm, float DoorWeight, double PinCm,
        const FFrontRoomsRelayCarried* Carried, const FFrontRoomsRelayPoser* Lead);
    FVector PlantFoot(int32 Index, FVector Position, FVector Neutral, float DeltaSeconds);
    void SolveLeg(int32 Index, const FVector& Target, float DeltaSeconds, const FFrontRoomsRelayCarried* Carried);
    void TurnBoot(int32 Index);
    FVector BootAhead(int32 Index, float Yaw) const;
    void ApplyHead(const FFrontRoomsRelayBodyInput& Input, EFrontRoomsRelayBodyHold Hold, float DeltaSeconds, float DoorWeight);
    void ApplyCatch(const FFrontRoomsRelayBodyInput& Input, EFrontRoomsRelayBodyHold Hold);
    void ApplyHammer(const FFrontRoomsRelayCarried& Carried);
    void TuckArm(int32 Index, const FFrontRoomsRelayCarried& Carried, float DeltaSeconds);
    void RotateSubtree(const TArray<int32>& Subtree, const FQuat& Rotation);
    void RotateAtJoint(const TArray<int32>& Subtree, const FQuat& Rotation);
};
