#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsWindowFracture.h"
#include "FrontRoomsGlassFoilMesh.h"
#include "../../../UnrealCore/FrontRoomsWindow.hpp"
#include "FrontRoomsWindowBits.h"
#include "FrontRoomsStreamedWindow.generated.h"

class UBoxComponent;
class UMaterialInterface;
class UPrimitiveComponent;
class UPhysicalMaterial;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

using FFrontRoomsWindowRest = frontrooms::migration::WindowRest;
using EFrontRoomsWindowTarget = frontrooms::migration::WindowTarget;
using FFrontRoomsWindowAdvance = frontrooms::migration::WindowAdvance;

struct FFrontRoomsWindowVault
{
    FVector Start = FVector::ZeroVector;
    FVector End = FVector::ZeroVector;
    FVector Up = FVector::UpVector;
    FVector CrossingPoint = FVector::ZeroVector;

    FVector FeetAt(float ElapsedSeconds) const;
    float EyeDropCm(float ElapsedSeconds) const;
};

UCLASS(NotBlueprintable)
class FRONTROOMS_API AFrontRoomsStreamedWindow : public AActor
{
    GENERATED_BODY()

public:
    AFrontRoomsStreamedWindow();

    enum class EHardwareCue : uint8 { FoilBlock, FoilMagnet, SashRailLand };
    DECLARE_MULTICAST_DELEGATE_TwoParams(FHardwareCue, EHardwareCue, FVector);
    FHardwareCue OnHardwareCue;

    static constexpr float Reach = frontrooms::migration::WindowUnits::AimReach * 100.f;
    static constexpr float VaultSeconds = frontrooms::migration::WindowUnits::VaultSeconds;

    // Spawn at the opening center and floor level. Local +X points from the
    // canonical west/south cell towards its east/north neighbor.
    void InitializeWindow(FFrontRoomsDoorEdgeKey Key, FFrontRoomsWindowRest WindowRest,
        bool bRoomOnPositiveSide, bool bOffice, bool bSashPry, bool bFoiled);
    static FFrontRoomsWindowRest InitialRest(int32 Seed, const FFrontRoomsDoorEdgeKey& Key);

    FFrontRoomsDoorEdgeKey GetEdgeKey() const { return EdgeKey; }
    FFrontRoomsWindowRest CaptureStreamedRest();
    bool HasRestChange() const { return Rest.HasProgress(); }
    bool IsOpen() const { return Rest.IsOpen(); }
    bool HasAuthoredFrame() const;
    FVector OpeningCenterWorld() const;
    FVector GlassImpactWorld() const;
    float PaneHoldSeconds() const { return Rest.paneHold; }
    FVector LastStrikeDirection() const { return StrikeDirection; }

    // Glass that stands for good: no strike, no latch.
    void Seal() { bSealed = true; }
    EFrontRoomsWindowTarget AimTarget(const UPrimitiveComponent* Hit) const;
    bool BeginInteraction(EFrontRoomsWindowTarget Target, FVector WorldHit, FVector Eye, FVector Strike);
    FFrontRoomsWindowAdvance AdvanceInteraction(EFrontRoomsWindowTarget Target, float Seconds);
    void ReleaseInteraction();

    // Move is the horizontal movement input, not a world-space velocity.
    TOptional<FFrontRoomsWindowVault> TryStartVault(FVector Feet, FVector Move) const;

protected:
    void Tick(float Seconds) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBoxComponent> PaneCollision;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBoxComponent> LatchCollision;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> FrameMesh;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> GlassMesh;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> FractureFins;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> SashStack;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> FoilPivot;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> FoilMoving;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> FoilTape;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> FoilMaterial;
    FFrontRoomsGlassFoilLayout FoilLayout;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> LowerSash;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> UpperSash;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> SashKeeper;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> LowerMeetingRail;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> UpperMeetingRail;

    UPROPERTY()
    TObjectPtr<UStaticMesh> WoodFrame;
    UPROPERTY()
    TObjectPtr<UStaticMesh> SteelFrame;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Walnut;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> BrownSteel;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Brass;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> SatinBrass;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> GlassSurface;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> FractureFinsAsset;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> FracturePaneAsset;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> FractureTeethAsset;

    TOptional<FFrontRoomsWindowFractureInput> PendingFracture;
    TSharedPtr<const FFrontRoomsWindowFractureData, ESPMode::ThreadSafe> Fracture;
    uint32 FractureGeneration = 0;
    struct FMovingDebris;
    TSharedPtr<FMovingDebris> Debris;
    UPROPERTY(Transient)
    TObjectPtr<UPhysicalMaterial> ShardPhysicsMaterial;

    void ResetPreparedShards();
    void BeginShardFlight();
    void FreezeShards(bool bMerge = true);
    void SaveSettledShards();
    void MergeSettledShards();
    void SettleShard(UStaticMeshComponent& Mesh, int32 Id);
    FTransform ClearRestingShard(FTransform Local, int32 Id) const;
    void PrepareShard(int32 Index);
    bool TickShards(float Seconds);
    void DropSashParts(bool bAnimate, bool bShattered);
    bool TickSashParts(float Seconds);
    void EmitHardwareCue(EHardwareCue Cue, FVector At);

    FFrontRoomsDoorEdgeKey EdgeKey;
    FFrontRoomsWindowRest Rest;
    FFrontRoomsWindowBits GlassBits;
    int32 RestoredStage = 0;
    EFrontRoomsWindowTarget TargetHeld = EFrontRoomsWindowTarget::None;
    FVector StrikeDirection = FVector::ZeroVector;
    bool bSashPryEnabled = false;
    bool bFoiledWindow = false;
    bool bSealed = false;
    bool bShatteredLive = false;
    float RiseSeconds = -1.f;

    UStaticMeshComponent* AddSashPiece(USceneComponent& Parent, FVector Minimum, FVector Maximum,
        UMaterialInterface* Material);
    void BuildSashes(UMaterialInterface* Material, UMaterialInterface* Hardware, bool bRoomOnPositiveSide);
    void ApplyCollision();
    void RequestFracture();
    void ApplyGlassLook();
    void ApplySashStrain();
    void BuildFoilLook(bool bRoomOnPositiveSide);
    void BuildFoilHardware(float Side, UMaterialInterface* Plastic, UMaterialInterface* Metal);
    void SetFoilHardwareRest(bool bAnimate);
    bool TickFoilHardware(float Seconds, float Lift);
    struct FFoilHardware;
    TSharedPtr<FFoilHardware> FoilHardware;
    void OpenVisuals(bool bAnimatePry);
};
