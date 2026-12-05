#pragma once

#include "Components/StaticMeshComponent.h"
#include "FrontRoomsPlayerPhone.h"

/** An authored prop is a dock only if it is one of Unity's usable receptacles. */
inline void RegisterFrontRoomsPhoneOutlet(UFrontRoomsPlayerPhoneComponent* Phone, FName Kit, UStaticMeshComponent& Mesh)
{
    if (!Phone) return;
    const auto Kind = UFrontRoomsPlayerPhoneComponent::OutletKindForKit(Kit);
    if (!Kind) return;

    TOptional<FTransform> Plug;
    const bool bFloor = *Kind == EFrontRoomsPhoneOutletKind::FloorBox;
    const FName Socket(bFloor ? TEXT("face_a") : TEXT("face_top"));
    if (Mesh.DoesSocketExist(Socket))
    {
        // Anchors are points. Use the authored kit basis instead of the socket's default rotation.
        Plug = Mesh.GetComponentTransform();
        Plug->SetLocation(Mesh.GetSocketLocation(Socket));
        Plug->SetScale3D(FVector::OneVector);
        if (bFloor) Plug->ConcatenateRotation(FQuat(FVector::ForwardVector, UE_HALF_PI));
    }
    Phone->RegisterOutlet(Mesh.GetFName(), *Kind, Mesh.GetComponentTransform(), Plug, &Mesh);
}
