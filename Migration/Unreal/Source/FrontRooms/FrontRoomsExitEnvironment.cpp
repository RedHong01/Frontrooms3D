#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsDeskFob.h"
#include "FrontRoomsExitSignComponent.h"
#include "FrontRoomsStairDoorHardware.h"
#include "FrontRoomsStairExitPlateVisual.h"
#include "FrontRoomsStairShellMesh.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace
{
    UStaticMesh* ExitKit(const TCHAR* Kit, const TCHAR* Mesh = nullptr)
    {
        const TCHAR* MeshName = Mesh ? Mesh : Kit;
        const FString Path = FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_%s_LOD0.%s_%s_LOD0"), Kit, Kit, MeshName, Kit, MeshName);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }


    UMaterialInterface* ExitMaterial(const TCHAR* Material)
    {
        const FString Path = FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Material, Material);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    void SetExitMaterialSlot(UStaticMeshComponent& Part, FName Name, UMaterialInterface* Material)
    {
        if (!Material) return;
        const TArray<FStaticMaterial>& Slots = Part.GetStaticMesh()->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
#if WITH_EDITORONLY_DATA
            if (Slots[Index].ImportedMaterialSlotName == Name || Slots[Index].MaterialSlotName == Name)
#else
            if (Slots[Index].MaterialSlotName == Name)
#endif
                Part.SetMaterial(Index, Material);
        }
    }

    FQuat Yaw(double Degrees)
    {
        return FQuat(FVector::UpVector, FMath::DegreesToRadians(Degrees));
    }

    template <typename T>
    T* AddPart(AActor& Owner, USceneComponent& Parent, const FTransform& Pose, FFrontRoomsExitEnvironment& State)
    {
        T* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetRelativeTransform(Pose);
        State.Components.Add(Part);
        return Part;
    }

    UStaticMeshComponent* MountMesh(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, const FTransform& Pose,
        FFrontRoomsExitEnvironment& State, bool bCastShadow)
    {
        UStaticMeshComponent* Part = AddPart<UStaticMeshComponent>(Owner, Parent, Pose, State);
        Part->SetStaticMesh(&Mesh);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(bCastShadow);
        Part->RegisterComponent();
        return Part;
    }

    bool BuildStairKey(AActor& Owner, USceneComponent& Root, const FTransform& FloorKeyPose, FFrontRoomsExitEnvironment& State)
    {
        UStaticMesh* KeyMesh = ExitKit(TEXT("Kit_Key_Zone_Nickel"), TEXT("Kit_Key_Zone"));
        const bool bNickel = KeyMesh != nullptr;
        if (!KeyMesh) KeyMesh = ExitKit(TEXT("Kit_Key_Zone"));
        UStaticMesh* const RingMesh = ExitKit(TEXT("Kit_KeyRing"));
        UStaticMesh* const TagMesh = ExitKit(TEXT("Kit_KeyTag_Long_White"), TEXT("Kit_KeyTag_Long"));
        if (!KeyMesh || !RingMesh || !TagMesh) return false;

        // FrontRoomsKeyAssembly.LayHung, converted from Unity (x, y, z) metres to UE (z, x, y) cm.
        const FVector KeyRingHole(-2.65, 0.0, .05);
        const FVector RingKeyContact(0.0, -.4, -2.15);
        const FVector RingTagContact(0.0, .4, -2.13);
        const FVector RingCenter(0.0, 0.0, .12);
        const FQuat RingTurn = Yaw(120.0);
        const FQuat KeyTurn = Yaw(-30.0) * FRotationMatrix::MakeFromXZ(-FVector::UpVector, -FVector::RightVector).ToQuat();
        const FTransform KeyPose(KeyTurn,
            RingCenter + RingTurn.RotateVector(RingKeyContact) - KeyTurn.RotateVector(KeyRingHole));
        const FTransform RingPose(RingTurn, RingCenter);
        const FTransform TagPose(FQuat::Identity, RingCenter + RingTurn.RotateVector(RingTagContact), FVector(1.5));

        FBox Bounds(ForceInit);
        Bounds += KeyMesh->GetBoundingBox().TransformBy(KeyPose);
        Bounds += RingMesh->GetBoundingBox().TransformBy(RingPose);
        Bounds += TagMesh->GetBoundingBox().TransformBy(TagPose);
        if (!Bounds.IsValid || Bounds.GetSize().GetMin() <= 0.0) return false;

        USceneComponent* KeyRoot = AddPart<USceneComponent>(Owner, Root,
            FloorKeyPose.GetRelativeTransform(Root.GetComponentTransform()), State);
        KeyRoot->RegisterComponent();
        auto* KeyPart = MountMesh(Owner, *KeyRoot, *KeyMesh, KeyPose, State, false);
        if (bNickel) FrontRoomsDeskFob::DressKey(*KeyPart, true);
        auto* RingPart = MountMesh(Owner, *KeyRoot, *RingMesh, RingPose, State, false);
        auto* TagPart = MountMesh(Owner, *KeyRoot, *TagMesh, TagPose, State, false);
        FrontRoomsDeskFob::DressTag(*TagPart);
        // The station's television lights its things by the third channel. The key hangs among them.
        for (auto* Part : {KeyPart, RingPart, TagPart}) Part->SetLightingChannels(true, false, true);

        // FrontRoomsKeyAssembly.AddTrigger: posed bounds plus 2 cm, with a minimum extent.
        const FVector Size = (Bounds.GetSize() + FVector(2.0)).ComponentMax(FVector(8.0, 16.0, 12.0));
        const FTransform TargetPose(FQuat::Identity, Bounds.GetCenter());
        UBoxComponent* Target = AddPart<UBoxComponent>(Owner, *KeyRoot, TargetPose, State);
        Target->SetBoxExtent(Size * .5, false);
        Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Target->SetCollisionResponseToAllChannels(ECR_Ignore);
        Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        Target->SetGenerateOverlapEvents(false);
        Target->SetCanEverAffectNavigation(false);
        Target->SetHiddenInGame(true);
        Target->RegisterComponent();
        State.StairKeyPresentation = KeyRoot;
        State.StairKeyTarget = Target;
        return true;
    }
}

bool BuildFrontRoomsExitEnvironment(AActor& Owner, USceneComponent& Root, const TOptional<FTransform>& FloorKeyPose,
    const FTransform& ExitThresholdPose, bool bCorridorPastExit, FFrontRoomsExitEnvironment& State)
{
    DestroyFrontRoomsExitEnvironment(Owner, State);
    if ((FloorKeyPose && FloorKeyPose->ContainsNaN()) || ExitThresholdPose.ContainsNaN()) return false;

    // FrontRoomsMapWorld.MountExitSign uses the steel frame exit_sign_p socket.
    // The flat sign and the side-readable blade share the same wall-facing origin.
    const TCHAR* Kit = bCorridorPastExit ? TEXT("Kit_ExitSign_End") : TEXT("Kit_ExitSign");
    UStaticMesh* Mesh = ExitKit(Kit);
    if (!Mesh || (FloorKeyPose && !BuildStairKey(Owner, Root, *FloorKeyPose, State))) return false;

    const FTransform SignAtThreshold(Yaw(180.0), FVector(-8.0, 0.0, 218.0));
    const FTransform SignWorld = SignAtThreshold * ExitThresholdPose;
    auto* Sign = AddPart<UFrontRoomsExitSignComponent>(Owner, Root,
        SignWorld.GetRelativeTransform(Root.GetComponentTransform()), State);
    Sign->SetAuthoredKit(FName(Kit), *Mesh);
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sign->SetCanEverAffectNavigation(false);
    Sign->SetCastShadow(false);
    Sign->RegisterComponent();
    State.ExitSign = Sign;
    return true;
}

bool DressFrontRoomsExitDoor(AActor& Door, UStaticMeshComponent& FrameMesh, UStaticMeshComponent& LeafMesh,
    USceneComponent& MovingLeafRoot, FFrontRoomsExitEnvironment& State)
{
    UStaticMesh* const Frame = ExitKit(TEXT("Kit_DoorFrame_StairExit"));
    UStaticMesh* const Leaf = ExitKit(TEXT("Kit_DoorLeaf_Stair"));
    UStaticMesh* const Bar = ExitKit(TEXT("Kit_ExitDevice_Crossbar"));
    if (!Frame || !Leaf || !Bar) return false;

    // FrontRoomsStairwellDresser.KitUnder reflects the kit about its push-facing side.
    const FTransform PushFaceBasis(FQuat::Identity, FVector::ZeroVector, FVector(1.0, -1.0, 1.0));
    FrameMesh.EmptyOverrideMaterials();
    FrameMesh.SetStaticMesh(Frame);
    FrameMesh.SetRelativeTransform(PushFaceBasis);
    FrameMesh.SetCastShadow(false);
    LeafMesh.EmptyOverrideMaterials();
    LeafMesh.SetStaticMesh(Leaf);
    LeafMesh.AttachToComponent(&MovingLeafRoot, FAttachmentTransformRules::KeepRelativeTransform);
    LeafMesh.SetRelativeTransform(PushFaceBasis);
    // It stands between the two and swings into the stair: the maze's lamps light one face of it, the stair's the other.
    const auto BothSides = [](UPrimitiveComponent& Part) { Part.SetLightingChannels(true, true, false); };
    BothSides(FrameMesh);
    BothSides(LeafMesh);

    // FrontRoomsStairwellDresser.HangExitLite fits the F13 into the imported leaf's cut-out.
    // It uses the ordinary wired pane with different steel finishes on the two faces.
    if (auto* Lite = ExitKit(TEXT("Kit_DoorLite_Exit")); Lite && !LeafMesh.GetAttachChildren().ContainsByPredicate(
        [Lite](const USceneComponent* Child)
        {
            const auto* Part = Cast<UStaticMeshComponent>(Child);
            return Part && Part->GetStaticMesh() == Lite;
        }))
    {
        const FTransform LitePose(FQuat::Identity, FVector::ZeroVector, FVector(1.0, 25.0 / 22.0, 1.0));
        auto* Wired = MountMesh(Door, LeafMesh, *Lite, LitePose, State, true);
        SetExitMaterialSlot(*Wired, TEXT("Glass_Wired"), ExitMaterial(TEXT("Glass_Wired")));
        SetExitMaterialSlot(*Wired, TEXT("Door_Enamel"), ExitMaterial(TEXT("Stair_DoorSteelInside")));
        SetExitMaterialSlot(*Wired, TEXT("Painted_Metal"), ExitMaterial(TEXT("Stair_DoorSteel")));
        BothSides(*Wired);
    }

    const FName CrossbarTag(TEXT("FrontRoomsExitCrossbar"));
    if (!Door.FindComponentByTag<UStaticMeshComponent>(CrossbarTag))
    {
        const FTransform BarPose(Yaw(90.0), FVector(89.0, 2.5, 100.0));
        UStaticMeshComponent* Crossbar = MountMesh(Door, MovingLeafRoot, *Bar, BarPose, State, true);
        Crossbar->ComponentTags.Add(CrossbarTag);
        BothSides(*Crossbar);

        // The maze's face: a ten inch stainless kick plate at its foot and the stair's letter at eye height.
        FFrontRoomsStairMesh Kick;
        Kick.Box({.0258, .139, .5}, {.0016, .254, .93});
        BothSides(*Kick.Mount(Door, MovingLeafRoot, FindFrontRoomsStairSurface(TEXT("Stair_Kick")),
            TEXT("FrontRooms.Stair.KickPlate"), EFrontRoomsStairMeshUse::ThinTrim, State.Components));
        FrontRoomsStairExitPlateVisual::MountStairLetter(Door, MovingLeafRoot, State.Components);

        // The leaf is pulled from the stair: its butts and closer are on that face, the shoe on the frame's deep side.
        FrontRoomsStairDoorHardware::MountHinges(Door, MovingLeafRoot, true, State.Components);
        FrontRoomsStairDoorHardware::MountCloser(Door, MovingLeafRoot, *Door.GetRootComponent(), true,
            FrontRoomsStairDoorHardware::ExitShoeCm, State.Components);
    }
    return true;
}


bool DressFrontRoomsWalkableStairDoor(UStaticMeshComponent& FrameMesh, UStaticMeshComponent& LeafMesh,
    EFrontRoomsWalkableStairDoor Kind, FFrontRoomsExitEnvironment* ExtraArt)
{
    const bool bUpper = Kind == EFrontRoomsWalkableStairDoor::UpperSealed;
    UStaticMesh* const Frame = ExitKit(bUpper ? TEXT("Kit_DoorFrame_StairSouth") : TEXT("Kit_DoorFrame_StairNorth"));
    UStaticMesh* const Leaf = ExitKit(bUpper ? TEXT("Kit_DoorLeaf_StairWide") : TEXT("Kit_DoorLeaf_StairNorth"));
    if (!Frame || !Leaf) return false;

    UStaticMesh* const Lite = bUpper && ExtraArt ? ExitKit(TEXT("Kit_DoorLite_Exit")) : nullptr;
    UStaticMesh* const Rose = !bUpper && ExtraArt ? ExitKit(TEXT("Kit_Lock_Rose")) : nullptr;
    UStaticMesh* const Lever = !bUpper && ExtraArt ? ExitKit(TEXT("Kit_Lock_Lever")) : nullptr;
    AActor* const Owner = LeafMesh.GetOwner();
    if (ExtraArt && (!Owner || (bUpper ? !Lite : (!Rose || !Lever)))) return false;

    // FrontRoomsStairShell's seal and the vestibule's doors are mirrored about the swing face. The far door keeps its authored hand.
    const bool bPushed = Kind == EFrontRoomsWalkableStairDoor::VestibuleNorth;
    const FVector Hand(1.0, bUpper || bPushed ? -1.0 : 1.0, 1.0);
    FrameMesh.EmptyOverrideMaterials();
    FrameMesh.SetStaticMesh(Frame);
    FrameMesh.SetRelativeScale3D(Hand);
    LeafMesh.EmptyOverrideMaterials();
    LeafMesh.SetStaticMesh(Leaf);
    LeafMesh.SetRelativeScale3D(Hand);
    if (!ExtraArt) return true;

    const FName DetailTag(TEXT("FrontRoomsWalkableStairDoorDetail"));
    // The vestibule's lever is not mirrored with its leaf: it hangs on the hinge beside it.
    USceneComponent& LeverSide = bPushed && LeafMesh.GetAttachParent() ? *LeafMesh.GetAttachParent() : LeafMesh;
    const bool bAlreadyDressed = LeverSide.GetAttachChildren().ContainsByPredicate([&](const USceneComponent* Part)
        { return Part && Part->ComponentHasTag(DetailTag); });
    if (bAlreadyDressed) return true;

    if (bUpper)
    {
        // The shell uses the constant dark wired lite, with its trim in inside steel on both faces.
        const FTransform LitePose(FQuat::Identity, FVector::ZeroVector, FVector(1.0, 25.0 / 22.0, 1.0));
        UStaticMeshComponent* Wired = MountMesh(*Owner, LeafMesh, *Lite, LitePose, *ExtraArt, true);
        Wired->ComponentTags.Add(DetailTag);
        Wired->SetLightingChannels(false, true, false);
        UMaterialInterface* const Glass = ExitMaterial(TEXT("Glass_WiredDark"));
        UMaterialInterface* const Inside = ExitMaterial(TEXT("Stair_DoorSteelInside"));
        SetExitMaterialSlot(*Wired, TEXT("Glass_Wired"), Glass);
        SetExitMaterialSlot(*Wired, TEXT("Door_Enamel"), Inside);
        SetExitMaterialSlot(*Wired, TEXT("Painted_Metal"), Inside);
    }
    else
    {
        // Far door lever trim is on both faces, at the source 0.968m height and 0.92m latch offset.
        // The vestibule's north door has it on the stair face only.
        const FQuat OuterFlip(FVector::ForwardVector, UE_PI);
        for (const int32 Side : {1, -1})
        {
            if (bPushed && Side < 0) break;
            const FQuat Turn = Side > 0 ? Yaw(90.0) : Yaw(-90.0) * OuterFlip;
            const FTransform RosePose(Turn, FVector(92.0, Side * 2.5, 96.8));
            UStaticMeshComponent* LeverRose = MountMesh(*Owner, LeverSide, *Rose, RosePose, *ExtraArt, true);
            LeverRose->ComponentTags.Add(DetailTag);
            const FTransform LeverOnRose(FQuat::Identity, FVector(1.0, 0.0, 0.0));
            UStaticMeshComponent* LeverPart = MountMesh(*Owner, *LeverRose, *Lever, LeverOnRose, *ExtraArt, true);
            if (Side > 0 && !bPushed) ExtraArt->StairPullLever = LeverPart;
        }
    }
    return true;
}


void DestroyFrontRoomsExitEnvironment(AActor& Owner, FFrontRoomsExitEnvironment& State)
{
    for (int32 Index = State.Components.Num() - 1; Index >= 0; --Index)
    {
        if (USceneComponent* Component = State.Components[Index].Get())
        {
            AActor* ComponentOwner = Component->GetOwner();
            (ComponentOwner ? *ComponentOwner : Owner).RemoveInstanceComponent(Component);
            Component->DestroyComponent();
        }
    }
    State = {};
}
