#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USceneComponent;
class UTexture2D;
class UTexture2DArray;

namespace FrontRoomsPoolRoute { struct FPlan; }
namespace FrontRoomsPoolNicheScene { struct FFixture; }

namespace FrontRoomsPoolNicheThrow
{
    struct FBody
    {
        int32 Room = INDEX_NONE;
        FBox2D Water{ForceInit};
        FBox2D RoomBounds{ForceInit};
        double Height = 0.;
        double Ceiling = 0.;
    };

    TArray<FBody> PlanBodies(const FrontRoomsPoolRoute::FPlan& Pool);

    class FState final
    {
    public:
        FState();
        ~FState();
        FState(const FState&) = delete;
        FState& operator=(const FState&) = delete;

        bool Build(USceneComponent& Root, const FrontRoomsPoolRoute::FPlan& Pool);
        void Tick(float DeltaSeconds, bool bReduceMotion, TOptional<FVector> Listener,
            TConstArrayView<FrontRoomsPoolNicheScene::FFixture> Fixtures);
        void Reset();

    private:
        TArray<FBody> Bodies;
        TWeakObjectPtr<USceneComponent> Anchor;
        TWeakObjectPtr<UPostProcessComponent> Volume;
        TWeakObjectPtr<UMaterialInstanceDynamic> Surface;
        TWeakObjectPtr<UTexture2DArray> Caustic;
        TStrongObjectPtr<UTexture2D> Data;
        double Clock = 0.;
    };

#if WITH_EDITOR
    bool Generate();
#endif
}
