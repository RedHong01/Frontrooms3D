#include "FrontRoomsRelayActor.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "FrontRoomsRelayBody.h"
#include "FrontRoomsRelayAudio.h"

AFrontRoomsRelayActor::AFrontRoomsRelayActor()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Feet")));
    BodyCollision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("RelayBodyCollision"));
    BodyCollision->SetupAttachment(GetRootComponent());
    BodyCollision->InitCapsuleSize(ProbeRadiusCm, ProbeHalfCm);
    BodyCollision->SetRelativeLocation(FVector(0, 0, ProbeCenterCm));
    BodyCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    BodyCollision->SetCollisionObjectType(ECC_Pawn);
    BodyCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
    BodyCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    BodyCollision->SetGenerateOverlapEvents(false);
    BodyCollision->SetCanEverAffectNavigation(false);

    Body = CreateDefaultSubobject<UFrontRoomsRelayBodyComponent>(TEXT("NightShift"));
    Body->SetupAttachment(GetRootComponent());
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
}

bool AFrontRoomsRelayActor::PrepareBody(float CeilingCm)
{
    FString Error;
    if (Body->InitializeBody(Error))
    {
        Body->ResetArrival(CeilingCm);
        return true;
    }
    UE_LOG(LogTemp, Error, TEXT("FrontRooms Relay rig initialization: %s"), *Error);
    return false;
}

void AFrontRoomsRelayActor::StageAt(FVector Feet, FVector Facing, float CeilingCm)
{
    State = EFrontRoomsRelayRigState::Arrive;
    SetActorLocationAndRotation(Feet, Facing.GetSafeNormal2D().Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
    Body->ResetArrival(CeilingCm);
}

void AFrontRoomsRelayActor::ShowStepIn(float CeilingCm, bool bReducedFlashing)
{
    State = EFrontRoomsRelayRigState::Listen;
    FFrontRoomsRelayBodyInput Input;
    Input.CeilingCm = CeilingCm;
    Input.State = State;
    Body->UpdateBody(Input);
    FFrontRoomsRelayLensInput Lens;
    Lens.bReducedFlashing = bReducedFlashing;
    Body->UpdateLens(Lens);
}

void AFrontRoomsRelayActor::ApplyPose(const FFrontRoomsRelayBodyInput& Pose, const FFrontRoomsRelayLensInput& Lens)
{
    Body->UpdateBody(Pose);
    Body->UpdateLens(Lens);
    for (int32 Leg = 0; Leg < 2; ++Leg)
    {
        FVector Ball;
        if (Body->ReadFootPlant(Leg, Ball)) UFrontRoomsRelayAudioSubsystem::FootPlanted(GetWorld(), Ball);
    }
}

FFrontRoomsRelayRigFrame AFrontRoomsRelayActor::RigFrame() const
{
    FFrontRoomsRelayRigFrame Frame;
    Frame.Feet = GetActorLocation();
    Frame.BodyForward = GetActorForwardVector();
    Frame.HeadForward = Frame.BodyForward;
    FVector LensPosition, LensDirection;
    if (Body->GetBodyLocator(TEXT("lens"), LensPosition, LensDirection))
        Frame.HeadForward = LensDirection;
    Frame.State = State;
    return Frame;
}
