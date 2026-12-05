#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsWayfinding.hpp"

enum class EFrontRoomsRelayRigState : uint8;

// Updated after streaming and Relay tick. Topology callbacks are game-thread
// queries against the owning world and are valid until the next refresh or reset.
struct FFrontRoomsWayfindingFrame
{
    frontrooms::migration::wayfinding::CalmRoute Calm;
    frontrooms::migration::wayfinding::Topology Map;
    std::function<bool(frontrooms::migration::GridCoord, frontrooms::migration::GridCoord)> PassageOpen;
    std::function<void(frontrooms::migration::GridCoord, frontrooms::migration::GridCoord)> BuildPressure;
    std::function<bool()> PressureValid;
    std::function<int(frontrooms::migration::GridCoord)> ChaseDirection;
    std::function<bool(frontrooms::migration::GridCoord, int)> StepAllowed;
    frontrooms::migration::GridCoord Player;
    frontrooms::migration::GridCoord Focus;
    std::optional<frontrooms::migration::GridCoord> Relay;
    EFrontRoomsRelayRigState RelayState{};
    uint64 TopologyRevision = 0;
    int32 Floor = 0;
    int32 Seed = 0;
    int32 WarningStage = 0;
    bool bLockingOn = false;
    bool bLockedOn = false;
    bool bCaught = false;
    bool bWide = false;
    bool bRebuilt = false;
    bool bFloorChanged = false;
};
