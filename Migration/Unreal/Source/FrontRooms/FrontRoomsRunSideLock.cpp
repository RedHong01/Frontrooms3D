#include "FrontRoomsRunSideLock.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

FFrontRoomsRunSideLock::FFrontRoomsRunSideLock(UStaticMeshComponent& InLeaf, USceneComponent& LockPoint,
    USceneComponent& InKnob, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    : Leaf(&InLeaf), Knob(&InKnob), Lock(&LockPoint), LeafHome(InLeaf.GetRelativeTransform()),
      KnobHome(InKnob.GetRelativeRotation().Quaternion())
{
    auto* Owner = InLeaf.GetOwner();
    auto* Collider = NewObject<UBoxComponent>(Owner, NAME_None, RF_Transient);
    Owner->AddInstanceComponent(Collider);
    Collider->SetupAttachment(&InLeaf);
    // Ward-side locked SteelRun kit bounds, with the source 1 mm proud toward the corridor.
    const FVector Minimum(.5,-2.45,1.485), Maximum(99.515,2.63096,209.515);
    Collider->SetRelativeLocation((Maximum+Minimum)*.5);
    Collider->InitBoxExtent((Maximum-Minimum)*.5);
    Collider->SetCollisionObjectType(ECC_WorldDynamic);
    Collider->SetCollisionResponseToAllChannels(ECR_Ignore);
    Collider->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Collider->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Collider->SetGenerateOverlapEvents(false);
    Collider->SetCanEverAffectNavigation(false);
    Collider->RegisterComponent();
    Parts.Add(Collider);
    Box = Collider;
}

bool FFrontRoomsRunSideLock::Matches(const UPrimitiveComponent* Hit) const
{
    return Hit && Hit == Box.Get();
}

bool FFrontRoomsRunSideLock::Try(double Now)
{
    if (!Leaf.IsValid() || !Lock.IsValid() || !Contact.Try(Now)) return false;
    Elapsed = 0.f;
    return true;
}

bool FFrontRoomsRunSideLock::StepContact(double Now, FVector Feet, FVector Step, bool bPress)
{
    if (!Box.IsValid()) return false;
    const FVector Hip = Feet + FVector::UpVector*90.;
    const FTransform Transform = Box->GetComponentTransform();
    const FVector Size = Box->GetUnscaledBoxExtent();
    const FBox LocalBounds(-Size,Size);
    const auto Closest = [&](FVector P) { return Transform.TransformPosition(LocalBounds.GetClosestPointTo(Transform.InverseTransformPosition(P))); };
    const FVector Next = Hip+Step;
    FVector To = Closest(Next)-Next;
    To.Z = 0.;
    const bool bNear = FVector::DistSquared(Closest(Hip),Hip) <= FMath::Square(50.);
    const bool bInto = To.SizeSquared() <= FMath::Square(35.5) && (To.IsNearlyZero(.01) ||
        FVector::DotProduct(Step.GetSafeNormal2D(),To.GetSafeNormal()) >= .50);
    return Contact.Approach(Now,bNear,bPress && bInto);
}

void FFrontRoomsRunSideLock::Advance(float DeltaSeconds)
{
    if (Elapsed < 0.f || !Leaf.IsValid()) return;
    Elapsed += DeltaSeconds;
    const auto Pose = frontrooms::migration::run_rooms::SideLockAt(Elapsed);
    const FQuat Home = LeafHome.GetRotation();
    const FQuat Turn(FVector::UpVector,FMath::DegreesToRadians(Pose.leafYaw));
    Leaf->SetRelativeLocationAndRotation(LeafHome.GetLocation()+Home.RotateVector(FVector(0.,Pose.outwardMetres*100.,0.)),Home*Turn);
    if (Knob.IsValid())
        Knob->SetRelativeRotation(KnobHome*FQuat(FVector::ForwardVector,FMath::DegreesToRadians(Pose.knobAngle)));
    if (Elapsed >= .40f) Elapsed = -1.f;
}

FVector FFrontRoomsRunSideLock::LockWorld() const
{
    return Lock.IsValid() ? Lock->GetComponentLocation() : FVector::ZeroVector;
}
