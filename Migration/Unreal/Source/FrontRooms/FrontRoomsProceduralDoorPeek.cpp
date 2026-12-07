#include "FrontRoomsDoorPeek.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStreamedDoor.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"

bool AFrontRoomsProceduralWorld::CanPeekDoor(const AFrontRoomsStreamedDoor& Door) const
{
    const auto Edge=Door.GetEdgeKey();
    const FIntPoint Other=Edge.Cell+(Edge.bNorth ? FIntPoint(0,1) : FIntPoint(1,0));
    FTransform Leaf;
    return FindLoadedDoor(Edge)==&Door && !Door.IsBroken() && !Door.IsLogicallyOpen() && !Door.IsRelayAjar() &&
        Door.GetDoorMotion()==EFrontRoomsDoorMotion::Rest && FMath::Abs(Door.GetDoorOpenAngle())<=2.f &&
        GetRelayBreakingDoor()!=&Door && Door.GetOrdinaryPeekLeaf(Leaf) &&
        LoadedChunkSnapshot(Edge.Cell) && LoadedChunkSnapshot(Other);
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralWorld::FindDoorPeek(FVector Eye,FVector Forward,double MaxDistance,
    const AFrontRoomsStreamedDoor* StickyDoor,FrontRoomsDoorPeek::FFrame* OutFrame) const
{
    AFrontRoomsStreamedDoor* Best=nullptr;
    double BestDistance=MaxDistance;
    for (const auto& Entry:LoadedDoors)
    {
        auto* Door=Entry.Value.Get();
        if (!Door || FVector::DistSquared(Eye,Door->GetVisualPivotWorldLocation())>FMath::Square(245.) ||
            !CanPeekDoor(*Door)) continue;
        FrontRoomsDoorPeek::FFrame Frame;
        double Distance;
        if (!Door->GetOrdinaryPeekLeaf(Frame.Leaf) || !Frame.Hit(Eye,Forward,BestDistance,Door==StickyDoor,Distance)) continue;
        if (Best && Distance>=BestDistance) continue;
        Best=Door;
        BestDistance=Distance;
        if (OutFrame) *OutFrame=Frame;
    }
    return Best;
}

AFrontRoomsStreamedDoor* AFrontRoomsProceduralPreviewCharacter::AimDoorPeek(const AFrontRoomsProceduralWorld& Runtime,
    FVector Eye,FVector Forward,const FHitResult& Solid,FrontRoomsDoorPeek::FFrame* OutFrame) const
{
    const auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>();
    if (!Mode || Mode->IsAtTitle() || Mode->IsCampaignPaused() || Runtime.IsRelayCaught() ||
        Runtime.IsVestibuleMovementHeld() || ActiveVault || WindowGlassShot.IsPresenting() || AimingWindow.IsValid() || LostRead ||
        IsReadingCharger() || PhoneVisuals->IsReaderOpen() || Runtime.GetPhone()->IsRaised() ||
        Runtime.GetReception()->IsCloseUpOpen() || Runtime.GetReception()->IsUnlockInProgress() ||
        Runtime.GetExitInteraction()->IsUnlockInProgress()) return nullptr;
    const double Reach=Solid.bBlockingHit ? Solid.Distance+2. : AFrontRoomsStreamedDoor::Reach;
    return Runtime.FindDoorPeek(Eye,Forward,Reach,AimedPeek.Get(),OutFrame);
}

bool AFrontRoomsProceduralPreviewCharacter::BeginDoorPeek(AFrontRoomsProceduralWorld& Runtime,
    FVector AimOrigin,FVector AimForward,const FHitResult& Solid)
{
    FrontRoomsDoorPeek::FFrame Frame;
    auto* Door=AimDoorPeek(Runtime,AimOrigin,AimForward,Solid,&Frame);
    if (!Door) return false;
    // A short cooldown swallows a fresh close-up request without turning the aimed door into an open action.
    if (!DoorPeek.CanStart()) return true;
    const auto* Motion=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    DoorPeek.Begin(*Door,Frame,FrontRoomsCamera->GetComponentLocation(),FrontRoomsCamera->GetComponentRotation(),
        Motion ? Motion->GetFloat() : 1.f);
    GetCharacterMovement()->StopMovementImmediately();
    ClearWindowUse();
    Runtime.ResetBodyDoorStep();
    PullDoor.Reset();
    return true;
}

TOptional<FVector> AFrontRoomsProceduralPreviewCharacter::GetDoorPeekEye() const
{
    return DoorPeek.Eye(FrontRoomsCamera->GetComponentLocation());
}
