#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace FrontRoomsStructuresKitTileFinish
{
    class FState
    {
    public:
        bool Build(UWorld& World);
        void Reset();
        const AActor* GetOwner() const { return Owner.Get(); }

    private:
        TWeakObjectPtr<AActor> Owner;
    };
}
