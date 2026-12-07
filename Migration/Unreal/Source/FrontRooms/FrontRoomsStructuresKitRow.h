#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStructuresKitRow.hpp"

class UWorld;

namespace FrontRoomsStructuresKitRow
{
    namespace Source=frontrooms::migration::kit_row;
    inline constexpr const TCHAR* MapPackage=TEXT("/Game/FrontRooms/UnityMapped/Structures_KitRow");

    FVector ToWorld(Source::Point Local);
    Source::Point ToLocal(const FVector& WorldPosition);
    bool ValidateSourceMaterials();

    class FScene
    {
    public:
        bool Build(UWorld& World);
        void Reset();
        bool IsBuilt() const { return Owner.IsValid(); }
        const AActor* GetOwner() const { return Owner.Get(); }

    private:
        TWeakObjectPtr<AActor> Owner;
    };
}