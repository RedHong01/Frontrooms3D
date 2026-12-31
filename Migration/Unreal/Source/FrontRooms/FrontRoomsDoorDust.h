#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsDoorDebris.h"
#include "Tasks/Task.h"

class UFrontRoomsBreakDust;
class USceneComponent;

// What one door sheds while the pursuer breaks it down. FrontRoomsDoorBreakDust.hpp decides where everything flies, on a worker
// thread; UFrontRoomsBreakDust draws it one frame later. Nothing here is heard, collided with or seen by the pursuer.
class FFrontRoomsDoorDust
{
public:
    struct FDoor
    {
        EFrontRoomsDoorDebrisFamily Family = EFrontRoomsDoorDebrisFamily::Veneer;
        int32 Motif = 0;
        uint32 Seed = 0;
        float BurstSign = 1.f;                         // the side the leaf bursts to, along the doorway's Y
        float OpeningTopCm = 210.f;
        bool bWoodFrame = true, bLaminate = false;
    };

    // Reads the colours and split lines of a family before they are needed.
    static void Prepare(EFrontRoomsDoorDebrisFamily Family);

    // Stage is 0 for a blow that only shakes the door. StruckBefore counts the blows it has already taken.
    void Strike(USceneComponent& Doorway, const FDoor& Door, int32 Stage, int32 StruckBefore, bool bNewStage);
    void Break(USceneComponent& Doorway, const FDoor& Door);
    // A door that was damaged before it streamed in: what it shed already lies there.
    void Restore(USceneComponent& Doorway, const FDoor& Door, int32 Stage, bool bBroken, float LeafDegrees);
    // LeafDegrees towards the burst side; Leaned is 0 to 1 of the broken leaf's sag.
    void Tick(float Seconds, float LeafDegrees, float Leaned);
    bool IsPlaying() const { return Work && !bAtRest; }
    void Reset();

private:
    struct FWork;

    bool Ready(USceneComponent& Doorway, const FDoor& Door);
    void Collect();

    TSharedPtr<FWork, ESPMode::ThreadSafe> Work;
    UE::Tasks::FTask Step;
    TWeakObjectPtr<UFrontRoomsBreakDust> Drawn;
    bool bAtRest = true, bRestoring = false;
};
