#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

namespace FrontRoomsStructuresWellDeckDrains
{
    inline constexpr int32 DetailLevels = 3;
    inline constexpr int32 Count = 2;

    struct FFixture
    {
        FVector LocalFloor = FVector::ZeroVector;
        FVector RenderCentre = FVector::ZeroVector;
        TStaticArray<TWeakObjectPtr<UStaticMeshComponent>, DetailLevels> Draws;
        int32 ActiveDetail = INDEX_NONE;
    };

    class FState
    {
    public:
        bool Build(AActor& Owner, USceneComponent& Root, bool bToday);
        void SetToday(bool bToday);
        void Update(const FVector& Eye);
        const TArray<FFixture>& Fixtures() const { return Drains; }

    private:
        TArray<FFixture> Drains;
        bool bShow = false;
    };
}
