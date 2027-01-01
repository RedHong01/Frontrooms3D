#pragma once

#include "../../../UnrealCore/FrontRoomsFloorStation.hpp"
#include "../../../UnrealCore/FrontRoomsPhoneRelayNoise.hpp"
#include "FrontRoomsOpeningEntrance.h"
#include "FrontRoomsLandingPlacard.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationPaperDates.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsWalkableStairScene.h"
#include "FrontRoomsVestibuleScene.h"
#include "../../../UnrealCore/FrontRoomsVestibuleSeed.hpp"
#include "../../../UnrealCore/FrontRoomsVestibuleTransition.hpp"
#include "Tasks/Task.h"

struct FFrontRoomsIncomingStair
{
    frontrooms::migration::WalkableStairExit Exit;
    frontrooms::migration::WalkableStairTransition Transition;
    FFrontRoomsWalkableStairScene Scene;
};

struct FFrontRoomsVestibule
{
    frontrooms::migration::VestibuleTransition Transition;
    FFrontRoomsVestibuleScene Scene;
};

/** The EXIT and the station of a lower floor. They follow from the question alone, so any thread may look for them. */
struct FFrontRoomsLowerFloorPlan
{
    struct FQuestion
    {
        int32 Seed = 0;
        int32 Tier = 1;
        int32 LiveTier = 1;
        frontrooms::migration::CellRect StartArea;
        frontrooms::migration::GridCoord StartDoor;
        bool bVestibule = false;
        bool bNoStair = false;  // the stair was wanted and could not be built
        bool bZones = false;    // keep which zones were looked at, for the corridors

        bool operator==(const FQuestion& Other) const;
    };

    FFrontRoomsLowerFloorPlan() = default;
    /** Reads the station's file when it is not given. */
    FFrontRoomsLowerFloorPlan(const FQuestion& Question, const FFrontRoomsModuleCatalog& Catalog,
        TSharedPtr<const FFrontRoomsStationEnvironmentData> Station);

    FQuestion Asked;
    std::optional<frontrooms::migration::StairExitPlan> Exit;
    TSharedPtr<const FFrontRoomsStationEnvironmentData> StationData;
    frontrooms::migration::FloorStationResult Station;
    frontrooms::migration::PlanningZoneVisits Visits;
};

struct FFrontRoomsFirstRoom;
struct FFrontRoomsHallScene;

struct FFrontRoomsOpeningState
{
    int32 Seed = 0;
    int32 FloorSeed = 0;
    int32 Floor = 1;
    FrontRoomsStationPaperDates::FRunPrint StationPaperDates;
    frontrooms::migration::phone_relay::HumClock PhoneRelayHum;
    std::optional<FFrontRoomsIncomingStair> Incoming;
    std::optional<FFrontRoomsVestibule> IncomingVestibule;
    std::optional<FFrontRoomsVestibule> OutgoingVestibule;
    bool bVestibuleRun = false;
    frontrooms::migration::StairFloorReservation Reservation;
    std::optional<frontrooms::migration::WalkableStairExit> StairExit;
    std::optional<frontrooms::migration::StairExitPlan> PlannedExit;
    TOptional<frontrooms::migration::GridCoord> StationBeacon;
    frontrooms::migration::StairFloorSeedPlan NextFloor;
    // The next floor is planned while the door falls shut: its seed, then its EXIT and its station.
    UE::Tasks::TTask<frontrooms::migration::StairFloorSeedPlan> NextStairFloor;
    UE::Tasks::TTask<frontrooms::migration::VestibuleFloorSeedPlan> NextVestibuleFloor;
    UE::Tasks::TTask<FFrontRoomsLowerFloorPlan> NextFloorPlan;
    frontrooms::migration::WalkableStairTransition Transition;
    FFrontRoomsWalkableStairScene Stair;
    frontrooms::migration::StartGroupPlan Plan;
    std::optional<frontrooms::migration::FloorStationPlan> FloorStation;
    TSharedPtr<const FFrontRoomsStationEnvironmentData> LowerStationData;

    /** The EXIT door falls shut: looks for the next floor in the background, from its seed to its station. */
    void PlanAhead(const TSharedPtr<const FFrontRoomsModuleCatalog>& Catalog, int32 Tier, int32 LiveTier, bool bZones,
        bool bExitOnFoot);

    float StartLampsNorth = 0.f;
    float StartLampsSouth = 0.f;
    bool bLeftStartArea = false;
    bool bArrivalDoorSealed = false;
    bool bTitleStartAreaReturned = false;
    struct FEntranceTry
    {
        double LastNearby = -10000.;
        double LastRattle = -10000.;
        bool bBumped = false;
    };
    FEntranceTry EntranceTries[2];

    bool InFirstFloorStartStrip(frontrooms::migration::GridCoord Cell) const
    {
        return Floor == 1 && !bTitleStartAreaReturned && Plan.layout.InStrip(Cell);
    }

    // Floor 1's gallery is seen through the reception's glass; the reception's doors stay its only way out.
    bool IsSealedPane(FFrontRoomsDoorEdgeKey Edge) const
    {
        if (Floor != 1 || !Plan.layout.HasGallery()) return false;
        const auto Inside = Plan.layout.GalleryWindowIn(), Hall = Plan.layout.Gallery(0);
        return Edge == FFrontRoomsDoorEdgeKey{{FMath::Min(Inside.x, Hall.x), Inside.y}, false};
    }

    TOptional<frontrooms::migration::StartGroupLayout> StreamingStationLayout() const
    {
        if (Floor == 1)
        {
            auto Layout = Plan.layout;
            if (bTitleStartAreaReturned) Layout.strip = {};
            return Layout;
        }
        if (FloorStation) return FloorStation->layout;
        return {};
    }

    frontrooms::migration::CellRect StartLampArea() const
    {
        if (Floor > 1) return Reservation.startArea;
        if (bTitleStartAreaReturned) return {};
        const auto& Layout = Plan.layout;
        return {Layout.door.x - 2, Layout.strip.y, 5, Layout.strip.h};
    }

    uint8 StartLampGroup(FIntPoint Cell, float RangeCm) const
    {
        const auto Area = StartLampArea();
        if (Area.w <= 0 || Area.h <= 0 || (Floor > 1 && !Incoming && !IncomingVestibule)) return 0;
        constexpr double CellCm = frontrooms::migration::MapConstants::CellSizeMeters * 100.0;
        const double X = Cell.X + .5, Z = Cell.Y + .5;
        const double DX = FMath::Max3(Area.x - X, 0.0, X - (Area.x + Area.w));
        const double DZ = FMath::Max3(Area.y - Z, 0.0, Z - (Area.y + Area.h));
        if (DX * DX + DZ * DZ >= FMath::Square(RangeCm / CellCm)) return 0;
        const int32 DoorY = Floor == 1 ? Plan.layout.door.y : Reservation.startDoor.y;
        const bool bOnDoorSide = Floor == 1 || IncomingVestibule ? Cell.Y >= DoorY : Cell.Y <= DoorY;
        return bOnDoorSide ? 1 : 2;
    }

    float StartLampGain(uint8 Group) const
    {
        return Group == 1 ? StartLampsNorth : Group == 2 ? StartLampsSouth : 1.f;
    }

    float ExitLampGain(FIntPoint Cell, float RangeCm) const
    {
        if (!OutgoingVestibule || !Reservation.exit) return 1.f;
        const float Gain = OutgoingVestibule->Transition.ExitLampGain();
        if (Gain == 1.f) return Gain;
        const auto X = Reservation.exit->exit;
        constexpr double CellCm = frontrooms::migration::MapConstants::CellSizeMeters * 100.0;
        const double DX = FMath::Max(0.0, FMath::Abs(Cell.X - double(X.x)) - .5);
        const double DY = FMath::Max(0.0, FMath::Abs(Cell.Y - double(X.y)) - .5);
        return DX * DX + DY * DY < FMath::Square(RangeCm / CellCm) ? Gain : 1.f;
    }

    void TickStartLamps(float DeltaSeconds, bool bInside, bool bOpened, bool bShut)
    {
        bLeftStartArea |= !bInside;
        if (bLeftStartArea) StartLampsSouth = FMath::Min(1.f, StartLampsSouth + DeltaSeconds / 1.2f);
        if (bShut) StartLampsNorth = 1.f;
        else if (bOpened) StartLampsNorth = FMath::Min(1.f,
            StartLampsNorth + DeltaSeconds / (Floor == 1 || IncomingVestibule ? .6f : 1.5f));
    }

    const frontrooms::migration::MapCarve* ActiveCarve() const
    {
        return Floor == 1 ? &Plan.carve : FloorStation ? &FloorStation->carve : nullptr;
    }
    FFrontRoomsDoorEdgeKey Entry;
    TArray<FFrontRoomsDoorEdgeKey, TInlineAllocator<2>> ReceptionEdges;     // The first is the door to the hall, and the only one in newer rules.
    FFrontRoomsDoorEdgeKey ExitEdge;
    FFrontRoomsExitEnvironment ExitEnvironment;
    FFrontRoomsStationEnvironment Station;
    TSharedPtr<FFrontRoomsFirstRoom> FirstRoom;
    TSharedPtr<FFrontRoomsHallScene> HallScene;
    FFrontRoomsOpeningEntrance Entrance;
    FFrontRoomsLandingPlacard Landing;
    FrontRoomsAudioBridge::FVoice ExitAirLeak;
    FRandomStream ExitAudioRandom;
    TOptional<frontrooms::migration::GridCoord> LastSlamCell;
    double NextWhistle = 0.0;
    double FarSlamAt = -1.0;
};
