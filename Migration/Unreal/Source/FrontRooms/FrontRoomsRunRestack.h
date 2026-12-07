#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsRunRecedeState.hpp"

class AActor;
class USceneComponent;

class FFrontRoomsRunRestack
{
public:
    using FCueSink = TFunctionRef<void(frontrooms::migration::run_recede::Cue, int32, FVector)>;

    FFrontRoomsRunRestack() = default;
    ~FFrontRoomsRunRestack();

    bool Build(AActor& Owner, USceneComponent& Head, bool bPhoneStrips);
    bool Sample(const frontrooms::migration::run_recede::Motion& Motion, FVector Eye, FCueSink Sink);
    bool Sample(const frontrooms::migration::run_recede::Step* Step,
        const frontrooms::migration::run_recede::Pose& Pose,FVector Eye,FCueSink Sink);
    void ClearPose();
    void Reset();
    bool IsVisible() const;
    int32 NumPieces() const;

private:
    struct FRuntime;
    TSharedPtr<FRuntime> Runtime;
};
