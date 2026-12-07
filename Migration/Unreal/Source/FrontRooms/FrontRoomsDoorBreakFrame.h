#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

#include <array>

class UStaticMesh;
class UStaticMeshComponent;
class UWorld;

/** The authored impact section of an ordinary door frame. Collision stays with the map door. */
struct FFrontRoomsDoorBreakFrame final
{
    FFrontRoomsDoorBreakFrame();
    ~FFrontRoomsDoorBreakFrame();
    FFrontRoomsDoorBreakFrame(const FFrontRoomsDoorBreakFrame&) = delete;
    FFrontRoomsDoorBreakFrame& operator=(const FFrontRoomsDoorBreakFrame&) = delete;

    bool Apply(UStaticMeshComponent& IntactFrame, int32 Stage, float BurstSign);
    void UpdateLod(FVector EyeCm, float VerticalTan, float Bias);
    void Reset();

private:
    static constexpr int32 TierCount = 3;
    using FMeshes = std::array<TStrongObjectPtr<UStaticMesh>, TierCount>;

    TWeakObjectPtr<UStaticMeshComponent> Intact, Body, Insert, Teeth;
    FMeshes BodyMeshes, InsertMeshes, TeethMeshes;
    FVector LocalReferenceCm = FVector::ZeroVector;
    std::array<float, TierCount> Heights{};
    float SizeMetres = 0.f;
    float InsertSign = 1.f;
    int32 ActiveTier = INDEX_NONE;
    bool bIntactWasVisible = false;
    bool bHaveAllTiers = false;
    FDelegateHandle PostTick;

    void SelectTier(int32 Tier, bool bRebind = false);
    void RefreshView(UWorld& World);
    void UnbindView();
};
