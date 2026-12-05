#include "FrontRoomsOpeningEntrance.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    template <class Component>
    Component* Attach(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        Component* Result = NewObject<Component>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Result);
        Result->SetupAttachment(&Parent);
        Result->SetMobility(EComponentMobility::Movable);
        Parts.Add(Result);
        return Result;
    }
}

bool FFrontRoomsOpeningEntrance::Build(AActor& Owner, USceneComponent& Root, FVector InCentre, bool bTerminal)
{
    Centre = InCentre;
    UStaticMesh* Slab = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_Veneer_DA/Kit_DoorLeaf_Veneer_DA_Kit_DoorLeaf_Veneer_DA_LOD0.Kit_DoorLeaf_Veneer_DA_Kit_DoorLeaf_Veneer_DA_LOD0"),
        nullptr, LOAD_NoWarn);
    UStaticMesh* Frame = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorCasing_StationPair/Kit_DoorCasing_StationPair_Kit_DoorCasing_StationPair_LOD0.Kit_DoorCasing_StationPair_Kit_DoorCasing_StationPair_LOD0"),
        nullptr, LOAD_NoWarn);
    if (!Slab || !Frame) return false;

    UStaticMeshComponent* Casing = Attach<UStaticMeshComponent>(Owner, Root, Parts);
    Casing->SetStaticMesh(Frame);
    Casing->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Casing->SetRelativeLocation(Centre);
    Casing->RegisterComponent();
    constexpr double LeafLength = Width * 0.5 - 1.0;
    constexpr double LeafHeight = Head - 3.0;

    for (int32 Side = 0; Side < 2; ++Side)
    {
        const bool bLeft = Side == 0;
        USceneComponent* Pivot = Attach<USceneComponent>(Owner, Root, Parts);
        Pivot->SetRelativeLocation(Centre + FVector(0, bLeft ? -Width * 0.5 : Width * 0.5, 0));
        Pivot->SetRelativeRotation(FRotator(0, bLeft ? 90 : -90, 0));
        Pivot->RegisterComponent();
        Hinge[Side] = Pivot;

        UBoxComponent* Collision = Attach<UBoxComponent>(Owner, *Pivot, Parts);
        Collision->InitBoxExtent(FVector(LeafLength * 0.5, 2.5, LeafHeight * 0.5));
        Collision->SetRelativeLocation(FVector(LeafLength * 0.5, 0, LeafHeight * 0.5));
        Collision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
        Collision->SetCanEverAffectNavigation(false);
        Collision->RegisterComponent();

        UStaticMeshComponent* Leaf = Attach<UStaticMeshComponent>(Owner, *Pivot, Parts);
        Leaf->SetStaticMesh(Slab);
        Leaf->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        const FBox Bounds = Slab->GetBoundingBox();
        const FVector Scale(LeafLength / Bounds.GetSize().X, 1.0, LeafHeight / Bounds.GetSize().Z);
        Leaf->SetRelativeScale3D(Scale);
        Leaf->SetRelativeLocation(FVector(-Bounds.Min.X * Scale.X, -Bounds.GetCenter().Y, -Bounds.Min.Z * Scale.Z));
        Leaf->RegisterComponent();
    }

    if (!bTerminal) return true;
    UTextRenderComponent* Sign = Attach<UTextRenderComponent>(Owner, Root, Parts);
    Sign->SetText(FText::FromString(TEXT("NO REENTRY")));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(11);
    Sign->SetTextRenderColor(FColor(242, 232, 202));
    Sign->SetRelativeLocation(Centre + FVector(13, 0, Head + 11));
    Sign->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Sign->RegisterComponent();
    return true;
}

void FFrontRoomsOpeningEntrance::Update(FVector LocalFeet, float DeltaSeconds)
{
    if (!Hinge[0].IsValid() || !Hinge[1].IsValid() || DeltaSeconds <= 0) return;
    const FVector FromDoor = LocalFeet - Centre;
    const bool bForward = bHasPrevious && LocalFeet.X - PreviousFeet.X > DeltaSeconds * 50.0;
    bHasPrevious = true;
    PreviousFeet = LocalFeet;
    if (!bOpening && !bSealing && bForward && FromDoor.X >= -120 && FromDoor.X <= 0 &&
        FMath::Abs(FromDoor.Y) < Width * 0.5)
        bOpening = true;
    if (bOpening && FromDoor.X > 0 && FromDoor.SizeSquared2D() >= FMath::Square(400.0))
        bSealing = true;
    const float Target = bOpening && !bSealing ? 1.0f : 0.0f;
    Progress = FMath::FInterpConstantTo(Progress, Target, DeltaSeconds, 1.0f / 0.9f);
    const float Angle = 95.0f * FMath::Sin(UE_HALF_PI * Progress);
    Hinge[0]->SetRelativeRotation(FRotator(0, 90 - Angle, 0));
    Hinge[1]->SetRelativeRotation(FRotator(0, -90 + Angle, 0));
}

void FFrontRoomsOpeningEntrance::PoseStreamDoor(float InProgress, float Swing)
{
    if (!Hinge[0].IsValid() || !Hinge[1].IsValid()) return;
    const float P = FMath::Clamp(InProgress, 0.f, 1.f);
    const float Angle = Swing * 88.0f * P * P * (3.0f - 2.0f * P);
    Hinge[0]->SetRelativeRotation(FRotator(0, 90 - Angle, 0));
    Hinge[1]->SetRelativeRotation(FRotator(0, -90 + Angle, 0));
}

void FFrontRoomsOpeningEntrance::Destroy(AActor& Owner)
{
    for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
    {
        if (USceneComponent* Part = Parts[Index].Get())
        {
            Owner.RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    }
    *this = {};
}
