#pragma once

#include "FrontRoomsLandingPlacardData.h"
#include "FrontRoomsPlacardPhosphor.h"

class AFrontRoomsProceduralWorld;
class UBoxComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UTexture;

struct FFrontRoomsLandingPlacard
{
    void SetMount(int32 Floor, bool bWalkableStair, bool bLockedSheet, FIntPoint DoorCell, FVector DoorThreshold,
        const FTransform& Map);
    void Refresh(AFrontRoomsProceduralWorld& World, TFunctionRef<bool(FIntPoint)> IsLoaded);
    void Destroy(AActor& Owner);
    void TickGlow(TFunctionRef<FrontRoomsPlacardPhosphor::FSample(FIntPoint)> Query, bool bCalm, bool bCaught, float Seconds);
    bool IsAimTarget(const UPrimitiveComponent* Hit) const;
    UTexture* GetPrint() const;
    const FrontRoomsLandingPlacard::FPrint* GetPrintData() const { return PrintData.GetPtrOrNull(); }
    int32 GetFloor() const { return Floor; }
    bool IsLockedSheet() const { return bLocked; }
    bool AddReadTime(float Seconds);
    bool HasStoredPlan() const { return bStoredPlan; }

private:
    bool Build(AFrontRoomsProceduralWorld& World);
    bool ApplyPrint(AFrontRoomsProceduralWorld& World, const FString& NewLanguage);
    void SetShown(bool bShow);

    FTransform Pose;
    FIntPoint Door, Side, Across;
    FIntPoint WallChunkCell, OpeningChunkCell;
    int32 Floor = 0;
    bool bLocked = false;
    bool bRetired = false;
    bool bShown = false;
    float ReadSeconds = 0.f;
    bool bStoredPlan = false;
    FString Language;
    TOptional<FrontRoomsLandingPlacard::FPrint> PrintData;
    TWeakObjectPtr<UTexture> PrintTexture;
    TWeakObjectPtr<UStaticMeshComponent> Frame;
    TWeakObjectPtr<UStaticMeshComponent> Lens;
    TWeakObjectPtr<UBoxComponent> Aim;
    FrontRoomsPlacardPhosphor::FState Glow;
};
