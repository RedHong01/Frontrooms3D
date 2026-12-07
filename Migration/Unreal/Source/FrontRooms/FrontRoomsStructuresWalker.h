#pragma once

#include "FrontRoomsSliceCharacter.h"
#include "FrontRoomsStructuresWalker.generated.h"

UCLASS()
class FRONTROOMS_API AFrontRoomsStructuresWalker : public AFrontRoomsSliceCharacter
{
    GENERATED_BODY()

public:
    AFrontRoomsStructuresWalker();

protected:
    void SetupPlayerInputComponent(UInputComponent* Input) override;
    void Tick(float DeltaSeconds) override;
    void MoveForward(float Value) override;
    void MoveRight(float Value) override;
    virtual bool RouteStructuresLook(float, float) { return false; }
    virtual bool IsStructuresMotionOwned() const { return false; }

private:
    void Turn(float Value);
    void Look(float Value);

    FVector2D KeyboardAxes = FVector2D::ZeroVector;
};
