#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

/** Steel hardware of the stair doors, from Unity's FrontRoomsStairwellDresser and FrontRoomsStairShell. */
namespace FrontRoomsStairDoorHardware
{
    /** The arm's shoe stands this far off the leaf's centre line: in the shell's own frames, and on the maze's EXIT. */
    constexpr double ShellShoeCm = 6.11, ExitShoeCm = 20.11;

    /**
     * A closer with a regular arm. In the leaf's space X runs from the hinge along the leaf and +Y leaves the face
     * that is pulled (-Y when bMirrored). Frame is the fixed side: the leaf's parent, sharing its shut pose, or the
     * leaf itself for a door that never moves. The two arms follow the leaf whenever it turns.
     */
    void MountCloser(AActor& Owner, USceneComponent& Leaf, USceneComponent& Frame, bool bMirrored, double ShoeCm,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts);

    /** Three butt hinges with their knuckles on the pulled face. */
    void MountHinges(AActor& Owner, USceneComponent& Leaf, bool bMirrored, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
}
