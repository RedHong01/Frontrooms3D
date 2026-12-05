#include "FrontRoomsStreamedDoor.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "FrontRoomsDoorBreachLight.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsExitChain.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

namespace
{
    using FrontRoomsSurfaceBinding::PrepareMeshForDraw;

    constexpr float RelayJoltSeconds = .12f;

    // FrontRoomsModuleUnits / FrontRoomsMapWorld (metres converted to centimetres).
    constexpr float LeafWidth = 98.0f;
    constexpr float LeafLength = 99.0f;
    constexpr float LeafHeight = 208.0f;
    constexpr float LeafHalfThickness = 2.5f;
    constexpr float PlayerClearance = 34.0f;
    constexpr float BodyReach = 35.5f;
    constexpr float LatchAngle = 0.5f;
    constexpr float MaxAngleStep = 40.0f;
    constexpr float LeverSeconds = 0.10f;
    constexpr float MinSwingSeconds = 0.10f;
    constexpr float EaseSeconds = 0.55f;
    constexpr float FastSeconds = 0.30f;
    constexpr float BargeLead = 0.035f;

    UStaticMesh* FindDoorMesh(const TCHAR* Kit, const TCHAR* LodName = nullptr)
    {
        const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Kit, LodName ? LodName : Kit);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Kit, *Object, *Object);
        return ConstructorHelpers::FObjectFinderOptional<UStaticMesh>(*Path, LOAD_NoWarn).Get();
    }


    void OverrideDoorSlot(UStaticMeshComponent& Part, FName Name, UMaterialInterface* Material)
    {
        if (!Part.GetStaticMesh() || !Material) return;
        const FName BoundName(*FString::Printf(TEXT("M_%s"), *Name.ToString()));
        const TArray<FStaticMaterial>& Slots = Part.GetStaticMesh()->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            const FStaticMaterial& Slot = Slots[Index];
            if (Slot.MaterialSlotName == Name || (Slot.MaterialInterface && Slot.MaterialInterface->GetFName() == BoundName))
            {
                Part.SetMaterial(Index, FrontRoomsSurfaceBinding::PrepareForDraw(Material));
            }
        }
    }

    FVector DoorSocket(const UStaticMesh& Mesh, FName Name, FVector Fallback)
    {
        const UStaticMeshSocket* Socket = Mesh.FindSocket(Name);
        return Socket ? Socket->RelativeLocation : Fallback;
    }

    float ShutShare(float Phase, bool bFast)
    {
        // FrontRoomsDoorSwing.ShutShare; NaturalDoorSwing is enabled in Unity.
        const float P = FMath::Clamp(Phase, 0.0f, 1.0f);
        const float Arrival = bFast ? 1.0f : 0.45f;
        return P * (Arrival + P * (3.0f - 2.0f * Arrival + P * (Arrival - 2.0f)));
    }

    float ShutPhase(float Angle, bool bFast)
    {
        float Low = 0.0f, High = 1.0f;
        const float Share = FMath::Clamp(Angle / AFrontRoomsStreamedDoor::StopDegrees, 0.0f, 1.0f);
        for (int32 Step = 0; Step < 26; ++Step)
        {
            const float Mid = (Low + High) * 0.5f;
            if (ShutShare(Mid, bFast) < Share) Low = Mid;
            else High = Mid;
        }
        return (Low + High) * 0.5f;
    }

    float Restitution(float Speed)
    {
        return 0.42f / (1.0f + FMath::Max(0.0f, Speed) / 1200.0f);
    }

    float MapBounce(float ImpactSpeed, float Seconds, bool& bRest)
    {
        // FrontRoomsDoorSwing.MapStop and Bounce, in degrees and seconds.
        bRest = ImpactSpeed <= 0.0f;
        if (bRest || Seconds <= 0.0f) return 0.0f;
        float Speed = Restitution(ImpactSpeed) * ImpactSpeed;
        for (int32 Bounce = 0; Bounce < 8 && Speed >= 40.0f; ++Bounce)
        {
            const float Limit = FMath::Max(1.0f, Speed * Speed / (2.0f * 470.0f * 7.0f));
            const float Up = 470.0f * Limit, Down = 290.0f * Limit;
            const float Rise = Speed / Up;
            const float Height = Speed * Speed / (2.0f * Up);
            const float Fall = FMath::Sqrt(2.0f * Height / Down);
            if (Seconds < Rise) return Speed * Seconds - 0.5f * Up * Seconds * Seconds;
            if (Seconds < Rise + Fall)
            {
                const float Falling = Seconds - Rise;
                return Height - 0.5f * Down * Falling * Falling;
            }
            Seconds -= Rise + Fall;
            Speed = Restitution(Down * Fall) * Down * Fall;
        }
        bRest = true;
        return 0.0f;
    }
}

AFrontRoomsStreamedDoor::AFrontRoomsStreamedDoor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    USceneComponent* Frame = CreateDefaultSubobject<USceneComponent>(TEXT("Frame"));
    SetRootComponent(Frame);
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
    Hinge->SetupAttachment(Frame);

    const FVector LeafCenter(50.0, 0.0, LeafHeight * 0.5);
    const FVector LeafSize(LeafWidth, LeafHalfThickness * 2.0, LeafHeight);
    LeafCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("LeafCollision"));
    LeafCollision->SetupAttachment(Hinge);
    LeafCollision->SetRelativeLocation(LeafCenter);
    LeafCollision->InitBoxExtent(LeafSize * 0.5);
    LeafCollision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    LeafCollision->SetCanEverAffectNavigation(false);

    FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameMesh"));
    FrameMesh->SetupAttachment(Frame);
    FrameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FrameMesh->SetCanEverAffectNavigation(false);

    VisualHinge = CreateDefaultSubobject<USceneComponent>(TEXT("VisualHinge"));
    VisualHinge->SetupAttachment(Frame);
    VisualLeafMotion = CreateDefaultSubobject<USceneComponent>(TEXT("VisualLeafMotion"));
    VisualLeafMotion->SetupAttachment(VisualHinge);
    LeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeafMesh"));
    LeafMesh->SetupAttachment(VisualLeafMotion);
    LeafMesh->SetRelativeLocation(LeafCenter);
    LeafMesh->SetRelativeScale3D(LeafSize / 100.0);
    LeafMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LeafMesh->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    LeafMesh->SetStaticMesh(Cube.Object);

    const auto MakeVisualPart = [this](FName Name)
    {
        UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(LeafMesh);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        return Part;
    };
    LouvreMesh = MakeVisualPart(TEXT("LeafLouvre"));
    LouvreMesh->SetVisibility(false);
    BrokenBody = MakeVisualPart(TEXT("DamagedBody"));
    BrokenCassette = MakeVisualPart(TEXT("DamageCassette"));
    BrokenArmor = MakeVisualPart(TEXT("DamagedArmor"));
    BrokenBody->SetupAttachment(VisualLeafMotion);
    BrokenCassette->SetupAttachment(VisualLeafMotion);
    BrokenArmor->SetupAttachment(VisualLeafMotion);
    BrokenDoorLeak = MakeVisualPart(TEXT("DoorLeakCard"));
    BrokenDoorLeak->SetupAttachment(VisualLeafMotion);
    BrokenDoorLeak->SetCastShadow(false);
    BrokenDoorLeak->SetVisibility(false);
    RoseMeshes = { MakeVisualPart(TEXT("RoseS")), MakeVisualPart(TEXT("RoseP")) };
    LeverMeshes = { MakeVisualPart(TEXT("LeverS")), MakeVisualPart(TEXT("LeverP")) };
    KickPlateMeshes = { MakeVisualPart(TEXT("KickPlateS")), MakeVisualPart(TEXT("KickPlateP")) };

    // FrontRoomsInteractableKit.DoorParts.Rows: free Lobby L0-F and Office OF-F.
    static UStaticMesh* const Veneer = FindDoorMesh(TEXT("Kit_DoorLeaf_Veneer_DA"));
    static UStaticMesh* const SteelLouvre = FindDoorMesh(TEXT("Kit_DoorLeaf_SteelLouvre_DA"));
    static UStaticMesh* const Louvre = FindDoorMesh(TEXT("Kit_DoorLouvre_F12"));
    static UStaticMesh* const Wood = FindDoorMesh(TEXT("Kit_DoorFrame_Wood_DA"));
    static UStaticMesh* const Steel = FindDoorMesh(TEXT("Kit_DoorFrame_Steel_DA"));
    static UStaticMesh* const BrassRose = FindDoorMesh(TEXT("Kit_Lock_Rose_Brass"), TEXT("Kit_Lock_Rose"));
    static UStaticMesh* const BrassLever = FindDoorMesh(TEXT("Kit_Lock_Lever_Brass"), TEXT("Kit_Lock_Lever"));
    static UStaticMesh* const ChromeRose = FindDoorMesh(TEXT("Kit_Lock_Rose"));
    static UStaticMesh* const ChromeLever = FindDoorMesh(TEXT("Kit_Lock_Lever"));
    static UStaticMesh* const PlateS = FindDoorMesh(TEXT("Kit_DoorKickPlate_Map"));
    static UStaticMesh* const PlateP = FindDoorMesh(TEXT("Kit_DoorKickPlate_Map_B"), TEXT("Kit_DoorKickPlate_Map"));
    VeneerLeafAsset = Veneer;
    BackOfHouseLeafAsset = SteelLouvre;
    LouvreAsset = Louvre;
    WoodFrameAsset = Wood;
    SteelFrameAsset = Steel;
    FreeDoorHardware = { BrassRose, BrassLever, ChromeRose, ChromeLever, PlateS, PlateP };

    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> FrameFinish(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_Frame.M_Door_Frame"), LOAD_NoWarn);
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> OfficeFinish(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_Veneer_OfficeMap.M_Door_Veneer_OfficeMap"), LOAD_NoWarn);
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> SatinChrome(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_ChromeSatin.M_Prop_ChromeSatin"), LOAD_NoWarn);
    static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> LouvrePaint(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_BackOfHouse.M_Door_BackOfHouse"), LOAD_NoWarn);
    LouvreFinish = LouvrePaint.Get();
    DoorFrameFinish = FrameFinish.Get();
    OfficeVeneerFinish = OfficeFinish.Get();
    SatinChromeFinish = SatinChrome.Get();
}

void AFrontRoomsStreamedDoor::InitializeDoor(const FFrontRoomsDoorEdgeKey& Key, UMaterialInterface* Material,
    const FFrontRoomsStreamedDoorRest& Rest, EFrontRoomsDoorFinish Finish, float InOpeningTopCm,
    frontrooms::migration::reception_door::Face InReceptionFace)
{
    EdgeKey = Key;
    Angle = FMath::Clamp(Rest.Angle, 0.0f, StopDegrees);
    SwingDirection = Rest.SwingDirection >= 0.0f ? 1.0f : -1.0f;
    bRelayAjar = Rest.bRelayAjar;
    bBroken = Rest.bBroken;
    RelayDamage = Rest.RelayDamage;
    KeptRelayBlows = Rest.KeptRelayBlows;
    FarLampLevel = Rest.FarLampLevel;
    DamageSourceSide = Rest.DamageSourceSide;
    BreakFrame.Reset();
    DoorDebris.Reset();
    RelayJoltClock = -1.f;
    DoorLeakPulse = 0.f;
    RelayBreachAge.Reset();
    RelayBreachClosedStage = 0;
    if (RelayBreachLight)
    {
        RelayBreachLight->DestroyComponent();
        RelayBreachLight = nullptr;
    }
    Motion = EFrontRoomsDoorMotion::Rest;
    bBodyRest = Rest.bBodyRest && !bBroken && !bRelayAjar && Angle > LatchAngle;
    bBodyFollowShut = false;
    ReleaseBodyContact(true);
    bTargetOpen = IsPassable() && !bRelayAjar && !bBodyRest;
    DoorFinish = Finish;
    OpeningTopCm = InOpeningTopCm;
    ReceptionFace = InReceptionFace;
    if (DoorFinish == EFrontRoomsDoorFinish::Reception) bRelayProtected = true;
    const float Height = OpeningTopCm - frontrooms::migration::reception_door::LeafGapCm;
    LeafCollision->SetBoxExtent(FVector(LeafWidth * .5f, LeafHalfThickness, Height * .5f));
    Crooked = bBroken ? 3.f : 0.f;
    InitializeAppearance(Material);
    if (RelayDamage >= 1) ApplyRelayDamage(true);
    PoseLeaf();
}

void AFrontRoomsStreamedDoor::InitializeAppearance(UMaterialInterface* FallbackMaterial)
{
    if (DoorFinish == EFrontRoomsDoorFinish::Reception)
    {
        bHasAuthoredAppearance = InitializeReceptionAppearance();
        if (!bHasAuthoredAppearance)
        {
            const float Height = OpeningTopCm - frontrooms::migration::reception_door::LeafGapCm;
            LeafMesh->SetRelativeLocation(FVector(50., 0., Height * .5));
            LeafMesh->SetRelativeScale3D(FVector(LeafWidth, LeafHalfThickness * 2., Height) / 100.);
            if (FallbackMaterial) LeafMesh->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(FallbackMaterial));
        }
        return;
    }
    const bool bOffice = DoorFinish == EFrontRoomsDoorFinish::Office;
    const bool bBackOfHouse = DoorFinish == EFrontRoomsDoorFinish::BackOfHouse;
    UStaticMesh* FrameAsset = bOffice || bBackOfHouse ? SteelFrameAsset.Get() : WoodFrameAsset.Get();
    UStaticMesh* LeafAsset = bBackOfHouse ? BackOfHouseLeafAsset.Get() : VeneerLeafAsset.Get();
    if (!LeafAsset || !FrameAsset)
    {
        if (FallbackMaterial) LeafMesh->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(FallbackMaterial));
        return;
    }

    // ForceFrontXAxis mapped Unity (x, y, z) to UE (z, x, y) in centimetres.
    // Both kits were authored on map_hinge, with the visual pivot 3.6 cm down the leaf.
    const FVector Pivot = DoorSocket(*LeafAsset, TEXT("pivot_axis"), FVector(3.6, 0.0, 0.0));
    VisualHinge->SetRelativeLocation(Pivot);
    LeafMesh->SetRelativeLocation(-Pivot);
    LeafMesh->SetRelativeScale3D(FVector::OneVector);
    LeafMesh->SetStaticMesh(PrepareMeshForDraw(LeafAsset));
    FrameMesh->SetStaticMesh(PrepareMeshForDraw(FrameAsset));
    OverrideDoorSlot(*FrameMesh, TEXT("Prop_Chrome"), SatinChromeFinish);
    if (bOffice)
    {
        OverrideDoorSlot(*LeafMesh, TEXT("Prop_Brass"), SatinChromeFinish);
        OverrideDoorSlot(*LeafMesh, TEXT("Door_Veneer"), OfficeVeneerFinish);
    }
    else
    {
        OverrideDoorSlot(*FrameMesh, TEXT("Prop_WoodWalnut"), DoorFrameFinish);
    }

    if (bBackOfHouse)
    {
        LouvreMesh->AttachToComponent(LeafMesh, FAttachmentTransformRules::KeepRelativeTransform);
        LouvreMesh->SetStaticMesh(PrepareMeshForDraw(LouvreAsset));
        // PairKitTurn and LouvreAt from the shipped BH-F row, in the imported asset basis.
        LouvreMesh->SetRelativeTransform(FTransform(FRotator(0., -90., 0.), FVector(40., 0., 53.34),
            FVector(.022 / .02225, 1., 1.)));
        OverrideDoorSlot(*LouvreMesh, TEXT("Painted_Metal"), LouvreFinish);
    }
    LouvreMesh->SetVisibility(bBackOfHouse && LouvreAsset);
    const int32 Row = bOffice || bBackOfHouse ? 2 : 0;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const float Sign = Side == 0 ? 1.0f : -1.0f;
        const FRotator Turn(0.0, Sign * 90.0, 0.0);
        const FVector MirroredScale(1.0, Sign, 1.0);
        const FName RoseSocket = Side == 0 ? FName(TEXT("rose_s")) : FName(TEXT("rose_p"));
        const FVector Rose = DoorSocket(*LeafAsset, RoseSocket, FVector(92.0, Sign * 2.2, 100.0));
        RoseMeshes[Side]->SetStaticMesh(PrepareMeshForDraw(FreeDoorHardware[Row]));
        RoseMeshes[Side]->SetRelativeTransform(FTransform(Turn, Rose, MirroredScale));
        LeverMeshes[Side]->SetStaticMesh(PrepareMeshForDraw(FreeDoorHardware[Row + 1]));
        LeverMeshes[Side]->SetRelativeTransform(FTransform(Turn, Rose + FVector(0.0, Sign, 0.0), MirroredScale));
        OverrideDoorSlot(*RoseMeshes[Side], TEXT("Prop_Chrome"), SatinChromeFinish);
        OverrideDoorSlot(*LeverMeshes[Side], TEXT("Prop_Chrome"), SatinChromeFinish);
        if (bOffice)
        {
            KickPlateMeshes[Side]->SetStaticMesh(PrepareMeshForDraw(FreeDoorHardware[4 + Side]));
            KickPlateMeshes[Side]->SetRelativeLocationAndRotation(FVector(50.0, Sign * 2.21, 14.5), Turn);
        }
    }
    bHasAuthoredAppearance = FreeDoorHardware[Row] && FreeDoorHardware[Row + 1] &&
        (!bOffice || (FreeDoorHardware[4] && FreeDoorHardware[5])) && (!bBackOfHouse || LouvreAsset);
}

FVector AFrontRoomsStreamedDoor::GetVisualPivotWorldLocation() const
{
    return VisualHinge->GetComponentLocation();
}

FFrontRoomsStreamedDoorRest AFrontRoomsStreamedDoor::CaptureStreamedRest() const
{
    // Motor intent restores its stop; a body-driven leaf keeps its measured angle.
    const float RestAngle = Motion == EFrontRoomsDoorMotion::Rest || IsFollowingBody() ? Angle :
        (bTargetOpen ? StopDegrees : 0.f);
    const float RestSide = Motion == EFrontRoomsDoorMotion::Through ? -SwingDirection : SwingDirection;
    return {bBroken ? 80.f : bRelayAjar ? 30.f : RestAngle, RestSide, bRelayAjar, bBroken,
        RelayDamage, KeptRelayBlows, FarLampLevel, RelayDamage > 0 ? DamageSourceSide : 0.f, bBodyRest};
}

FVector2D AFrontRoomsStreamedDoor::DoorPlan(FVector Point) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(Point);
    return FVector2D(Local.X, Local.Y * SwingDirection);
}

void AFrontRoomsStreamedDoor::PoseLeaf()
{
    const FRotator Rotation(0.0, Angle * SwingDirection, 0.0);
    Hinge->SetRelativeRotation(Rotation);
    VisualHinge->SetRelativeRotation(Rotation);
    if (bSteelDoorAudio && bOpeningLocked) FrontRoomsExitChain::SetLocked(*this, Angle < 1.0f && !bBroken);
    // FrontRoomsMapWorld.JoltShape: accelerate out during the first fifth, then ease back.
    const float U = FMath::Clamp(RelayJoltClock / RelayJoltSeconds, 0.f, 1.f);
    const float Jolt = U < .2f ? U / .2f : FMath::Square((1.f - U) / .8f);
    const float Shift = SwingDirection * RelayJoltCentimeters * Jolt;
    const FVector Offset(0.f, Shift, 0.f);
    const FQuat JoltRotation(FVector::UpVector, FMath::DegreesToRadians(1.5f * Shift));
    VisualLeafMotion->SetRelativeTransform(FTransform(JoltRotation, Offset));

    const auto Lean = [this](float Degrees)
    {
        const FQuat Tilt(FVector::ForwardVector, FMath::DegreesToRadians(-SwingDirection * Degrees));
        const FQuat Sag(FVector::RightVector, FMath::DegreesToRadians(Degrees * .2f));
        return Tilt * Sag;
    };
    const FVector Pivot(0.f, 0.f, 1.5f);
    const FQuat CollisionPose = Lean(Crooked);
    const float CollisionHeight = OpeningTopCm - frontrooms::migration::reception_door::LeafGapCm;
    const FVector CollisionCenter = Pivot + CollisionPose.RotateVector(FVector(50.f, 0.f, CollisionHeight * .5f) - Pivot);
    LeafCollision->SetRelativeRotation(JoltRotation * CollisionPose);
    LeafCollision->SetRelativeLocation(JoltRotation.RotateVector(CollisionCenter) + Offset);
    if (RelayDamage >= 1)
    {
        // The authored render leans faster than the map collider during the final bounce.
        const float VisibleCrooked = 3.f * (1.f - FMath::Square(1.f - Crooked / 3.f));
        const FQuat VisualPose = Lean(VisibleCrooked);
        const FVector Home = FVector(-VisualHinge->GetRelativeLocation().X, 0.f, 0.f);
        for (UStaticMeshComponent* Part : {BrokenBody.Get(), BrokenCassette.Get(), BrokenArmor.Get(), BrokenDoorLeak.Get()})
        {
            Part->SetRelativeRotation(VisualPose);
            Part->SetRelativeLocation(Pivot + VisualPose.RotateVector(Home - Pivot));
        }
    }
}

float AFrontRoomsStreamedDoor::SwingSeconds() const
{
    return bFastSwing ? FastSeconds : EaseSeconds;
}

bool AFrontRoomsStreamedDoor::IsRestingOnStop() const
{
    return Motion == EFrontRoomsDoorMotion::Rest || Motion == EFrontRoomsDoorMotion::Settle ||
        Motion == EFrontRoomsDoorMotion::ReturnToStop;
}

void AFrontRoomsStreamedDoor::StartSwing(float Elapsed, bool bReturnToStop)
{
    Motion = bReturnToStop ? EFrontRoomsDoorMotion::ReturnToStop : EFrontRoomsDoorMotion::Swing;
    From = Angle;
    Clock = Elapsed;
    Duration = FMath::Max(MinSwingSeconds, SwingSeconds() * (StopDegrees - Angle) / StopDegrees);
}

FVector AFrontRoomsStreamedDoor::DoorHandleWorld(FVector Feet) const
{
    const double Side = Hinge->GetComponentTransform().InverseTransformPosition(Feet).Y;
    const int32 Index = Side >= 0.0 ? 0 : 1;
    const UStaticMeshComponent* Lever = LeverMeshes.IsValidIndex(Index) ? LeverMeshes[Index].Get() : nullptr;
    if (Lever && Lever->IsVisible() && Lever->GetStaticMesh()) return Lever->Bounds.Origin;
    return Hinge->GetComponentTransform().TransformPosition(FVector(92.0, Side >= 0.0 ? 3.2 : -3.2, 100.0));
}

FVector AFrontRoomsStreamedDoor::DoorCenterWorld() const
{
    return GetActorTransform().TransformPosition(FVector(LeafLength * 0.5f, 0.f, 0.f));
}

void AFrontRoomsStreamedDoor::EmitDoorCue(EFrontRoomsDoorCue Kind, FVector Position, float AngularSpeed, float DeltaSeconds)
{
    const bool bPlayer = bPlayerDoorAction || Kind == EFrontRoomsDoorCue::Locked || Kind == EFrontRoomsDoorCue::Handle;
    const FFrontRoomsDoorCue Cue{Kind, Position, bPlayer, bFastSwing, bSteelDoorAudio,
        AngularSpeed, Angle, DeltaSeconds, bVestibuleNorthAudio};
    FFrontRoomsDoorCue Sound = Cue;
    if (Kind == EFrontRoomsDoorCue::Locked) Sound.Position = DoorCenterWorld();
    DoorAudio.Apply(GetWorld(), Sound);
    OnDoorCue.Broadcast(*this, Cue);
}

void AFrontRoomsStreamedDoor::QuietDoor()
{
    if (DoorAudio.IsMoving()) EmitDoorCue(EFrontRoomsDoorCue::Quiet, GetVisualPivotWorldLocation());
}

void AFrontRoomsStreamedDoor::ReportLockedAttempt(FVector Feet)
{
    UWorld* World = GetWorld();
    if (!World || !bOpeningLocked || bBroken) return;
    const double Now = World->GetTimeSeconds();
    constexpr double RattleSeconds = .50;
    if (Now - LastLockedCue < RattleSeconds) return;
    LastLockedCue = Now;
    EmitDoorCue(EFrontRoomsDoorCue::Locked, DoorHandleWorld(Feet));
}

void AFrontRoomsStreamedDoor::SampleDoorMotion(EFrontRoomsDoorMotion PreviousMotion, float PreviousAngle, float DeltaSeconds)
{
    if (bBroken) return;
    const float Travel = FMath::Abs(Angle - PreviousAngle);
    const FVector Pivot = GetVisualPivotWorldLocation();
    if (Travel > UE_KINDA_SMALL_NUMBER && bPendingOpenCue)
    {
        bPendingOpenCue = false;
        EmitDoorCue(EFrontRoomsDoorCue::OpenStarted, DoorCenterWorld());
    }
    if (DeltaSeconds <= 0.f) return;

    const float Speed = Travel / DeltaSeconds;
    if (PreviousMotion == EFrontRoomsDoorMotion::Shut && Angle < PreviousAngle && Angle < 6.f)
        LatchContactSpeed = Speed;
    if (GetWorld() && GetWorld()->GetTimeSeconds() < SuppressHingeUntil) return;
    if (bPendingUnlatchCue && Angle > PreviousAngle && Speed > 6.f)
    {
        bPendingUnlatchCue = false;
        EmitDoorCue(EFrontRoomsDoorCue::Unlatch, Pivot);
    }
    EmitDoorCue(EFrontRoomsDoorCue::Motion, Pivot, Speed, DeltaSeconds);
}

void AFrontRoomsStreamedDoor::BeginOpen(FVector Feet, bool bFast, bool bLatchDrawn, bool bHandleAlreadySounded, bool bAfterKey)
{
    const FVector2D Plan = DoorPlan(Feet);
    const bool bLatched = Angle <= LatchAngle;
    if (bLatched && Plan.Y > 0.0) SwingDirection = -SwingDirection;
    bRelayAjar = bBodyRest = bBodyFollowShut = false;
    BodyShutStarted = BodyShutPressed = -TNumericLimits<double>::Max();
    bMoved = bTargetOpen = bSwingLocked = true;
    bFastSwing = bFast;
    bPlayerDoorAction = !bAfterKey;
    bPendingOpenCue = true;
    bPendingUnlatchCue = Angle < 1.5f && !(bAfterKey && bSteelDoorAudio);
    if (bLatched && !bHandleAlreadySounded && !bAfterKey)
    {
        const FVector Position = bFast && bLatchDrawn ? DoorCenterWorld() : DoorHandleWorld(Feet);
        EmitDoorCue(EFrontRoomsDoorCue::Handle, Position);
    }
    if (!bLatched && FMath::RadiansToDegrees(FMath::Atan2(Plan.Y, Plan.X)) > Angle)
    {
        Motion = EFrontRoomsDoorMotion::Through;
        From = Angle;
        Clock = 0.0f;
    }
    else if (bLatched && !bLatchDrawn)
    {
        Motion = EFrontRoomsDoorMotion::Lever;
        Clock = 0.0f;
    }
    else
    {
        StartSwing();
    }
    SetActorTickEnabled(true);
}

void AFrontRoomsStreamedDoor::BeginShut(bool bFast, bool bPlayerAction, bool bAnnounce)
{
    bRelayAjar = bBodyRest = bBodyFollowShut = false;
    bMoved = bSwingLocked = true;
    bTargetOpen = false;
    bFastSwing = bFast;
    bPlayerDoorAction = bPlayerAction;
    bPendingOpenCue = bPendingUnlatchCue = false;
    LatchContactSpeed = 0.f;
    const bool bLeavingOpen = Angle > LatchAngle;
    Motion = EFrontRoomsDoorMotion::Shut;
    Clock = ShutPhase(Angle, bFast);
    if (bLeavingOpen && bAnnounce) EmitDoorCue(EFrontRoomsDoorCue::ShutStarted, DoorCenterWorld());
    SetActorTickEnabled(true);
}

void AFrontRoomsStreamedDoor::SetOpeningLock(bool bLocked, bool bReceptionDoor)
{
    bOpeningLocked = bLocked;
    bCanPushCracked = bReceptionDoor;
    if (bReceptionDoor) bRelayProtected = true;
    if (ReceptionDeadbolt)
        ReceptionDeadbolt->SetRelativeLocation(ReceptionBoltAt - FVector(
            bLocked ? 0.f : frontrooms::migration::reception_door::DeadboltTravelCm, 0., 0.));
    if (bSteelDoorAudio) FrontRoomsExitChain::SetLocked(*this, bLocked && Angle < 1.0f && !bBroken);
}

void AFrontRoomsStreamedDoor::CrackAfterKeyTurn(FVector Feet, bool bBodyDoors)
{
    if (bOpeningLocked || IsPassable()) return;
    if (!bBodyDoors)
    {
        BeginOpen(Feet, false, false, false, true);
        return;
    }

    if (DoorPlan(Feet).Y > 0.0) SwingDirection = -SwingDirection;
    Angle = UnlockDegrees;
    Motion = EFrontRoomsDoorMotion::Rest;
    bBodyRest = bBodyFollowShut = false;
    ReleaseBodyContact(true);
    bMoved = true;
    bTargetOpen = bSwingLocked = false;
    bPendingOpenCue = bPendingUnlatchCue = false;
    QuietDoor();
    OpenLeanSeconds = 0.0f;
    PoseLeaf();
}


void AFrontRoomsStreamedDoor::SealForTransition()
{
    bOpeningLocked = true;
    if (Angle > LatchAngle || Motion != EFrontRoomsDoorMotion::Rest) BeginShut(false, false);
}

void AFrontRoomsStreamedDoor::HideOrdinaryHardware()
{
    for (UStaticMeshComponent* Part : RoseMeshes) Part->SetVisibility(false);
    for (UStaticMeshComponent* Part : LeverMeshes) Part->SetVisibility(false);
    for (UStaticMeshComponent* Part : KickPlateMeshes) Part->SetVisibility(false);
}

bool AFrontRoomsStreamedDoor::UseExitAppearance(FFrontRoomsExitEnvironment& Art)
{
    bRelayProtected = true;
    bSteelDoorAudio = true;
    if (!DressFrontRoomsExitDoor(*this, *FrameMesh, *LeafMesh, *Hinge, Art)) return false;
    if (!FrontRoomsExitChain::Attach(*this, *GetRootComponent(), *Hinge, bOpeningLocked && Angle < 1.0f && !bBroken))
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms EXIT could not resolve its authored chain and padlock."));
    HideOrdinaryHardware();
    return true;
}

bool AFrontRoomsStreamedDoor::UseFarStairAppearance(FFrontRoomsExitEnvironment& Art)
{
    LeafMesh->AttachToComponent(Hinge, FAttachmentTransformRules::KeepRelativeTransform);
    LeafMesh->SetRelativeTransform(FTransform::Identity);
    FrameMesh->SetRelativeTransform(FTransform::Identity);
    bRelayProtected = true;
    if (!DressFrontRoomsWalkableStairDoor(*FrameMesh, *LeafMesh, EFrontRoomsWalkableStairDoor::Far, &Art)) return false;
    HideOrdinaryHardware();
    return true;
}

bool AFrontRoomsStreamedDoor::RelayMayOpen() const
{
    return !bRelayProtected && !bOpeningLocked;
}

void AFrontRoomsStreamedDoor::BeginRelayMotion(EFrontRoomsDoorMotion Next, float Seconds)
{
    Motion = Next;
    bBodyRest = bBodyFollowShut = false;
    ReleaseBodyContact(true);
    From = Angle;
    Clock = 0.f;
    Duration = Seconds;
    bMoved = true;
    bTargetOpen = bSwingLocked = bFastSwing = false;
    bPlayerDoorAction = false;
    bPendingOpenCue = false;
    bPendingUnlatchCue = Next == EFrontRoomsDoorMotion::RelayAjar && Angle < 1.5f;
    SetActorTickEnabled(true);
}

bool AFrontRoomsStreamedDoor::OpenAjarForRelay(FVector Feet)
{
    if (!RelayMayOpen() || bRelayAjar || bBroken || Angle > LatchAngle || Motion == EFrontRoomsDoorMotion::Lever)
        return false;
    if (DoorPlan(Feet).Y > 0.f) SwingDirection = -SwingDirection;
    bRelayAjar = true;
    BeginRelayMotion(EFrontRoomsDoorMotion::RelayAjar, 1.f);
    return true;
}

bool AFrontRoomsStreamedDoor::PushAjarForRelay(FVector Feet)
{
    if (!bRelayAjar || bBroken || Motion == EFrontRoomsDoorMotion::Lever) return false;
    if (Motion == EFrontRoomsDoorMotion::RelayPush || Angle >= StopDegrees) return true;
    if (Angle <= LatchAngle && DoorPlan(Feet).Y > 0.f) SwingDirection = -SwingDirection;
    BeginRelayMotion(EFrontRoomsDoorMotion::RelayPush, .4f);
    return true;
}

bool AFrontRoomsStreamedDoor::SettleAjarForRelay()
{
    if (!bRelayAjar || bBroken || Motion == EFrontRoomsDoorMotion::Lever || Angle <= 30.f + LatchAngle)
        return false;
    if (Motion != EFrontRoomsDoorMotion::RelaySettle) BeginRelayMotion(EFrontRoomsDoorMotion::RelaySettle, 1.f);
    return true;
}

void AFrontRoomsStreamedDoor::AlignRelaySwing(FVector Feet)
{
    if (bBroken || Angle > LatchAngle || DoorPlan(Feet).Y <= 0.f) return;
    SwingDirection = -SwingDirection;
    PoseLeaf();
}

FVector AFrontRoomsStreamedDoor::RelayBreachLampPosition(const FFrontRoomsStreamedDoorRest& Rest) const
{
    // Unity restores the leak by sampling 80 cm from the original attack side.
    const float SourceSide = Rest.DamageSourceSide == 0.f ? -Rest.SwingDirection : Rest.DamageSourceSide;
    return DoorCenterWorld() + GetActorRightVector() * (80.f * SourceSide);
}

bool AFrontRoomsStreamedDoor::StrikeForRelay(int32 BlowIndex, int32 BlowCount, float SourceLamp)
{
    if (bRelayProtected || bBroken || BlowIndex < 0 || BlowCount <= BlowIndex) return false;
    if (GetWorld()) SuppressHingeUntil = GetWorld()->GetTimeSeconds() + 1.0;
    QuietDoor();
    KeptRelayBlows = FMath::Max(KeptRelayBlows, BlowIndex + 1);
    const int32 Stage = FMath::Max(0, 4 - (BlowCount - 1 - BlowIndex));
    if (DamageSourceSide == 0.f) DamageSourceSide = -SwingDirection;
    FarLampLevel = FMath::Clamp(SourceLamp, 0.f, 1.f);
    DoorLeakPulse = 1.f;
    if (Stage > RelayDamage)
    {
        RelayDamage = Stage;
        ApplyRelayDamage();
    }
    UpdateDoorLeak(0.f);
    if (RelayDamage >= 2)
    {
        RelayBreachClosedStage = RelayDamage;
        EnsureRelayBreachLight();
        UpdateRelayBreachLight(0.f);
    }
    const float BlowProgress = BlowCount > 1 ? float(BlowIndex) / float(BlowCount - 1) : 1.f;
    RelayJoltCentimeters = FMath::Lerp(.4f, .8f, BlowProgress);
    RelayJoltClock = 0.f;
    SetActorTickEnabled(true);
    bMoved = true;
    return true;
}

bool AFrontRoomsStreamedDoor::BreakForRelay(FVector Feet)
{
    if (bRelayProtected || bBroken) return false;
    AlignRelaySwing(Feet);
    bRelayAjar = false;
    bBroken = true;
    QuietDoor();
    KeptRelayBlows = 0;
    RelayBreachClosedStage = FMath::Max(0, RelayDamage);
    RelayDamage = 4;
    ApplyRelayDamage();
    EnsureRelayBreachLight();
    RelayBreachAge = 0.f;
    UpdateRelayBreachLight(0.f);
    BeginRelayMotion(EFrontRoomsDoorMotion::BreakThrow, .12f);
    return true;
}

bool AFrontRoomsStreamedDoor::UsesSteelBreakFamily() const
{
    return DoorFinish == EFrontRoomsDoorFinish::BackOfHouse || DoorFinish == EFrontRoomsDoorFinish::Reception;
}

void AFrontRoomsStreamedDoor::ApplyRelayDamage(bool bRestoring)
{
    if (!bHasAuthoredAppearance || RelayDamage < 1) return;
    const bool bReception = DoorFinish == EFrontRoomsDoorFinish::Reception;
    // The source has an authored damage family only for the 8-foot reception leaf.
    if (bReception && !frontrooms::migration::reception_door::IsTall(OpeningTopCm)) return;
    if (DamageSourceSide == 0.f) DamageSourceSide = -SwingDirection;
    const float BurstDirection = -DamageSourceSide;
    BreakFrame.Apply(*FrameMesh, RelayDamage, BurstDirection);
    const uint64 Bits = (static_cast<uint64>(static_cast<uint32>(EdgeKey.Cell.X)) << 33) |
        (static_cast<uint64>(static_cast<uint32>(EdgeKey.Cell.Y) & 0x7fffffffu) << 1) | uint64(!EdgeKey.bNorth);
    uint64 Mix = Bits * 0x9E3779B97F4A7C15ull ^ 0xC2B2AE3D27D4EB4Full;
    Mix = (Mix ^ (Mix >> 30)) * 0xBF58476D1CE4E5B9ull;
    Mix = (Mix ^ (Mix >> 27)) * 0x94D049BB133111EBull;
    const uint32 Hash = static_cast<uint32>(Mix ^ (Mix >> 31));

    const bool bBackOfHouse = DoorFinish == EFrontRoomsDoorFinish::BackOfHouse;
    const bool bSteel = UsesSteelBreakFamily();
    const TCHAR* ReceptionBody = frontrooms::migration::reception_door::BreakHandP(ReceptionFace, BurstDirection)
        ? TEXT("Kit_DoorLeafBreak_ReceptionTallP_DA") : TEXT("Kit_DoorLeafBreak_ReceptionTall_DA");
    const TCHAR* Family = bReception ? ReceptionBody : bBackOfHouse ? TEXT("Kit_DoorLeafBreak_SteelLouvre_DA") :
        TEXT("Kit_DoorLeafBreak_Veneer_DA");
    const TCHAR* MotifFamily = bSteel ? TEXT("Kit_DoorLeafBreak_Steel_DA") : TEXT("Kit_DoorLeafBreak_Veneer_DA");
    const int32 MotifIndex = Hash % 3u;
    const FString Motif = FString::Printf(TEXT("%s_M%d"), MotifFamily, MotifIndex);
    const TCHAR* Stages[] = {TEXT("M"), TEXT("D1"), TEXT("D2"), TEXT("TORN")};
    const TCHAR* Stage = Stages[FMath::Clamp(RelayDamage - 1, 0, 3)];
    const auto LoadPart = [](const FString& Kit, const FString& Part)
    {
        const FString Name = Kit + TEXT("_") + Part;
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), *Kit, *Name, *Name);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    };
    UStaticMesh* Body = LoadPart(Family, TEXT("body_L0"));
    UStaticMesh* Cassette = LoadPart(Motif, FString::Printf(TEXT("cas_%s_L0"), Stage));
    if (!Body || !Cassette) return;

    const auto LoadFace = [](const FString& Profile)
    {
        const FString Object = TEXT("M_") + Profile;
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Object, *Object);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    };
    const bool bOffice = DoorFinish == EFrontRoomsDoorFinish::Office;
    const TCHAR* FaceProfile = bReception ? TEXT("Prop_SteelBrown") : bBackOfHouse ? TEXT("Door_BackOfHouse_Map") :
        bOffice ? TEXT("Door_Veneer_OfficeMap") : TEXT("Door_Veneer");
    const FName FaceSlot(bSteel ? TEXT("Door_Enamel") : TEXT("Door_Veneer"));
    UMaterialInterface* IntactFace = bOffice ? OfficeVeneerFinish.Get() : LoadFace(FaceProfile);
    UMaterialInterface* StageFace = LoadFace(FString::Printf(TEXT("%s_Damage_%s"), FaceProfile, Stage));
    if (!StageFace) StageFace = IntactFace;

    // Unity keeps the body on the intact leaf finish. Only the stage's cassette
    // and armor have an onset material, and the stage survives a streamed reload.
    BrokenBody->EmptyOverrideMaterials();
    BrokenCassette->EmptyOverrideMaterials();
    BrokenArmor->EmptyOverrideMaterials();
    BrokenBody->SetStaticMesh(PrepareMeshForDraw(Body));
    BrokenCassette->SetStaticMesh(PrepareMeshForDraw(Cassette));
    BrokenArmor->SetStaticMesh(PrepareMeshForDraw(LoadPart(Motif, FString::Printf(TEXT("armor_%s_L0"), Stage))));
    OverrideDoorSlot(*BrokenBody, FaceSlot, IntactFace);
    if (bReception)
    {
        OverrideDoorSlot(*BrokenBody, TEXT("Glass_WiredBalanced"), LoadFace(TEXT("Glass_WiredBalanced")));
        OverrideDoorSlot(*BrokenBody, TEXT("Prop_Chrome"), SatinChromeFinish);
        OverrideDoorSlot(*BrokenBody, TEXT("Prop_Aluminium"), LoadFace(TEXT("Prop_StainlessSatin")));
    }
    OverrideDoorSlot(*BrokenCassette, FaceSlot, StageFace);
    OverrideDoorSlot(*BrokenArmor, FaceSlot, StageFace);
    if (bBackOfHouse)
        LouvreMesh->AttachToComponent(BrokenBody, FAttachmentTransformRules::KeepRelativeTransform);
    BrokenDoorLeak->SetStaticMesh(PrepareMeshForDraw(LoadPart(Motif, FString::Printf(TEXT("leak_%s"), Stage))));
    if (BrokenDoorLeak->GetStaticMesh() && !BrokenDoorLeakMaterial)
    {
        if (auto* Material = LoadObject<UMaterialInterface>(nullptr, FrontRoomsDoorLeakMaterial::ObjectPath, nullptr, LOAD_NoWarn))
            BrokenDoorLeakMaterial = BrokenDoorLeak->CreateDynamicMaterialInstance(0, FrontRoomsSurfaceBinding::PrepareForDraw(Material));
    }
    const FVector Offset = LeafMesh->GetRelativeLocation();
    for (UStaticMeshComponent* Part : {BrokenBody.Get(), BrokenCassette.Get(), BrokenArmor.Get(), BrokenDoorLeak.Get()})
    {
        Part->SetRelativeLocation(Offset);
        Part->SetRelativeScale3D(FVector(1.f, BurstDirection, 1.f));

        Part->SetVisibility(Part->GetStaticMesh() != nullptr);
    }
    BrokenDoorLeak->SetVisibility(BrokenDoorLeak->GetStaticMesh() && BrokenDoorLeakMaterial);
    UpdateDoorLeak(0.f);
    LeafMesh->SetVisibility(false);
    if (!bReception) HideOrdinaryHardware();
    if (RelayDamage == 4 && (!bRestoring || bBroken))
    {
        const auto DebrisFamily = bSteel ? EFrontRoomsDoorDebrisFamily::Steel : EFrontRoomsDoorDebrisFamily::Veneer;
        DoorDebris.Start(*GetRootComponent(), MotifIndex, FFrontRoomsDoorDebris::ThrowVariant(Bits, DebrisFamily),
            BurstDirection, LeafMesh.Get(), bRestoring, DebrisFamily);
    }
}

void AFrontRoomsStreamedDoor::UpdateDoorLeak(float DeltaSeconds)
{
    if (!BrokenDoorLeak->IsVisible()) return;
    constexpr float BreachLeakBase[] = {0.f, 0.f, .15f, .40f, 1.f};
    DoorLeakPulse = FMath::Max(0.f, DoorLeakPulse - DeltaSeconds / .12f);
    const float Emission = FMath::Max(BreachLeakBase[RelayDamage], DoorLeakPulse) * FarLampLevel * 2.4f;
    BrokenDoorLeakMaterial->SetVectorParameterValue(FrontRoomsDoorLeakMaterial::ColorParameter,
        FLinearColor(Emission, Emission * .93f, Emission * .80f));
}

void AFrontRoomsStreamedDoor::EnsureRelayBreachLight()
{
    if (!RelayBreachLight && bHasAuthoredAppearance)
        RelayBreachLight = FrontRoomsDoorBreachLight::Create(*this, *GetRootComponent(), -DamageSourceSide);
}

bool AFrontRoomsStreamedDoor::HasRelayVisualMotion() const
{
    return RelayJoltClock >= 0.f || IsRelayBreachFading() || DoorDebris.IsPlaying() ||
        (BrokenDoorLeak->IsVisible() && DoorLeakPulse > 0.f);
}

bool AFrontRoomsStreamedDoor::IsRelayBreachFading() const
{
    return RelayBreachLight && RelayBreachAge.IsSet() &&
        RelayBreachAge.GetValue() < FrontRoomsDoorBreachLight::FadeStartsSeconds + FrontRoomsDoorBreachLight::FadeSeconds;
}

void AFrontRoomsStreamedDoor::UpdateRelayBreachLight(float DeltaSeconds)
{
    if (!RelayBreachLight) return;
    if (RelayBreachAge.IsSet()) RelayBreachAge.GetValue() += DeltaSeconds;
    const float Share = FrontRoomsDoorBreachLight::Evaluate(RelayBreachClosedStage, FarLampLevel, RelayBreachAge);
    FrontRoomsDoorBreachLight::Apply(*RelayBreachLight, Share);
}

bool AFrontRoomsStreamedDoor::TryLegacyUse(FVector Feet, bool bFast)
{
    if (bOpeningLocked)
    {
        ReportLockedAttempt(Feet);
        return false;
    }
    if (bBroken || Motion == EFrontRoomsDoorMotion::Lever || bSwingLocked) return false;
    if (bTargetOpen) BeginShut(bFast);
    else BeginOpen(Feet, bFast, false);
    return true;
}

TOptional<float> AFrontRoomsStreamedDoor::BodyOpenContact(FVector Feet, FVector Move, float DeltaSeconds, bool bBarge,
    float RawTilt) const
{
    // Reception's key turn leaves a deliberately pushable 10-degree gap.
    const float MaxRestAngle = bCanPushCracked ? UnlockDegrees + 0.1f : LatchAngle;
    if (bBroken || bOpeningLocked || Motion != EFrontRoomsDoorMotion::Rest || Angle > MaxRestAngle ||
        DeltaSeconds <= 0.0f || RawTilt < 0.2f) return {};
    Move.Z = 0.0f;
    const float Speed = Move.Size() / DeltaSeconds;
    if (Speed < 100.0f) return {};
    const FVector2D Plan = DoorPlan(Feet);
    const FVector2D Next = DoorPlan(Feet + Move);
    const FVector2D Direction = (Next - Plan).GetSafeNormal();
    const FVector2D Axis(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)));
    const FVector2D Normal(-Axis.Y, Axis.X);
    const double Toward = FVector2D::DotProduct(Direction, Normal) *
        (FVector2D::DotProduct(Plan, Normal) >= 0.0 ? -1.0 : 1.0);
    if (Toward < 0.5) return {};

    const auto Distance = [&Axis](FVector2D Point, double& Along)
    {
        Along = FVector2D::DotProduct(Point, Axis);
        return (Point - Axis * FMath::Clamp(Along, 0.0, static_cast<double>(LeafLength))).Size();
    };
    double Along = 0.0;
    double NextDistance = Distance(Next, Along);
    if (bBarge && NextDistance > BodyReach)
    {
        double AheadAlong = 0.0;
        const double AheadDistance = Distance(Plan + Direction * (Speed * FMath::Max(DeltaSeconds, BargeLead)), AheadAlong);
        if (AheadDistance <= BodyReach)
        {
            NextDistance = AheadDistance;
            Along = AheadAlong;
        }
    }
    if (NextDistance > BodyReach || Along < 15.0 || Along > LeafLength) return {};
    return static_cast<float>(NextDistance);
}

bool AFrontRoomsStreamedDoor::TryBodyOpen(FVector Feet, FVector Move, float DeltaSeconds, bool bBarge, float RawTilt)
{
    if (!BodyOpenContact(Feet, Move, DeltaSeconds, bBarge, RawTilt).IsSet()) return false;
    BeginOpen(Feet, bBarge, true);
    return true;
}

bool AFrontRoomsStreamedDoor::PressBodyOpen(FVector Feet, FVector Move, FVector ViewForward, float DeltaSeconds,
    bool bBarge, float RawTilt, double BodyClock)
{
    if (!BodyOpenContact(Feet, Move, DeltaSeconds, bBarge, RawTilt).IsSet()) return false;
    if (!bBarge)
    {
        // FrontRoomsMapWorld.SolveBodyContact, ordinary walk against a latched leaf.
        if (BodyClock - LastOpenPress > 0.10001)
        {
            OpenLeanSeconds = 0.f;
            bLeanHandleCue = false;
        }
        LastOpenPress = BodyClock;
        OpenLeanSeconds += DeltaSeconds;

        const double Rad = FMath::DegreesToRadians(Angle);
        const FVector2D Normal(-FMath::Sin(Rad), FMath::Cos(Rad));
        const FVector Face = GetActorTransform().TransformVectorNoScale(FVector(Normal.X, SwingDirection * Normal.Y, 0.0));
        const FVector Toward = FVector2D::DotProduct(DoorPlan(Feet), Normal) >= 0.0 ? -Face : Face;
        const float Lean = FVector::DotProduct(ViewForward, Toward) < 0.5 ? 0.40f : 0.12f;
        if (Angle <= LatchAngle && !bLeanHandleCue && OpenLeanSeconds >= Lean - .10f)
        {
            bLeanHandleCue = true;
            EmitDoorCue(EFrontRoomsDoorCue::Handle, DoorHandleWorld(Feet));
        }
        if (OpenLeanSeconds + 1.e-5f < Lean) return false;
    }

    OpenLeanSeconds = 0.f;
    BeginOpen(Feet, bBarge, true, !bBarge && bLeanHandleCue);
    bLeanHandleCue = false;
    return true;
}

bool AFrontRoomsStreamedDoor::CanAimBodyPull(FVector Feet, FVector Eye, FVector Hit) const
{
    if (bBroken || bOpeningLocked || !IsPassable() || !IsRestingOnStop()) return false;
    const FVector2D Plan = DoorPlan(Feet);
    if (FMath::RadiansToDegrees(FMath::Atan2(Plan.Y, Plan.X)) > Angle) return false;

    const double Rad = FMath::DegreesToRadians(Angle);
    const FVector2D Axis(FMath::Cos(Rad), FMath::Sin(Rad));
    const double Along = FVector2D::DotProduct(DoorPlan(Hit), Axis);
    const FVector Handle = Hinge->GetComponentTransform().TransformPosition(FVector(92.0, 0.0, 100.0));
    return Along >= LeafLength * 0.5f && FVector::DistSquared(Eye, Handle) <= FMath::Square(140.0);
}

bool AFrontRoomsStreamedDoor::TryBodyPull(FVector Feet, FVector Eye, FVector Hit)
{
    if (!CanAimBodyPull(Feet, Eye, Hit)) return false;
    // A normal aimed walk-back: sprint-pass slam depends on the later passage history layer.
    BeginShut(false);
    return true;
}

float AFrontRoomsStreamedDoor::LimitByBody(float Target, FVector Feet) const
{
    // FrontRoomsMapWorld.LimitByBody: test a line leaf sweeping in its local floor plan.
    const FVector2D Point = DoorPlan(Feet);
    const double Range = Point.Size();
    const double Touch = PlayerClearance + LeafHalfThickness;
    if (Range >= LeafLength + Touch || Range <= Touch) return Target;
    const double Bearing = FMath::RadiansToDegrees(FMath::Atan2(Point.Y, Point.X));
    const double Half = FMath::RadiansToDegrees(Range <= LeafLength
        ? FMath::Asin(Touch / Range)
        : FMath::Acos(FMath::Clamp((LeafLength * LeafLength + Range * Range - Touch * Touch) / (2.0 * LeafLength * Range), -1.0, 1.0)));

    if (Target > Angle)
    {
        if (Angle < Bearing - Half) return FMath::Min(Target, static_cast<float>(Bearing - Half));
        return Angle <= Bearing + Half && Bearing >= Angle ? Angle : Target;
    }
    if (Angle > Bearing + Half) return FMath::Max(Target, static_cast<float>(Bearing + Half));
    return Angle >= Bearing - Half && Bearing <= Angle ? Angle : Target;
}

void AFrontRoomsStreamedDoor::AdvanceMotion(float DeltaSeconds, TOptional<FVector> BlockingFeet)
{
    const float Dt = FMath::Max(0.0f, DeltaSeconds);
    UpdateDoorLeak(Dt);
    if (IsRelayBreachFading()) UpdateRelayBreachLight(Dt);
    DoorDebris.Tick(Dt);
    if (RelayJoltClock >= 0.f)
    {
        RelayJoltClock += Dt;
        if (RelayJoltClock >= RelayJoltSeconds) RelayJoltClock = -1.f;
        PoseLeaf();
    }
    if (IsFollowingBody()) return;
    if (Motion == EFrontRoomsDoorMotion::Lever)
    {
        Clock += Dt;
        if (Clock < LeverSeconds) return;
        StartSwing(Clock - LeverSeconds);
        AdvanceMotion(0.0f, BlockingFeet);
        return;
    }

    const EFrontRoomsDoorMotion PreviousMotion = Motion;
    const float PreviousAngle = Angle;
    bool bDone = false;
    bool bHitOpenStop = false;
    float Target = Angle;
    switch (Motion)
    {
    case EFrontRoomsDoorMotion::Swing:
    {
        Clock += Dt;
        const float Span = FMath::Max(1.e-4f, StopDegrees - From);
        const float Launch = FMath::Max(1.0f, 2.0f * Span / Duration);
        const float Keep = bFastSwing ? 0.55f : 0.40f;
        const float Contact = 2.0f * Span / (Launch * (1.0f + Keep));
        if (Clock < Contact)
        {
            const float Brake = Launch * Launch * (1.0f - Keep * Keep) / (2.0f * Span);
            Target = From + Launch * Clock - Brake * Clock * Clock * 0.5f;
        }
        else
        {
            SettleSpeed = Keep * Launch;
            bHitOpenStop = true;
            Clock -= Contact;
            Motion = EFrontRoomsDoorMotion::Settle;
            bSwingLocked = false;
            Target = StopDegrees - MapBounce(SettleSpeed, Clock, bDone);
        }
        break;
    }
    case EFrontRoomsDoorMotion::Settle:
        Clock += Dt;
        Target = StopDegrees - MapBounce(SettleSpeed, Clock, bDone);
        break;
    case EFrontRoomsDoorMotion::ReturnToStop:
    {
        Clock += Dt;
        const float Left = 1.0f - FMath::Clamp(Clock / Duration, 0.0f, 1.0f);
        Target = From + (StopDegrees - From) * (1.0f - Left * Left);
        bDone = Left <= 0.0f;
        break;
    }
    case EFrontRoomsDoorMotion::RelayAjar:
    case EFrontRoomsDoorMotion::RelayPush:
    case EFrontRoomsDoorMotion::RelaySettle:
    case EFrontRoomsDoorMotion::BreakBounce:
    {
        Clock += Dt;
        const float U = FMath::Clamp(Clock / Duration, 0.f, 1.f);
        const float Left = 1.f - U;
        const float End = Motion == EFrontRoomsDoorMotion::RelayPush ? StopDegrees :
            Motion == EFrontRoomsDoorMotion::BreakBounce ? 80.f : 30.f;
        Target = FMath::Lerp(From, End, 1.f - Left * Left);
        if (Motion == EFrontRoomsDoorMotion::BreakBounce) Crooked = 3.f * U;
        bDone = U >= 1.f;
        break;
    }
    case EFrontRoomsDoorMotion::BreakThrow:
    {
        Clock += Dt;
        const float End = bHasAuthoredAppearance ? 95.4f : 105.f;
        Target = FMath::Lerp(From, End, FMath::Clamp(Clock / Duration, 0.f, 1.f));
        if (Clock >= Duration)
        {
            Motion = EFrontRoomsDoorMotion::BreakBounce;
            From = End;
            Clock -= Duration;
            Duration = .18f;
        }
        break;
    }
    case EFrontRoomsDoorMotion::Shut:
        Clock = FMath::Max(0.0f, Clock - Dt / SwingSeconds());
        Target = StopDegrees * ShutShare(Clock, bFastSwing);
        bDone = Clock <= 0.0f;
        break;
    case EFrontRoomsDoorMotion::Through:
        Clock += Dt;
        Target = FMath::Max(0.0f, From - (2.0f * StopDegrees / SwingSeconds()) * Clock);
        bDone = Target <= 0.0f;
        break;
    default:
        if (DoorAudio.IsMoving()) SampleDoorMotion(PreviousMotion, PreviousAngle, Dt);
        if (!DoorAudio.IsMoving() && !HasRelayVisualMotion()) SetActorTickEnabled(false);
        return;
    }

    const float Allowed = BlockingFeet.IsSet() && !FMath::IsNearlyEqual(Angle, Target, 1.e-5f)
        ? LimitByBody(Target, BlockingFeet.GetValue()) : Target;
    Angle = FMath::Clamp(Allowed, Angle - MaxAngleStep, Angle + MaxAngleStep);
    PoseLeaf();
    SampleDoorMotion(PreviousMotion, PreviousAngle, Dt);
    if (!FMath::IsNearlyEqual(Allowed, Target, 0.001f))
    {
        bSwingLocked = false;
        if (Motion == EFrontRoomsDoorMotion::Shut) Clock = ShutPhase(Angle, bFastSwing);
        else if (Motion == EFrontRoomsDoorMotion::Through) { From = Angle; Clock = 0.0f; }
        else if (Motion == EFrontRoomsDoorMotion::RelayAjar || Motion == EFrontRoomsDoorMotion::RelayPush ||
            Motion == EFrontRoomsDoorMotion::RelaySettle || Motion == EFrontRoomsDoorMotion::BreakThrow ||
            Motion == EFrontRoomsDoorMotion::BreakBounce)
        {
            if (bBroken)
            {
                BeginRelayMotion(EFrontRoomsDoorMotion::BreakBounce, .18f);
                Crooked = 3.f;
            }
            else BeginRelayMotion(Motion, Duration);
        }
        else StartSwing(0.0f, Motion == EFrontRoomsDoorMotion::Settle || Motion == EFrontRoomsDoorMotion::ReturnToStop);
        return;
    }

    if (bHitOpenStop && SettleSpeed > 60.f)
        EmitDoorCue(EFrontRoomsDoorCue::StopLimit, GetVisualPivotWorldLocation(), SettleSpeed);
    if (!bDone || !FMath::IsNearlyEqual(Angle, Target, 0.001f)) return;
    if (Motion == EFrontRoomsDoorMotion::Through)
    {
        SwingDirection = -SwingDirection;
        StartSwing();
        return;
    }

    if (PreviousMotion == EFrontRoomsDoorMotion::Shut && Angle <= LatchAngle && PreviousAngle > UE_KINDA_SMALL_NUMBER)
        EmitDoorCue(EFrontRoomsDoorCue::Latched, DoorCenterWorld(), LatchContactSpeed);
    Motion = EFrontRoomsDoorMotion::Rest;
    bSwingLocked = false;
    bPendingUnlatchCue = false;
    SetActorTickEnabled(DoorAudio.IsMoving() || HasRelayVisualMotion());
}

void AFrontRoomsStreamedDoor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    QuietDoor();
    Super::EndPlay(EndPlayReason);
}

void AFrontRoomsStreamedDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const ACharacter* Player = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
    AdvanceMotion(DeltaSeconds, Player ? TOptional<FVector>(Player->GetActorLocation()) : TOptional<FVector>());
}
