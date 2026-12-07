#pragma once

#include "CoreMinimal.h"

class AActor;
class UBoxReflectionCaptureComponent;
class ULevel;
class UMapBuildDataRegistry;

namespace FrontRoomsPoolRouteWater { enum class EKind : uint8; }

namespace FrontRoomsPoolReflection
{
    struct FVolume
    {
        FBox Bounds{ForceInit};
        FVector ProbePosition = FVector::ZeroVector;
        FrontRoomsPoolRouteWater::EKind Water;
    };

    // An isolated registry for the dynamic Scene 4 level's materialized probe volumes.
    class FBinding final
    {
    public:
        FBinding() = default;
        ~FBinding();
        FBinding(const FBinding&) = delete;
        FBinding& operator=(const FBinding&) = delete;

        bool Install(AActor& Owner, TConstArrayView<FVolume> Volumes, FString& Error);
        void Reset();
        int32 Num() const { return Captures.Num(); }

    private:
        TWeakObjectPtr<ULevel> OwnerLevel;
        TWeakObjectPtr<UMapBuildDataRegistry> Data;
        TArray<TWeakObjectPtr<UBoxReflectionCaptureComponent>> Captures;
    };
}
