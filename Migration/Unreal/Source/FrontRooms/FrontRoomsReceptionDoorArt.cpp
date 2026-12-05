#include "FrontRoomsStreamedDoor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"

namespace
{
    using namespace frontrooms::migration::reception_door;

    UStaticMesh* Kit(const TCHAR* Name)
    {
        const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Object, *Object);
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn));
    }

    FVector Anchor(const UStaticMesh& Mesh, FName Name, FVector SourceFallback)
    {
        if (const auto* Socket = Mesh.FindSocket(Name)) return Socket->RelativeLocation;
        return SourceFallback;
    }

    UMaterialInterface* Surface(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn));
    }

    void SwapSlot(UStaticMeshComponent& Component, FName Name, UMaterialInterface* Replacement)
    {
        if (!Component.GetStaticMesh() || !Replacement) return;
        const FName Profile(FString(TEXT("M_")) + Name.ToString());
        const auto& Slots = Component.GetStaticMesh()->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            const auto& Slot = Slots[Index];
            if (Slot.MaterialSlotName == Name || Slot.ImportedMaterialSlotName == Name
                || (Slot.MaterialInterface && Slot.MaterialInterface->GetFName() == Profile))
                Component.SetMaterial(Index, Replacement);
        }
    }

    void DressFinish(UStaticMeshComponent& Component, bool bLeaf)
    {
        SwapSlot(Component, TEXT("Prop_Chrome"), Surface(TEXT("Prop_ChromeSatin")));
        if (bLeaf) SwapSlot(Component, TEXT("Prop_Aluminium"), Surface(TEXT("Prop_StainlessSatin")));
        SwapSlot(Component, TEXT("Glass_WiredBalanced"), Surface(TEXT("Glass_WiredBalanced")));
    }
}

bool AFrontRoomsStreamedDoor::InitializeReceptionAppearance()
{
    using namespace frontrooms::migration::reception_door;
    const bool bTall = IsTall(OpeningTopCm);
    const bool bFaceP = DressedHandP(ReceptionFace);
    const TCHAR* FrameName = bTall ? TEXT("Kit_DoorFrame_SteelTall_DA") : TEXT("Kit_DoorFrame_Steel_DA");
    const TCHAR* LeafName = bTall
        ? (bFaceP ? TEXT("Kit_DoorLeaf_ReceptionTallP_DA") : TEXT("Kit_DoorLeaf_ReceptionTall_DA"))
        : (bFaceP ? TEXT("Kit_DoorLeaf_ReceptionP_DA") : TEXT("Kit_DoorLeaf_Reception_DA"));
    UStaticMesh* FrameAsset = Kit(FrameName);
    UStaticMesh* LeafAsset = Kit(LeafName);
    if (!FrameAsset || !LeafAsset) return false;

    auto* Rose = Kit(TEXT("Kit_Lock_Rose"));
    auto* Lever = Kit(TEXT("Kit_Lock_Lever"));
    auto* Latch = Kit(TEXT("Kit_Lock_Latchbolt_Mortise_DA"));
    auto* Strike = Kit(TEXT("Kit_Lock_StrikeMortise_DA"));
    auto* Deadbolt = Kit(TEXT("Kit_Lock_Deadbolt"));
    auto* Cylinder = Kit(TEXT("Kit_Lock_CylinderRound"));
    auto* Plug = Kit(TEXT("Kit_Lock_Plug"));
    if (!Rose || !Lever || !Latch || !Strike || !Deadbolt || (ReceptionFace != Face::None && (!Cylinder || !Plug)))
        return false;

    const FVector Pivot = Anchor(*LeafAsset, TEXT("pivot_axis"), FVector(3.6, 0., 0.));
    VisualHinge->SetRelativeLocation(Pivot);
    LeafMesh->SetRelativeLocation(-Pivot);
    LeafMesh->SetRelativeScale3D(FVector::OneVector);
    LeafMesh->SetStaticMesh(LeafAsset);
    LeafMesh->ComponentTags.AddUnique(TEXT("FrontRooms.Reception.LightDoor"));
    FrameMesh->SetStaticMesh(FrameAsset);
    DressFinish(*FrameMesh, false);
    DressFinish(*LeafMesh, true);
    // The mesh contains the authentic lite; its separate material leaves the solid leaf collision unchanged.
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const double Sign = Side == 0 ? 1. : -1.;
        const FRotator Turn(0., Sign * 90., 0.);
        const FVector RoseAt = Anchor(*LeafAsset, Side == 0 ? FName(TEXT("rose_s")) : FName(TEXT("rose_p")),
            FVector(92., Sign * 2.2, 93.65));
        RoseMeshes[Side]->SetStaticMesh(Rose);
        RoseMeshes[Side]->SetRelativeTransform(FTransform(Turn, RoseAt, FVector(1., Sign, 1.)));
        LeverMeshes[Side]->SetStaticMesh(Lever);
        LeverMeshes[Side]->SetRelativeTransform(FTransform(Turn, RoseAt + FVector(0., Sign, 0.), FVector(1., Sign, 1.)));
        DressFinish(*RoseMeshes[Side], true);
        DressFinish(*LeverMeshes[Side], true);
    }

    const auto Mount = [&](FName Name, UStaticMesh& Asset, USceneComponent& Parent, FVector At, FRotator Rotation, bool bHardware = true)
    {
        auto* Part = NewObject<UStaticMeshComponent>(this, Name, RF_Transient);
        AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetStaticMesh(&Asset);
        Part->SetRelativeLocationAndRotation(At, Rotation);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        if (bHardware) DressFinish(*Part, true);
        else Part->SetCastShadow(false);
        Part->RegisterComponent();
        return Part;
    };
    const FVector LatchAt = Anchor(*LeafAsset, TEXT("latchbolt"), FVector(99.5, 0., 93.65));
    ReceptionBoltAt = Anchor(*LeafAsset, TEXT("deadbolt"), FVector(99.5, 0., 100.));
    Mount(TEXT("ReceptionMortiseLatch"), *Latch, *LeafMesh, LatchAt, FRotator::ZeroRotator);
    ReceptionDeadbolt = Mount(TEXT("ReceptionDeadbolt"), *Deadbolt, *LeafMesh, ReceptionBoltAt, FRotator::ZeroRotator);
    Mount(TEXT("ReceptionMortiseStrike"), *Strike, *FrameMesh,
        Anchor(*FrameAsset, TEXT("strike"), FVector(99.8, 0., 96.8)), FRotator(0., 180., 0.));
    if (ReceptionFace != Face::None)
    {
        const double Sign = ReceptionFace == Face::S ? 1. : -1.;
        const FRotator Turn(0., Sign * 90., 0.);
        const FVector Keyhole = Anchor(*LeafAsset, Sign > 0. ? FName(TEXT("cylinder_s")) : FName(TEXT("cylinder_p")),
            FVector(92., Sign * 2.2, 100.)) + FVector(0., Sign * PlugCollarCm, 0.);
        Mount(TEXT("ReceptionLockCylinder"), *Cylinder, *LeafMesh, Keyhole, Turn);
        ReceptionPlug = Mount(TEXT("ReceptionLockPlug"), *Plug, *LeafMesh, Keyhole, Turn);
        ReceptionPlugRest = Turn.Quaternion();
    }
    // StationTrim.BuildDoorOpenings: the guards cover the stationary casing arrises, on the station face only.
    // For both canonical reception edges face S means the original south/west jamb is the current hinge.
    if (ReceptionFace != Face::None)
        if (auto* Guard = Kit(TEXT("Kit_DoorGuard_FrameDA")))
        {
            const bool bFirstAtHinge = ReceptionFace == Face::S;
            const double Side = bFirstAtHinge ? 1. : -1.;
            const FQuat Outward = FRotator(0., Side * 90., 0.).Quaternion();
            const FQuat Inverted = Outward * FQuat(FVector::ForwardVector, UE_PI);
            constexpr double LiningCm = .2;
            constexpr double OtherJambCm = 99.8;
            constexpr double FrameFaceCm = 9.11;
            constexpr double HeightCm = 71.;
            Mount(TEXT("ReceptionGuardA"), *Guard, *FrameMesh,
                FVector(bFirstAtHinge ? LiningCm : OtherJambCm, Side * FrameFaceCm, HeightCm), Outward.Rotator(), false);
            Mount(TEXT("ReceptionGuardB"), *Guard, *FrameMesh,
                FVector(bFirstAtHinge ? OtherJambCm : LiningCm, Side * FrameFaceCm, HeightCm), Inverted.Rotator(), false);
        }
    return true;
}

bool AFrontRoomsStreamedDoor::GetReceptionKeyhole(FTransform& Out) const
{
    if (!ReceptionPlug) return false;
    Out = ReceptionPlug->GetComponentTransform();
    return true;
}

void AFrontRoomsStreamedDoor::SetReceptionLockPose(float PlugDegrees, float BoltDrawn)
{
    using namespace frontrooms::migration::reception_door;
    if (ReceptionPlug)
    {
        const float Sign = ReceptionFace == Face::S ? 1.f : -1.f;
        ReceptionPlug->SetRelativeRotation(ReceptionPlugRest *
            FQuat(-FVector::ForwardVector, FMath::DegreesToRadians(Sign * PlugDegrees)));
    }
    if (ReceptionDeadbolt)
        ReceptionDeadbolt->SetRelativeLocation(ReceptionBoltAt - FVector(DeadboltTravelCm * FMath::Clamp(BoltDrawn, 0.f, 1.f), 0., 0.));
}

bool AFrontRoomsStreamedDoor::PassesReceptionPlayerSight(FVector WorldPoint) const
{
    using namespace frontrooms::migration::reception_door;
    if (DoorFinish != EFrontRoomsDoorFinish::Reception || !bHasAuthoredAppearance) return false;
    const auto* SurfaceMesh = BrokenBody->IsVisible() && BrokenBody->GetStaticMesh() ? BrokenBody.Get() : LeafMesh.Get();
    const FVector Local = SurfaceMesh->GetComponentTransform().InverseTransformPosition(WorldPoint);
    return GlassRect(OpeningTopCm).PassesPlayerSight(Local.X, Local.Z);
}
