#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;

struct FFrontRoomsOpeningEntrance
{
    // FrontRoomsRoomStream's terminal double-door opening in centimetres.
    static constexpr double Width = 240.0;
    static constexpr double Head = 266.0;

    bool Build(AActor& Owner, USceneComponent& Root, FVector Centre, bool bTerminal = true);
    void PoseStreamDoor(float InProgress, float Swing);
    void Update(FVector LocalFeet, float DeltaSeconds);
    void Destroy(AActor& Owner);
    bool IsPassable() const { return Progress >= 0.57f; }
    bool HasStartedOpening() const { return bOpening; }
    bool IsLightGateOpen() const { return Progress > 0.f || (bOpening && !bSealing); }
    bool IsSealed() const { return bSealing && Progress <= 0; }

private:
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    TWeakObjectPtr<USceneComponent> Hinge[2];
    FVector Centre = FVector::ZeroVector;
    FVector PreviousFeet = FVector::ZeroVector;
    float Progress = 0;
    bool bHasPrevious = false;
    bool bOpening = false;
    bool bSealing = false;
};
