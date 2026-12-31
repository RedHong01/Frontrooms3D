#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsProceduralAir.h"
#include "../../../UnrealCore/FrontRoomsLampTiming.hpp"
#include "../../../UnrealCore/FrontRoomsMapShadows.hpp"

class AActor;
class UInstancedStaticMeshComponent;
class URectLightComponent;
class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

namespace frontrooms::migration
{
    class MapGenerator;
    struct ChunkSnapshot;
    struct ZoneInfo;
    struct StairFloorReservation;
    struct StartGroupLayout;
    namespace lamps { struct WarningLampHold; class SteadyDealer; }
}

namespace FrontRoomsWallRows { struct FDesktopFixture; }

namespace FrontRoomsProceduralLighting
{
    enum class EModelKind : uint8 { Troffer, Pendant, Wrap, Square };

    struct FFixture
    {
        FIntPoint Cell;
        FVector RelativeLightLocation = FVector::ZeroVector;
        frontrooms::migration::lamps::State State;
        EModelKind ModelKind = EModelKind::Troffer;
        FLinearColor Color = FLinearColor::White;
        float Lumens = 0.f;
        float Range = 0.f;
        float DistanceFade = 0.f;
        float WarningGain = 1.f;
        /** What the Relay's nearness leaves of the light and of the lens or, in a square pair, of each; bLook while it holds the lamp. */
        float LookLight = 1.f;
        float LookLens = 1.f;
        float LookNorthLens = 1.f;
        bool bLook = false;
        TSharedPtr<frontrooms::migration::lamps::WarningLampHold> WarningHold;
        uint8 StartGroup = 0;
        float StartGain = 1.f;
        /** The lamp's own level with what the Relay does to it; Level takes the start and exit rooms' share as well. */
        float LampLevel() const { return State.level * WarningGain * LookLight; }
        float Level() const { return LampLevel() * StartGain; }
        float LensLevel() const { return State.level * WarningGain * LookLens * StartGain; }
        float NorthLensLevel() const { return State.level * WarningGain * LookNorthLens * StartGain; }
        bool bSelected = false;
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<USpotLightComponent> SoftFill;
        TWeakObjectPtr<URectLightComponent> Area;
        TSharedPtr<float> LogicalPower;
        uint64 ShadowId = 0;
        bool bForcedShadow = false;
        TWeakObjectPtr<UStaticMeshComponent> Dust;
        double DustSeenAt = -1.0;
        bool bDustSelected = false;
        FLinearColor LensPeak = FLinearColor::Black;
        float LastLensFactor = -1.f;
        int32 LensInstance = INDEX_NONE;
        // A square pair's northern lens. It repeats the southern one's drive, but near the Relay each fails by itself.
        TWeakObjectPtr<URectLightComponent> NorthArea;
        TWeakObjectPtr<UStaticMeshComponent> NorthDust;
        float LastNorthLensFactor = -1.f;
        int32 NorthLensInstance = INDEX_NONE;
        bool IsPair() const { return ModelKind == EModelKind::Square; }
        bool bHasDrivenLensMaterial = false;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Lens;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Glow;
        int32 GlowInstance = INDEX_NONE;
        float LastGlowFactor = -1.f;
    };

    struct FEmissionCheck
    {
        int32 CheckedLights = 0;
        int32 InstancedLenses = 0;
        int32 MaterialDrivenLenses = 0;
        int32 Mismatches = 0;
        double DirectIntensitySum = 0.0;
        double LensFactorSum = 0.0;
    };

    struct FChunk
    {
        TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Models;
        TArray<FFixture> Fixtures;
        TArray<FrontRoomsProceduralAir::FCell> AirCells;
        int32 ModelledFixtures = 0;
        int32 MeshInstances = 0;
        int32 MissingModelFixtures = 0;
        int32 AcousticSeed = 0;
        TWeakObjectPtr<USceneComponent> AcousticRoot;

        int32 CountActiveLights() const;
        FEmissionCheck CheckEmissionSynchronization() const;
    };

    struct FDirectState
    {
        frontrooms::migration::map_shadows::Picker Shadows;
        uint64 NextFixtureId = 1;
        TOptional<FIntPoint> StairCell;
        int32 ForcedRefreshFrames = 0;
        bool bStarted = false;
    };

    bool GetReduceFlashing();
    void SetReduceFlashing(bool bEnabled);

    /** True where a zone's lamps are square pairs. */
    bool HangsSquarePair(const frontrooms::migration::ZoneInfo& Zone, bool bBackOfHouse);

    /** The mode a cell's lamp burns in. Two dark square lamps are the Relay's sign, so a pair's own Dead reads Dim. */
    frontrooms::migration::ModuleLamp BurningMode(frontrooms::migration::ModuleLamp Rolled,
        frontrooms::migration::MapGenerator& Generator, FIntPoint Cell, const frontrooms::migration::ChunkSnapshot* Chunk = nullptr);

    void BuildChunk(AActor& Owner, USceneComponent& Root, const frontrooms::migration::ChunkSnapshot& Chunk,
        frontrooms::migration::MapGenerator& Generator, FChunk& Output,
        const frontrooms::migration::StairFloorReservation* Reservation = nullptr,
        const frontrooms::migration::StartGroupLayout* Layout = nullptr,
        frontrooms::migration::lamps::SteadyDealer* Dealer = nullptr);

    /** Re-evaluate distance fade and near-light allocation when the loaded chunks or focus move. */
    void RefreshNearLights(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld,
        TArrayView<FChunk* const> Chunks, FrontRoomsProceduralAir::FState& Air);

    /** Advance every loaded fixture and update the selected lights, including while the player is stationary. */
    void TickLights(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld,
        TArrayView<FChunk* const> Chunks, FrontRoomsProceduralAir::FState& Air, FDirectState& Direct,
        TOptional<FIntPoint> WalkableExit, float DeltaSeconds);
    void UpdateDirectLights(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld,
        TArrayView<FChunk* const> Chunks, FrontRoomsProceduralAir::FState& Air, FDirectState& Direct,
        TOptional<FIntPoint> WalkableExit, float DeltaSeconds);
    void AppendDesktopAirFixtures(const FChunk& Chunk, const USceneComponent& Root, FVector FocusWorld,
        TArray<FrontRoomsWallRows::FDesktopFixture>& Out);
    void DestroyChunk(AActor& Owner, FChunk& Chunk);
}
