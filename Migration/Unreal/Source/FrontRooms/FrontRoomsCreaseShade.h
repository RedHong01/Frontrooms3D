#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FrontRoomsCreaseShade.generated.h"

class UMaterialInstanceDynamic;
class UPostProcessComponent;

// The original darkens creases with screen-space occlusion: 35 % of the lamps' light and all of the ambient light. Nothing
// here did, so furniture, skirting boards and door frames looked pasted on. One screen pass does it for both light tiers.
UCLASS()
class UFrontRoomsCreaseShade : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    bool ShouldCreateSubsystem(UObject* Outer) const override;
    void OnWorldBeginPlay(UWorld& World) override;
    void Tick(float Seconds) override;
    TStatId GetStatId() const override;
    // The share of light a deep crease loses at the moment.
    float GetStrength() const { return Strength; }
    // Where the map's air draws, it takes the pass along, because the haze belongs in front of the darkened creases.
    UMaterialInstanceDynamic* GetSurface() const { return Strength > 0.f ? Surface : nullptr; }
    void LeaveToAir() { AirFrame = GFrameCounter; }

#if WITH_EDITOR
    static bool Generate();
#endif

protected:
    bool DoesSupportWorldType(EWorldType::Type Type) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UPostProcessComponent> Volume;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Surface;
    float Strength = 0.f, Samples = 0.f;
    uint64 AirFrame = 0;
};
