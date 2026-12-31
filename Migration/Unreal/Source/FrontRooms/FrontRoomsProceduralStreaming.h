#pragma once

#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStreamWork.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"

/** A chunk from its plan until it joins the map. */
struct FFrontRoomsStreamedChunk
{
    explicit FFrontRoomsStreamedChunk(FIntPoint InCoord) : Coord(InCoord) {}

    const FIntPoint Coord;
    int32 LiveTier = 0;             // difficulty at the time of the plan
    bool bAhead = false;            // put up while the chunks it replaces still stand, with its doors and windows
    bool bFailed = false;
    double Seconds = 0.;            // spent on putting it up so far
    TSharedPtr<frontrooms::migration::MapGenerator> Rules;
    FFrontRoomsProceduralChunkShell Shell;
    FFrontRoomsStreamWork Work;     // last: it refers to everything above
};

/**
 * Rooms on their way in and out while the map follows the player.
 *
 * What a chunk contains is decided in one go, one chunk a frame and in the same order as when the whole map is built in
 * one call. Only putting rooms up and taking them down is spread over frames. New chunks join the map together, in one
 * frame, so nothing meets half a room. All other callers of RefreshStream still get a finished map back.
 */
struct AFrontRoomsProceduralWorld::FStreamQueue final
{
    using FGenerator = frontrooms::migration::MapGenerator;

    explicit FStreamQueue(AFrontRoomsProceduralWorld& InMap) : Map(InMap) {}
    FStreamQueue(const FStreamQueue&) = delete;
    FStreamQueue& operator=(const FStreamQueue&) = delete;

    /** The generator of the loaded floor. It is kept because it remembers every zone it was asked for. */
    FGenerator& Generator();

    /** One frame of streaming around the active chunk. Start is when this frame's work on rooms began. */
    void Follow(FVector WorldLocation, double Start);

    /** Everything on its way has arrived or is gone when this returns. */
    void Finish(FVector WorldLocation);

    /** Forgets the chunks on their way in. */
    void Clear();

    /** The next floor may take many frames: the player is on the stair or in the lobby, behind two closed doors. */
    void StartFloor();
    /** The player stands at the far door. */
    void HurryFloor();
    /**
     * The place where the player arrived has just been given back. The rooms around it were made for it, so nobody may come
     * back into them. What the player has left usually stands until the new rooms join. Now it goes at once.
     */
    void LetGo();

    /** This frame moves the rooms from behind the title to the player. What can wait follows from the next frame on. */
    void Rest() { RestingFrame = GFrameCounter; }
    bool IsResting() const { return RestingFrame == GFrameCounter; }

    bool IsIdle() const
    {
        return bSettled && Leaving.IsEmpty() && LeavingActors.IsEmpty() && (Hollow.IsEmpty() || Map.bPreparingTitleSlot);
    }
    bool IsWaiting(FIntPoint Coord) const { return FindWaiting(Coord) != INDEX_NONE; }
    bool IsWanted(FIntPoint Coord) const;
    /** Stands or is on its way in. Rooms that the player has left stand on until the new ones join, but do not count. */
    bool Stays(FIntPoint Coord) const { return IsWanted(Coord) && Map.HoldsChunk(Coord); }
    const frontrooms::migration::ChunkSnapshot* FindPlan(FIntPoint Coord) const;

    void Discard(FIntPoint Coord, FFrontRoomsProceduralChunkShell&& Shell);
    void Discard(const FFrontRoomsDoorEdgeKey& Edge, AActor& DoorOrWindow);
    void MakeRoomFor(const FFrontRoomsDoorEdgeKey& Edge);
    AFrontRoomsStreamedDoor* TakeDoor(const FFrontRoomsDoorEdgeKey& Edge);
    AFrontRoomsStreamedWindow* TakeWindow(const FFrontRoomsDoorEdgeKey& Edge);

    bool bInTick = false;   // the caller is the map's own tick: work may be left for later frames
    TOptional<double> FixedBudget;  // for tests: seconds a frame, whatever the player could see
    TArray<TUniquePtr<FFrontRoomsStreamedChunk>> Waiting;   // in the order of their plans, and put up in this order
    TMap<FFrontRoomsDoorEdgeKey, TWeakObjectPtr<AFrontRoomsStreamedDoor>> DoorsAhead;
    TMap<FFrontRoomsDoorEdgeKey, TWeakObjectPtr<AFrontRoomsStreamedWindow>> WindowsAhead;
    /** Floors, ceilings and walls that were put up behind the title. They have no collision yet: the start moves them all. */
    TArray<TPair<FIntPoint, TWeakObjectPtr<UInstancedStaticMeshComponent>>> Hollow;

private:
    struct FRemains
    {
        FIntPoint Coord;
        FFrontRoomsProceduralChunkShell Shell;
        FFrontRoomsStreamWork Work;
    };

    struct FLeavingActor
    {
        FFrontRoomsDoorEdgeKey Edge;
        TWeakObjectPtr<AActor> Actor;
    };

    int32 FindWaiting(FIntPoint Coord) const;
    TArray<FIntPoint> ListMissing() const;
    void Plan(FIntPoint Coord);
    void Drop(int32 Index);
    void PutUp(FFrontRoomsStreamedChunk& Chunk);
    void Join(int32 Count, FVector WorldLocation);
    int32 RemoveLeft();
    void TakeDown(bool bAtLeastOnce);
    void Harden();
    void DropDoorsAhead();
    double ReadBudget(int32 Unplanned) const;
    double NeededWithin(FIntPoint Coord) const;
    bool IsNeededNow(const FFrontRoomsStreamedChunk& Chunk) const;
    bool IsInView(const FBox2D& Area) const;
    double Now() const;

    AFrontRoomsProceduralWorld& Map;
    FFrontRoomsStreamClock Clock;
    bool bSettled = true;           // every wanted chunk stands and no other one
    uint64 RestingFrame = MAX_uint64;

    TSharedPtr<FGenerator> Rules;
    TSharedPtr<const FFrontRoomsModuleCatalog> RulesCatalog;
    int32 RulesSeed = 0;
    bool bRulesAuthored = false;
    int32 PlansWithRules = 0;

    TArray<TUniquePtr<FRemains>> Leaving;
    TArray<FLeavingActor> LeavingActors;

    double ChunkSeconds = .012;     // running mean of FFrontRoomsStreamedChunk::Seconds
    FVector2D Place = FVector2D::ZeroVector;    // of the player, east and north in cm
    double Speed = 0.;              // of the player, in cm/s
    TOptional<int32> FloorTier;     // difficulty of the next floor, set until all of it stands
    double FloorDue = 0.;           // when it should
    double FloorLimit = 0.;         // when it must, however long a frame that makes
};
