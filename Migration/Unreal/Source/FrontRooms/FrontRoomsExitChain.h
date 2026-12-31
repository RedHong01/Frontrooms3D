#pragma once

class AActor;
class USceneComponent;

namespace FrontRoomsExitChain
{
    bool Attach(AActor& Door, USceneComponent& ShutFrame, USceneComponent& MovingLeaf, bool bLocked);
    void SetLocked(AActor& Door, bool bLocked);
    void BeginTurn(AActor& Door);
    void UpdateTurn(AActor& Door, float Clock);
    void FinishTurn(AActor& Door, bool bCommitted, bool bReset);
    /** The plug of the padlock that a turn moves: the key goes in along its up. */
    const USceneComponent* Plug(const AActor& Door);
}
