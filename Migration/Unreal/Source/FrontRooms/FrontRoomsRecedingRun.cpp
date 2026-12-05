#include "FrontRoomsRecedingRun.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace Run = frontrooms::migration::run_recede;

namespace
{
    Run::Point Meters(FVector Native)
    {
        return {static_cast<float>(Native.Y / 100.), static_cast<float>(Native.Z / 100.),
            static_cast<float>(Native.X / 100.)};
    }
}

AFrontRoomsRecedingRun::AFrontRoomsRecedingRun()
{
    PrimaryActorTick.bCanEverTick = true;
    CorridorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CorridorRoot"));
    SetRootComponent(CorridorRoot);
}

bool AFrontRoomsRecedingRun::Build()
{
    if (Motion) return true;
    if (FirstLineMeters <= 0.f || FinalLineMeters <= FirstLineMeters ||
        !FMath::IsNearlyEqual(FMath::Fmod(FinalLineMeters - FirstLineMeters, Run::Motion::Cell), 0.f) ||
        HalfWidthMeters * 100.f <= DoorHalfCm || HeightMeters * 100.f <= DoorHeadCm)
    {
        UE_LOG(LogTemp, Error, TEXT("Run! receding head needs a valid corridor and a whole-cell reserve."));
        return false;
    }

    FString Error;
    const run_recede_art::FLayout Art{FirstLineMeters, FinalLineMeters, HeightMeters,
        HalfWidthMeters, WallHalfCm / 100.f, 0.f, DoorHalfCm / 100.f};
    if (!Assembly.Build(*this, *CorridorRoot, Art, &Error))
    {
        UE_LOG(LogTemp, Error, TEXT("Run! head art could not load: %s"), *Error);
        return false;
    }

    if (bRestackTiming && !Restack.Build(*this, *Assembly.HeadRoot(), bPhoneStrips))
        UE_LOG(LogTemp, Warning, TEXT("Run! re-stack kits or clips are incomplete. The authored wall stays assembled."));

    const double halfWidth = HalfWidthMeters * 100.;
    const double wallTop = HeightMeters * 100. - 2.;
    const double jambHalf = (halfWidth - DoorHalfCm) * .5;
    AddWallCollision({0., DoorHalfCm + jambHalf, wallTop * .5}, {WallHalfCm, jambHalf, wallTop * .5});
    AddWallCollision({0., -DoorHalfCm - jambHalf, wallTop * .5}, {WallHalfCm, jambHalf, wallTop * .5});
    AddWallCollision({0., 0., (wallTop + DoorHeadCm) * .5}, {WallHalfCm, DoorHalfCm, (wallTop - DoorHeadCm) * .5});

    Motion.emplace(Run::Layout{FirstLineMeters, FinalLineMeters, HeightMeters, HalfWidthMeters,
        {0.f, 1.3843f, FinalLineMeters}, bRestackTiming ? Run::Body::Restack : Run::Body::Roll});
    ApplyMotion();
    return true;
}

void AFrontRoomsRecedingRun::AddWallCollision(FVector Center, FVector Extent)
{
    auto* Collision = NewObject<UBoxComponent>(this);
    AddInstanceComponent(Collision);
    Collision->SetupAttachment(Assembly.HeadRoot());
    Collision->SetRelativeLocation(Center);
    Collision->SetBoxExtent(Extent);
    Collision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    Collision->SetGenerateOverlapEvents(false);
    Collision->RegisterComponent();
}

Run::Record AFrontRoomsRecedingRun::SaveMotion() const
{
    return Motion ? Motion->Save() : Run::Record{};
}

void AFrontRoomsRecedingRun::RestoreMotion(Run::Record Save)
{
    if (!Build()) return;
    Motion->Restore(Save);
    Restack.ClearPose();
    ApplyMotion();
}

void AFrontRoomsRecedingRun::ApplyMotion(TOptional<FVector> Eye)
{
    const auto& Pose = Motion->Current();
    Assembly.ApplyPose(Pose.line, Pose.offset, Motion->SweepsSeated(), Motion->RevealedCells(), !Restack.IsVisible());
    if (!Eye) return;
    const bool bWasVisible = Restack.IsVisible();
    const bool bAnimated = Restack.Sample(*Motion, *Eye, [this](Run::Cue Cue, int32 Index, FVector At)
    {
        OnCue.Broadcast(Cue, Index, At);
    });
    if (bAnimated != bWasVisible)
        Assembly.ApplyPose(Pose.line, Pose.offset, Motion->SweepsSeated(), Motion->RevealedCells(), !bAnimated);
}

void AFrontRoomsRecedingRun::BeginPlay()
{
    Super::BeginPlay();
    if (!Build()) SetActorTickEnabled(false);
}

void AFrontRoomsRecedingRun::EndPlay(const EEndPlayReason::Type Reason)
{
    Motion.reset();
    Restack.Reset();
    Assembly.Reset();
    Super::EndPlay(Reason);
}

void AFrontRoomsRecedingRun::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Motion || Motion->Current().phase == Run::Phase::Seated) return;
    auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->GetPawn()) return;

    const FTransform Corridor = CorridorRoot->GetComponentTransform();
    FVector Eye;
    FRotator Rotation;
    Player->GetPlayerViewPoint(Eye, Rotation);
    const FVector Body = Corridor.InverseTransformPosition(Player->GetPawn()->GetActorLocation());
    if (Body.X >= Motion->TripLine() * 100.f && Body.X < FinalLineMeters * 100.f &&
        FMath::Abs(Body.Y) < HalfWidthMeters * 100.f) Motion->Trip();

    const FVector Forward = Corridor.InverseTransformVectorNoScale(Rotation.Vector());
    const Run::Viewer Viewer{Meters(Corridor.InverseTransformPosition(Eye)),
        {static_cast<float>(Forward.Y), static_cast<float>(Forward.Z), static_cast<float>(Forward.X)}};
    Motion->Tick(DeltaSeconds, Viewer, [&](const Run::Signal& Signal)
    {
        const FVector Local(Signal.at.z * 100., Signal.at.x * 100., Signal.at.y * 100.);
        OnCue.Broadcast(Signal.cue, Signal.index, Corridor.TransformPosition(Local));
    });
    ApplyMotion(Eye);
}
