#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsGrade.h"
#include "FrontRoomsStructuresDryHidSession.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"

namespace
{
    using namespace FrontRoomsStructuresSP1;
    constexpr float PlayerHeightCm = 175.f;
    constexpr float RelayHeightCm = 205.f;
    constexpr float AspectVerticalFovDegrees = 76.f;

    AFrontRoomsStructuresSP1Mode* FindMode(const AActor& Actor)
    {
        return Actor.GetWorld() ? Actor.GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>() : nullptr;
    }
}

AFrontRoomsStructuresSP1Walker::AFrontRoomsStructuresSP1Walker()
{
    BaseLook->SetLook(FrontRoomsGrade::EZone::DisplayPool);
}

void AFrontRoomsStructuresSP1Walker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->RemoveActionBinding(TEXT("Interact"), IE_Pressed);
    Input->BindKey(EKeys::E, IE_Pressed, this, &AFrontRoomsStructuresSP1Walker::UseSlide);
    Input->BindKey(EKeys::R, IE_Pressed, this, &AFrontRoomsStructuresSP1Walker::RepeatStop);
    Input->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AFrontRoomsStructuresSP1Walker::PreviousStop);
    Input->BindKey(EKeys::RightBracket, IE_Pressed, this, &AFrontRoomsStructuresSP1Walker::NextStop);
    Input->BindKey(EKeys::C, IE_Pressed, this, &AFrontRoomsStructuresSP1Walker::ToggleRelayBody);
}

FVector AFrontRoomsStructuresSP1Walker::GetSlideFeet() const
{
    return GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void AFrontRoomsStructuresSP1Walker::SetPose(const FVector& Feet, const FRotator& Rotation)
{
    const auto Centre = Feet + FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    SetActorLocationAndRotation(Centre, FRotator(0., Rotation.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
    if (AController* Player = GetController()) Player->SetControlRotation(Rotation);
}

void AFrontRoomsStructuresSP1Walker::Apply(const Source::Pose& Pose)
{
    SetPose(ToWorld(Pose.feet), View(Pose.yaw, Pose.pitch));
    if (!Pose.standing) return;
    GetCharacterMovement()->StopMovementImmediately();
    GetCapsuleComponent()->SetCollisionEnabled(static_cast<ECollisionEnabled::Type>(CollisionBeforeRide));
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    if (Pose.returnedToTubStop) StopIndex = 1;
}

void AFrontRoomsStructuresSP1Walker::UseSlide()
{
    const auto* Mode = FindMode(*this);
    const auto* Player = GetController();
    if (!Mode || !Player || !Mode->GetScene().IsBuilt()) return;
    const auto Result = Ride.Begin(Mode->GetPath(), ToLocal(GetSlideFeet()), bRelay, -float(FRotator::NormalizeAxis(Player->GetControlRotation().Pitch)));
    if (Result != Source::StartResult::Started) return;

    CollisionBeforeRide = static_cast<uint8>(GetCapsuleComponent()->GetCollisionEnabled());
    ConsumeMovementInputVector();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetPose(GetSlideFeet(), View(Ride.Yaw(), Ride.Pitch()));
}

bool AFrontRoomsStructuresSP1Walker::RouteStructuresLook(float, float)
{
    if (!Ride.IsRiding()) return false;
    // Both bound axes dispatch: consume the finalized raw mouse pair once while we own the view.
    if (LastRideMouseFrame == GFrameCounter) return true;
    LastRideMouseFrame = GFrameCounter;
    const auto* Player = Cast<APlayerController>(GetController());
    if (Player && Player->PlayerInput && !Player->IsLookInputIgnored())
    {
        constexpr float DesktopLookScale = 2.1f; // FrontRoomsInput's raw <Mouse>/delta conversion.
        const auto* Input = Player->PlayerInput.Get();
        Ride.Aim(Input->GetRawKeyValue(EKeys::MouseX) * DesktopLookScale,
            Input->GetRawKeyValue(EKeys::MouseY) * DesktopLookScale);
        SetPose(GetSlideFeet(), View(Ride.Yaw(), Ride.Pitch()));
    }
    return true;
}

void AFrontRoomsStructuresSP1Walker::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Mode = FindMode(*this);
    if (!Mode || !Mode->GetScene().IsBuilt()) return;
    const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
    const auto Feet = ToLocal(GetSlideFeet());
    if (Feet.y < Source::RideEnd.y - 3.f) GoToStop(0);
    if (Ride.IsRiding())
    {
        if (const auto* Player = Cast<APlayerController>(GetController()); Player && !Player->IsLookInputIgnored())
        {
            const FVector2D Stick(Player->GetInputAnalogKeyState(EKeys::Gamepad_RightX),
                Player->GetInputAnalogKeyState(EKeys::Gamepad_RightY));
            const float Gain = static_cast<float>(Stick.Size()) * DeltaSeconds;
            Ride.Aim(static_cast<float>(Stick.X) * 160.f * Gain, static_cast<float>(Stick.Y) * 110.f * Gain);
        }
        if (const auto Pose = Ride.Advance(Mode->GetPath(), DeltaSeconds, Now)) Apply(*Pose);
    }
    Ride.ObserveFeet(ToLocal(GetSlideFeet()), Now);
    Mode->UpdateSlideView(*this, Ride.IsRed(), DeltaSeconds);
}

void AFrontRoomsStructuresSP1Walker::GoToStop(int32 Index)
{
    const auto Stops = Source::Stops();
    StopIndex = FMath::Clamp(Index, 0, static_cast<int32>(Stops.size()) - 1);
    const auto& Stop = Stops[StopIndex];
    if (const auto Pose = Ride.Arrive(Stop, static_cast<float>(GetWorld()->GetTimeSeconds())))
    {
        Apply(*Pose);
        return;
    }
    const auto Feet = ToWorld(Stop.floor) + FVector::UpVector * (Source::TeleportLift * 100.f);
    GetCharacterMovement()->StopMovementImmediately();
    SetPose(Feet, View(Stop.yaw, Stop.pitch));
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

void AFrontRoomsStructuresSP1Walker::RepeatStop() { GoToStop(StopIndex); }
void AFrontRoomsStructuresSP1Walker::PreviousStop() { GoToStop((StopIndex + 4) % 5); }
void AFrontRoomsStructuresSP1Walker::NextStop() { GoToStop((StopIndex + 1) % 5); }

void AFrontRoomsStructuresSP1Walker::ToggleRelayBody()
{
    SetRelayBody(!bRelay);
}

void AFrontRoomsStructuresSP1Walker::SetRelayBody(bool bEnabled)
{
    const FVector Feet = GetSlideFeet();
    bRelay = bEnabled;
    const float Half = (bRelay ? RelayHeightCm : PlayerHeightCm) * .5f;
    GetCapsuleComponent()->SetCapsuleHalfHeight(Half, false);
    FrontRoomsCamera->SetRelativeLocation(FVector(0., 0., Source::StandingEye * 100.f - Half));
    SetPose(Feet, GetControlRotation());
    if (auto* Mode = FindMode(*this)) Mode->SetRelayBody(bRelay);
}

void AFrontRoomsStructuresSP1Walker::EndPlay(const EEndPlayReason::Type Reason)
{
    if (const auto Pose = Ride.Leave(ToLocal(GetSlideFeet()), float(GetControlRotation().Yaw))) Apply(*Pose);
    Super::EndPlay(Reason);
}

AFrontRoomsStructuresSP1Mode::AFrontRoomsStructuresSP1Mode()
{
    DefaultPawnClass = AFrontRoomsStructuresSP1Walker::StaticClass();
}

void AFrontRoomsStructuresSP1Mode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    if (!ErrorMessage.IsEmpty()) return;
    auto& World = *GetWorld();
    if (!Scene.Build(World,Path))
    {
        ErrorMessage=TEXT("The SP1 authored slide scene could not load its original assets.");
        return;
    }

    const bool bToday = FrontRoomsStructuresGallery::AssetsToday(World);
    Scene.SetUpperAssetsToday(bToday);
    constexpr auto Slide = FrontRoomsGalleryDryHid::District::Slide;
    DryHid = FrontRoomsStructuresGallery::DryHidSession(World, Slide);
    if (auto* Session = DryHid.Get())
    {
        Session->SelectBuild(World, Slide, FrontRoomsGalleryDryHid::SourceSignature(!bToday));
        Scene.RestoreDryHid(*Session, World);
    }
}

void AFrontRoomsStructuresSP1Mode::RestartPlayer(AController* Player)
{
    if (!Scene.IsBuilt() || !Player) return;
    const auto Stop = Source::Stops()[0];
    const FVector Centre = ToWorld(Stop.floor) + FVector::UpVector * (PlayerHeightCm * .5f + Source::TeleportLift * 100.f);
    const FRotator Rotation = View(Stop.yaw, Stop.pitch);
    RestartPlayerAtTransform(Player, FTransform(Rotation, Centre));
    Player->SetControlRotation(Rotation);
    if (auto* Walker=Cast<AFrontRoomsStructuresSP1Walker>(Player->GetPawn()))
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]
        {
            Walker->SetRelayBody(true);
            return true;
        });
}

void AFrontRoomsStructuresSP1Mode::UpdateSlideView(const AFrontRoomsStructuresSP1Walker& Walker, bool bRed, float DeltaSeconds)
{
    const auto& World = *GetWorld();
    const auto* Player = Cast<APlayerController>(Walker.GetController());
    constexpr auto Slide = FrontRoomsGalleryDryHid::District::Slide;
    auto* Session = DryHid.Get();
    const bool bToday = FrontRoomsStructuresGallery::AssetsToday(World);
    if (bToday != Scene.UsesTodayWallAssets())
    {
        Scene.SetUpperAssetsToday(bToday);
        if (Session) Session->SelectBuild(World, Slide, FrontRoomsGalleryDryHid::SourceSignature(!bToday));
    }
    const bool bChangedAssets = Player && World.URL.HasOption(TEXT("StructuresGallery")) &&
        Player->WasInputKeyJustPressed(EKeys::Semicolon);
    const bool bStopOrTravel = Player && (FrontRoomsStructuresGallery::NumberedTravelRequested(*Player) ||
        Player->WasInputKeyJustPressed(EKeys::R) || Player->WasInputKeyJustPressed(EKeys::LeftBracket) ||
        Player->WasInputKeyJustPressed(EKeys::RightBracket));
    const bool bShift = Player && (Player->IsInputKeyDown(EKeys::LeftShift) || Player->IsInputKeyDown(EKeys::RightShift));
    const bool bHigherPriority = bChangedAssets || bStopOrTravel ||
        (Player && FrontRoomsStructuresGallery::LampModeRequested(*Player));
    const bool bHome = Player && !bHigherPriority && !bShift && Player->WasInputKeyJustPressed(EKeys::Home);
    if (Player && !bHigherPriority && !bHome)
    {
        // Keys dispatches L then N. Two edges in one frame perform two toggles.
        if (Player->WasInputKeyJustPressed(EKeys::L)) Scene.ToggleNight();
        if (Player->WasInputKeyJustPressed(EKeys::N)) Scene.ToggleNight();
    }
    if (Session && bHome) Session->Home(World, Slide, bShift);
    TOptional<float> GalleryMains;
    if (Session)
    {
        const auto Frame = Session->TickFor(World, Slide, DeltaSeconds);
        GalleryMains = Frame ? Frame->mains : 1.f;
        DeltaSeconds = Frame ? Frame->deltaSeconds : 0.f;
    }
    Scene.UpdateWallLampLine(static_cast<float>(World.GetTimeSeconds()), DeltaSeconds, bHome && !Session, bShift,
        FrontRoomsStructuresGallery::GameLampModes(World), GalleryMains);
    Scene.SetSignal(bRed);
    Scene.RefreshLod(Walker.GetSlideFeet() + FVector::UpVector * (Source::StandingEye * 100.f),
        FMath::Tan(FMath::DegreesToRadians(AspectVerticalFovDegrees * .5f)));
}

float AFrontRoomsStructuresSP1Mode::ReadPoolMains() const
{
    const auto& World = *GetWorld();
    if (auto* Session = DryHid.Get())
    {
        const auto Frame = Session->TickFor(World, FrontRoomsGalleryDryHid::District::Slide, 0.f);
        return Frame ? Frame->mains : 1.f;
    }
    return Scene.ReadWallLampMains(static_cast<float>(World.GetTimeSeconds()));
}

void AFrontRoomsStructuresSP1Mode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Session = DryHid.Get(); Session && Reason == EEndPlayReason::LevelTransition)
        Scene.SaveDryHid(*Session, *GetWorld());
    Scene.Reset();
    Super::EndPlay(Reason);
}
