#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace FrontRoomsStructuresKitPresentation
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

#if WITH_EDITOR
    bool BakeUnitFinishes();
#endif
}
