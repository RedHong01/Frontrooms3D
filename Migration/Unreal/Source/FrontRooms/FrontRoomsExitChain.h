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
}
