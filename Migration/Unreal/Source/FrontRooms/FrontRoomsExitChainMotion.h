#pragma once

#include "Components/ActorComponent.h"
#include "FrontRoomsExitChainMotion.generated.h"

class UDynamicMeshComponent;
class USceneComponent;
class UStaticMeshComponent;

UCLASS(NotBlueprintable)
class UFrontRoomsExitChainMotion : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsExitChainMotion();
    ~UFrontRoomsExitChainMotion() override;

    void Bind(USceneComponent& ShutFrame, USceneComponent& MovingLeaf, USceneComponent& Locked,
        USceneComponent& Released, UStaticMeshComponent& StaticChain, USceneComponent& Padlock,
        USceneComponent& Shackle, USceneComponent& Plug, bool bLocked);
    void SetLocked(bool bLocked);
    void BeginTurn();
    void UpdateTurn(float Clock);
    void FinishTurn(bool bCommitted, bool bReset);

    bool IsPlaying() const;
    const USceneComponent* GetPlug() const;

protected:
    void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    struct FState;
    struct FStateDeleter { void operator()(FState* Value) const; };
    TUniquePtr<FState, FStateDeleter> State;
    void ApplyRest();
    void PoseCut();
};
