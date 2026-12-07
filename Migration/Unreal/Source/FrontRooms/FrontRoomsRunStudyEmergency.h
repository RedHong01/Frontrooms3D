#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class USpotLightComponent;

namespace frontrooms::migration::run_recede::far_shore { class IslandAlarm; }

namespace FrontRoomsRunStudyEmergency
{
    struct FHead final
    {
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UMaterialInstanceDynamic> Lens;
        float DistanceMeters = 0.f;
        float SourceIntensity = 0.f;
    };

    struct FUnit final
    {
        TWeakObjectPtr<USceneComponent> Root;
        TWeakObjectPtr<UMaterialInstanceDynamic> Pilot;
        TStaticArray<FHead, 2> Heads;
        int32 Cell = INDEX_NONE;
    };

    class FState final
    {
    public:
        bool Build(AActor& Owner, USceneComponent& RunRoot, USceneComponent& MovingHead);
        using FHeadDrive=TFunction<float(int32,const FUnit&,const FHead&,float)>;
        void Update(float Clock, float HeadLineMeters, int32 ShownCells, int32 OpenCells, bool bReduceFlashing,
            TOptional<FVector> Eye = {},
            const frontrooms::migration::run_recede::far_shore::IslandAlarm* IslandAlarm = nullptr,
            const FHeadDrive& Drive = {});
        void Update(float Clock, float HeadLineMeters, int32 ShownCells, int32 OpenCells, bool bReduceFlashing,
            TOptional<FVector> Eye, const FHeadDrive& Drive)
        {
            Update(Clock, HeadLineMeters, ShownCells, OpenCells, bReduceFlashing, Eye, nullptr, Drive);
        }
        void StrikeCell(int32 Cell, float Clock);
        TConstArrayView<FUnit> GetUnits() const { return Units; }

    private:
        TArray<FUnit> Units;
        TStaticArray<float, 14> RevealTimes{ForceInit};
    };

#if WITH_EDITOR
    bool GenerateMaterials();
#endif
}
