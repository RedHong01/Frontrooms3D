#include "FrontRoomsStairDoorHardware.h"

#include "Components/StaticMeshComponent.h"
#include "FrontRoomsStairShellMesh.h"
#include "GameFramework/Actor.h"

namespace
{
    // Centimetres in the shut leaf's space. The arms are solved in plan, the spindle rides on the leaf.
    const FVector Body(54.5, 2.5, 202.7), Spindle(52., 6.5, 206.75);
    constexpr double ShoeX = 10., ShoeZ = 213.;
    constexpr double ArmLength = 24., ForearmLength = 26.;

    FTransform Reach(const FVector2D& From, const FVector2D& To)
    {
        // Both arms are authored along the leaf's normal.
        const FVector2D Span = To - From;
        return FTransform(FRotator(0., FMath::RadiansToDegrees(FMath::Atan2(-Span.X, Span.Y)), 0.),
            FVector(From, Spindle.Z));
    }

    /** The elbow is where the circles of both arms meet, on the side away from the leaf. */
    void PoseArms(USceneComponent& Arm, USceneComponent& Forearm, const FVector2D& Shoe)
    {
        const FVector2D Root(Spindle);
        const double Distance = FMath::Max(FVector2D::Distance(Root, Shoe), .01);
        const FVector2D Toward = (Shoe - Root) / Distance;
        const double Along = FMath::Min(ArmLength, (FMath::Square(ArmLength) - FMath::Square(ForearmLength) +
            FMath::Square(Distance)) / (2. * Distance));
        FVector2D Bend = FVector2D(-Toward.Y, Toward.X) * FMath::Sqrt(FMath::Max(0., FMath::Square(ArmLength) - FMath::Square(Along)));
        if (Bend.Y < 0.) Bend *= -1.;
        const FVector2D Elbow = Root + Toward * Along + Bend;
        Arm.SetRelativeTransform(Reach(Root, Elbow));
        Forearm.SetRelativeTransform(Reach(Elbow, Shoe));
    }

    USceneComponent* MountHand(AActor& Owner, USceneComponent& Parent, bool bMirrored, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        auto* Hand = NewObject<USceneComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Hand);
        Hand->SetupAttachment(&Parent);
        Hand->SetMobility(EComponentMobility::Movable);
        Hand->SetRelativeScale3D(FVector(1., bMirrored ? -1. : 1., 1.));
        Hand->RegisterComponent();
        Parts.Add(Hand);
        return Hand;
    }
}

void FrontRoomsStairDoorHardware::MountCloser(AActor& Owner, USceneComponent& Leaf, USceneComponent& Frame, bool bMirrored,
    double ShoeCm, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    const FName Tag(TEXT("FrontRooms.Stair.Closer"));
    const FRotator Outward(0., 90., 0.);
    USceneComponent* OnLeaf = MountHand(Owner, Leaf, bMirrored, Parts);
    USceneComponent* OnFrame = &Leaf == &Frame ? OnLeaf : MountHand(Owner, Frame, bMirrored, Parts);
    const FVector Shoe(ShoeX, ShoeCm, ShoeZ);
    MountFrontRoomsStairKit(Owner, *OnLeaf, TEXT("Kit_DoorCloser_Body"), FTransform(Outward, Body), Tag, Parts);
    MountFrontRoomsStairKit(Owner, *OnFrame, TEXT("Kit_DoorCloser_Shoe"), FTransform(Outward, Shoe), Tag, Parts);
    auto* Arm = MountFrontRoomsStairKit(Owner, *OnLeaf, TEXT("Kit_DoorCloser_Arm"), FTransform(Spindle), Tag, Parts);
    auto* Forearm = MountFrontRoomsStairKit(Owner, *OnLeaf, TEXT("Kit_DoorCloser_Forearm"), FTransform(Spindle), Tag, Parts);
    if (!Arm || !Forearm) return;

    if (&Leaf == &Frame)
    {
        PoseArms(*Arm, *Forearm, FVector2D(Shoe));
        return;
    }
    const auto Follow = [Arm, Forearm = TWeakObjectPtr<USceneComponent>(Forearm), Hand = OnLeaf->GetRelativeScale3D(), Shoe](
        const USceneComponent& Moved)
    {
        if (Forearm.IsValid())
            PoseArms(*Arm, *Forearm, FVector2D(Moved.GetRelativeTransform().InverseTransformPosition(Shoe * Hand) * Hand));
    };
    // The leaf may already stand open: a map that streams back in keeps its doors as they were.
    Follow(Leaf);
    Leaf.TransformUpdated.AddWeakLambda(Arm, [Follow](USceneComponent* Moved, EUpdateTransformFlags, ETeleportType)
    {
        Follow(*Moved);
    });
}

void FrontRoomsStairDoorHardware::MountHinges(AActor& Owner, USceneComponent& Leaf, bool bMirrored,
    TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    // Three 4 1/2 in ball bearing butts, in Unity hinge metres: X leaves the leaf, Z runs along it.
    FFrontRoomsStairMesh Knuckles;
    for (const double Height : {.29, 1.07, 1.86})
    {
        const FVector Pin(bMirrored ? -.033 : .033, Height, -.002);
        Knuckles.Cylinder(Pin - FVector(0., .057, 0.), Pin + FVector(0., .057, 0.), .0105, 12);
        Knuckles.Cylinder(Pin - FVector(0., .002, 0.), Pin + FVector(0., .002, 0.), .0112, 12);
    }
    Knuckles.Mount(Owner, Leaf, FindFrontRoomsStairSurface(TEXT("Stair_Hinge")), TEXT("FrontRooms.Stair.Hinges"),
        EFrontRoomsStairMeshUse::Solid, Parts);
}
