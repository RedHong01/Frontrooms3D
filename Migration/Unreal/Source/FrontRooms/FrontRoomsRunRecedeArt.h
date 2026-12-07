#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace run_recede_art
{
    struct FLayout final
    {
        float FirstLineMeters = 27.f;
        float LengthMeters = 42.f;
        float HeightMeters = 2.9f;
        float HalfWidthMeters = 1.42f;
        float WallHalfMeters = .08f;
        float GoalXMeters = 0.f;
        float GoalHalfMeters = .50f;
        bool bLookBackMagnets = false;
        bool bUseSourceSweeps = false;
        bool bUseSourceRails = false;
        bool bStaticHead = false;
    };

    enum class EPart : uint8
    {
        Head, WallSkin, Gear, SweepSeated, SweepMoving, Track, TrackStop, FloorSlot, MagnetHolder
    };

    struct FPart final
    {
        EPart Kind;
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        int32 RevealCell = INDEX_NONE;
        float MagnetLine = -1.f;
    };

    // Render assembly from FrontRoomsRunRecede.cs and its authored Kit_RunRecede sidecars.
    // RunRoot is at floor level on the entrance centerline. Native +X travels along the run,
    // +Y is across the run, +Z is up. The level owns wall collision, the RN-F leaf and the clock.
    class FAssembly final
    {
    public:
        FAssembly() = default;
        ~FAssembly();
        FAssembly(const FAssembly&) = delete;
        FAssembly& operator=(const FAssembly&) = delete;

        bool Build(AActor& Owner, USceneComponent& RunRoot, const FLayout& Layout = {}, FString* OutError = nullptr);
        void ApplyPose(float LineMeters,float JoltMeters,bool bSweepsSeated,int32 RevealedCells,bool bShowWallSkin,
            TConstArrayView<float> MagnetLines = {});
        void Reset();

        bool IsReady() const { return MovingHead.IsValid(); }
        USceneComponent* HeadRoot() const { return MovingHead.Get(); }
        USceneComponent* DoorMount() const { return Hinge.Get(); }
        USceneComponent* LampMount() const { return CarriedLamp.Get(); }
        USceneComponent* GoalWindowLightMount() const { return C42.Get(); }
        TConstArrayView<FPart> GetParts() const { return Parts; }

    private:
        TArray<FPart> Parts;
        TWeakObjectPtr<USceneComponent> MovingHead;
        TWeakObjectPtr<USceneComponent> Hinge;
        TWeakObjectPtr<USceneComponent> CarriedLamp;
        TWeakObjectPtr<USceneComponent> C42;
    };
}
