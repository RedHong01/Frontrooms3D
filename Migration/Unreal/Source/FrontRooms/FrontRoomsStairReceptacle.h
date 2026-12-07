#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;
class UFrontRoomsPlayerPhoneComponent;

struct FFrontRoomsStairReceptacle
{
    static constexpr double CentreHeightCm = 46.;

    bool Build(AActor& Owner, USceneComponent& Parent, FVector Location, double CeilingCm,
        bool bDock, TArray<TWeakObjectPtr<USceneComponent>>& Parts);
    void SetDocking(bool bDock);

private:
    TWeakObjectPtr<UStaticMeshComponent> Outlet;
    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> Phone;
    FName OutletKey;
    FVector FaceTop = FVector::ZeroVector;
    bool bHandyBox = false;
};
