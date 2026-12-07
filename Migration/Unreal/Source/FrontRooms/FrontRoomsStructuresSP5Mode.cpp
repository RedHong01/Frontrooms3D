#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP5SignHardware.h"
#include "Kismet/GameplayStatics.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;
    constexpr int32 StopCount = 6;
    static_assert(std::tuple_size_v<decltype(Source::Stops())> == StopCount);

    AFrontRoomsStructuresSP5Mode* FindRun(const AActor& Actor)
    {
        return Actor.GetWorld() ? Actor.GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
    }
}

void AFrontRoomsStructuresSP5Walker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->RemoveActionBinding(TEXT("Interact"), IE_Pressed);
    Input->BindKey(EKeys::E, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::UseGoal);
    Input->BindKey(EKeys::T, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::TogglePower);
    Input->BindKey(EKeys::L, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::TogglePower);
    Input->BindKey(EKeys::R, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::RepeatStop);
    Input->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::PreviousStop);
    Input->BindKey(EKeys::RightBracket, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::NextStop);
    Input->BindKey(EKeys::C, IE_Pressed, this, &AFrontRoomsStructuresSP5Walker::ToggleRelayBody);
}

FVector AFrontRoomsStructuresSP5Walker::GetFeet() const
{
    return GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void AFrontRoomsStructuresSP5Walker::GoToStop(int32 Index)
{
    StopIndex = FMath::Clamp(Index, 0, StopCount - 1);
    if (auto* Run = FindRun(*this)) Run->RememberStop(StopIndex);
    const auto Stop = Source::Stops()[StopIndex];
    const auto Rotation = View(Stop);
    const auto Centre = ToWorld(Stop.floor) + FVector::UpVector * (GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + SpawnLift);
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocationAndRotation(Centre, FRotator(0., Rotation.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* Driver = GetController()) Driver->SetControlRotation(Rotation);
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

void AFrontRoomsStructuresSP5Walker::RepeatStop() { GoToStop(StopIndex); }
void AFrontRoomsStructuresSP5Walker::PreviousStop() { GoToStop((StopIndex + StopCount - 1) % StopCount); }
void AFrontRoomsStructuresSP5Walker::NextStop() { GoToStop((StopIndex + 1) % StopCount); }

void AFrontRoomsStructuresSP5Walker::ToggleRelayBody()
{
    SetRelayBody(!bRelay);
}

void AFrontRoomsStructuresSP5Walker::SetRelayBody(bool bEnabled)
{
    const FVector Feet = GetFeet();
    bRelay = bEnabled;
    const float HalfHeight = (bRelay ? RelayHeight : PlayerHeight) * .5f;
    GetCapsuleComponent()->SetCapsuleHalfHeight(HalfHeight, false);
    FrontRoomsCamera->SetRelativeLocation(FVector(0., 0., Source::StandingEye * 100.f - HalfHeight));
    SetActorLocation(Feet + FVector::UpVector * HalfHeight, false, nullptr, ETeleportType::TeleportPhysics);
    GetCapsuleComponent()->UpdateOverlaps();
}

void AFrontRoomsStructuresSP5Walker::TogglePower()
{
    if (const auto* Player=Cast<APlayerController>(GetController());
        Player && FrontRoomsStructuresGallery::LampModeRequested(*Player)) return;
    if (auto* Run = FindRun(*this)) Run->GetScene().TogglePower();
}

FrontRoomsStructuresSP5::Source::GoalPrompt AFrontRoomsStructuresSP5Walker::DescribeGoal() const
{
    if (const auto* Run = FindRun(*this); Run && FrontRoomsCamera)
        return Run->GetScene().Describe(*this, FrontRoomsCamera->GetComponentLocation(), GetControlRotation().Vector());
    return Source::GoalPrompt::None;
}

void AFrontRoomsStructuresSP5Walker::UseGoal()
{
    if (auto* Run = FindRun(*this); Run && FrontRoomsCamera)
        Run->GetScene().Use(*this, FrontRoomsCamera->GetComponentLocation(), GetControlRotation().Vector());
}

void AFrontRoomsStructuresSP5Walker::Tick(float Seconds)
{
    Super::Tick(Seconds);
    auto* Run = FindRun(*this);
    if (!Run || !GetController()) return;
    const auto Feet = ToLocal(GetFeet());
    if (Feet.y < Source::Bay - 3.f)
    {
        GoToStop(0);
        return;
    }
    Run->GetScene().Tick(Feet.z,Seconds,FrontRoomsCamera->GetComponentLocation(),
        FrontRoomsStructuresGallery::GameLampModes(*GetWorld()));
}

AFrontRoomsStructuresSP5Mode::AFrontRoomsStructuresSP5Mode()
{
    DefaultPawnClass = AFrontRoomsStructuresSP5Walker::StaticClass();
}

void AFrontRoomsStructuresSP5Mode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    if (!ErrorMessage.IsEmpty()) return;
    bAuthoredLights = UGameplayStatics::GetIntOption(Options, TEXT("SP5AuthoredLights"), 0) == 1;
    FirstShadowOrdinal = FMath::Max(0, UGameplayStatics::GetIntOption(Options, TEXT("SP5FirstLampOrdinal"), 40));
    bTodayAssets = FrontRoomsStructuresGallery::AssetsToday(*GetWorld());
    const FString ClosetOption = UGameplayStatics::ParseOption(Options, TEXT("SP5Closet"));
    const bool bTodayCloset = ClosetOption.IsEmpty() ? bTodayAssets : ClosetOption.Equals(TEXT("Today"), ESearchCase::IgnoreCase);
    const auto Closet = bTodayCloset ? FrontRoomsStructuresSP5::EClosetVariant::Today : FrontRoomsStructuresSP5::EClosetVariant::New;
    if (!Scene.Build(*GetWorld(), bAuthoredLights, FirstShadowOrdinal, Closet, bTodayAssets))
    {
        ErrorMessage = TEXT("SP5 could not load the authored dry Run B scene assets.");
        return;
    }
    if (bTodayAssets)
    {
        UE_LOG(LogTemp, Display, TEXT("SP5 TODAY dry comparison switches the closet and loading-dock props with the original board."));
    }
    else if (bTodayCloset)
    {
        UE_LOG(LogTemp, Display, TEXT("SP5 TODAY comparison is scoped to the entrance closet and its original comparison board."));
    }
    if (const auto* Session = GallerySession(); Session && Session->bSavedToday == bTodayAssets)
        Scene.Restore(Session->SavedState);
    if (const auto* District=Scene.GetSceneActor())
        FrontRoomsStructuresSP5SignHardware::SetMetricsVisible(*District,
            FrontRoomsStructuresGallery::MetricsVisible(*GetWorld()));
}

void AFrontRoomsStructuresSP5Mode::RestartPlayer(AController* Player)
{
    if (!Player || !Scene.IsBuilt()) return;
    const auto* Session = GallerySession();
    const bool bNumbered=FrontRoomsStructuresGallery::NumberedArrival(*GetWorld());
    const int32 Index = !bNumbered && Session && Session->bSavedToday == bTodayAssets ? Session->SavedStop : 0;
    const auto Stop = Source::Stops()[Index];
    const FRotator Rotation = View(Stop);
    const FVector Centre = ToWorld(Stop.floor) + FVector::UpVector * (PlayerHeight * .5f + SpawnLift);
    RestartPlayerAtTransform(Player, FTransform(Rotation, Centre));
    if (auto* Walker=Cast<AFrontRoomsStructuresSP5Walker>(Player->GetPawn()))
    {
        Walker->SetStartingStop(Index);
        if (bNumbered) RememberStop(Index);
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]
        {
            Walker->SetRelayBody(true);
            return true;
        });
    }
    Player->SetControlRotation(Rotation);
}

UFrontRoomsStructuresSP5Session* AFrontRoomsStructuresSP5Mode::GallerySession() const
{
    if (!GetWorld() || !GetWorld()->URL.HasOption(TEXT("StructuresGallery"))) return nullptr;
    auto* Game = GetGameInstance();
    return Game ? Game->GetSubsystem<UFrontRoomsStructuresSP5Session>() : nullptr;
}

void AFrontRoomsStructuresSP5Mode::RememberStop(int32 Index)
{
    if (auto* Session = GallerySession()) Session->SavedStop = Index;
}

bool AFrontRoomsStructuresSP5Mode::RebuildDryAssets(AFrontRoomsStructuresSP5Walker& Walker, bool bToday)
{
    auto* Driver = Walker.GetController();
    if (!Driver || !Scene.IsBuilt() || bTodayAssets == bToday) return false;

    // The new source district starts with a closed goal and ordinary power. Keep the old scene if loading fails.
    FrontRoomsStructuresSP5::FScene Next;
    const auto Closet = bToday ? FrontRoomsStructuresSP5::EClosetVariant::Today : FrontRoomsStructuresSP5::EClosetVariant::New;
    if (!Next.Build(*GetWorld(), bAuthoredLights, FirstShadowOrdinal, Closet, bToday)) return false;

    const auto Position = Walker.GetActorLocation();
    const auto Aim = Driver->GetControlRotation();
    Scene.Leave();
    Scene.Reset();
    Scene = MoveTemp(Next);
    bTodayAssets = bToday;
    if (const auto* District = Scene.GetSceneActor())
        FrontRoomsStructuresSP5SignHardware::SetMetricsVisible(*District, FrontRoomsStructuresGallery::MetricsVisible(*GetWorld()));

    // Source RefreshCurrent keeps the same walker and stop and clears movement at the exact previous feet.
    Walker.GetCharacterMovement()->StopMovementImmediately();
    Walker.SetActorLocationAndRotation(Position, FRotator(0., Aim.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
    Driver->SetControlRotation(Aim);
    Walker.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    UE_LOG(LogTemp, Display, TEXT("SP5 switched to %s for the closet, dock props and original comparison board at stop %d."),
        bToday ? TEXT("TODAY") : TEXT("NEW"), Walker.GetStop());
    return true;
}

void AFrontRoomsStructuresSP5Mode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Session = GallerySession(); Session && Scene.IsBuilt())
    {
        Session->SavedState = Scene.Leave();
        Session->bSavedToday = bTodayAssets;
    }
    Scene.Reset();
    Super::EndPlay(Reason);
}
