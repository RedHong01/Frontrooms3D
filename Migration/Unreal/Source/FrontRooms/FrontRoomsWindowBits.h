#pragma once

#include "CoreMinimal.h"
#include "Tasks/Task.h"
#include "../../../UnrealCore/FrontRoomsWindow.hpp"

class UFrontRoomsBreakDust;
class USceneComponent;
struct FFrontRoomsWindowFractureData;

// The small glass of one struck window: chips off the new cracks, powder at the crater, crumbs off every shard that lets go.
// FrontRoomsGlassBits.hpp decides where it flies, UFrontRoomsBreakDust draws it. Nothing here is heard, collided with or seen
// by the pursuer.
class FFrontRoomsWindowBits
{
public:
    using FPattern = TSharedPtr<const FFrontRoomsWindowFractureData, ESPMode::ThreadSafe>;

    // Sheds what the blows up to the window's present stage knock off. The first RestoredStage of them fell before the window
    // streamed in, so their glass already lies there. True while there is something to tick.
    bool Follow(USceneComponent& Opening, const FPattern& Pattern, const frontrooms::migration::WindowRest& Rest, int32 RestoredStage);
    // Shard number Index of the pattern lets go. Velocity in metres per second of the rules' frame.
    void Release(int32 Index, FVector3f Velocity);
    // True while anything still moves.
    bool Tick(float Seconds);

private:
    struct FWork;

    void Collect();

    TSharedPtr<FWork, ESPMode::ThreadSafe> Work;
    UE::Tasks::FTask Restoring;
    TWeakObjectPtr<UFrontRoomsBreakDust> Drawn;
    int32 Stage = 0;
    bool bAtRest = true;
};
