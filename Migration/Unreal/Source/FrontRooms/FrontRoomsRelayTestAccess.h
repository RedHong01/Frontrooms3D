#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
class AFrontRoomsProceduralWorld;
class AFrontRoomsRelayActor;
class AFrontRoomsStreamedDoor;

// What the pursuer's play tests stage and read. The walking runs without its senses and its state clock.
struct FFrontRoomsRelayBraceTestAccess
{
    static const AFrontRoomsStreamedDoor* BreakingDoor(const AFrontRoomsProceduralWorld& Map);

    static bool CanWalk(const AFrontRoomsProceduralWorld& Map, FIntPoint A, FIntPoint B);
    static FVector Crossing(const AFrontRoomsProceduralWorld& Map, FIntPoint A, FIntPoint B);
    static bool Fits(const AFrontRoomsProceduralWorld& Map, FVector Feet, bool bFurniture);
    // How far something reaches into the walking capsule, 0 if it stands free.
    static float DepthCm(const AFrontRoomsProceduralWorld& Map, FVector Feet, FString* Into = nullptr);
    static bool IsClear(const AFrontRoomsProceduralWorld& Map, FVector From, FVector To, bool bFurniture, FString* Blocker = nullptr);

    static void StageWalk(AFrontRoomsProceduralWorld& Map, AFrontRoomsRelayActor& Body, FVector Feet, FVector Facing);
    static bool PlanWalk(AFrontRoomsProceduralWorld& Map, FVector Goal);
    static bool Walk(AFrontRoomsProceduralWorld& Map, float SpeedCm, float Seconds);
    static int32 CountDetours(const AFrontRoomsProceduralWorld& Map);
    static int32 CountPassesThrough(const AFrontRoomsProceduralWorld& Map);
    static bool IsPassingThrough(const AFrontRoomsProceduralWorld& Map);
    // Whatever Act stages and walks, the running pursuer goes on as before.
    static void Aside(AFrontRoomsProceduralWorld& Map, TFunctionRef<void()> Act);
};
#endif
