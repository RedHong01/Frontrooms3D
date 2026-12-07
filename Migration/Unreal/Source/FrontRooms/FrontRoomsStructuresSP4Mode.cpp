#include "FrontRoomsStructuresSP4Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "../../../UnrealCore/FrontRoomsStructuresSP4Controls.hpp"
#include "FrontRoomsProceduralLighting.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    namespace Source=frontrooms::structures::sp4;
    FVector Cm(Source::V V) { return FVector(V.z,V.x,V.y)*100.; }
    FRotator Rotation(Source::Observation At) { return FRotator(-At.pitch,At.yaw,0.); }
    constexpr float HalfHeightCm(bool bRelay)
    {
        return (bRelay?Source::RelayBody:Source::PlayerBody)*50.f;
    }
}

AFrontRoomsSP4Walker::AFrontRoomsSP4Walker()
{
    // Unity's perspective FOV is vertical. Native's FOV is horizontal at the
    // reference aspect, with the inherited vertical constraint for resizes.
    constexpr float Aspect=16.f/9.f;
    const float Horizontal=FMath::RadiansToDegrees(2.f*FMath::Atan(
        FMath::Tan(FMath::DegreesToRadians(Source::VerticalFieldOfView*.5f))*Aspect));
    FrontRoomsCamera->SetAspectRatio(Aspect);
    FrontRoomsCamera->SetFieldOfView(Horizontal);
    auto& Post=FrontRoomsCamera->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;
    Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=0.f; // The Office volume's source in-bounds exposure.
}

void AFrontRoomsSP4Walker::CalcCamera(float DeltaSeconds,FMinimalViewInfo& View)
{
    Super::CalcCamera(DeltaSeconds,View);
    View.PerspectiveNearClipPlane=Source::SourceNearPlane*100.f;
}

bool AFrontRoomsSP4Walker::IsRelayBody() const
{
    return FMath::IsNearlyEqual(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(),HalfHeightCm(true));
}

bool AFrontRoomsSP4Walker::SetRelayBody(bool bEnabled)
{
    auto& Capsule=*GetCapsuleComponent();
    const float Previous=Capsule.GetUnscaledCapsuleHalfHeight();
    const float NewHalf=HalfHeightCm(bEnabled);
    if (Previous==NewHalf) return true;
    const FVector Destination=GetActorLocation()+FVector(0.,0.,NewHalf-Previous);
    // Physically fit the enlarged body at its current feet before a local
    // change. Shrinking restores the original capsule at the same feet.
    if (bEnabled && GetWorld()->OverlapBlockingTestByProfile(Destination,FQuat::Identity,
        Capsule.GetCollisionProfileName(),FCollisionShape::MakeCapsule(Capsule.GetUnscaledCapsuleRadius(),NewHalf),
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP4RelayBody),false,this))) return false;
    SetActorLocation(Destination,false,nullptr,ETeleportType::TeleportPhysics);
    Capsule.SetCapsuleHalfHeight(NewHalf,true);
    FrontRoomsCamera->SetRelativeLocation(FVector(0.,0.,Source::PlayerEye*100.f-NewHalf));
    return true;
}

void AFrontRoomsSP4Walker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::LeftBracket,IE_Pressed,this,&AFrontRoomsSP4Walker::PreviousStop);
    Input->BindKey(EKeys::RightBracket,IE_Pressed,this,&AFrontRoomsSP4Walker::NextStop);
    Input->BindKey(EKeys::R,IE_Pressed,this,&AFrontRoomsSP4Walker::RepeatStop);
    Input->BindKey(EKeys::C,IE_Pressed,this,&AFrontRoomsSP4Walker::ToggleBody);
}

void AFrontRoomsSP4Walker::PreviousStop()
{
    if (auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>()) Mode->Step(*this,-1);
}

void AFrontRoomsSP4Walker::NextStop()
{
    if (auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>()) Mode->Step(*this,1);
}

void AFrontRoomsSP4Walker::RepeatStop()
{
    if (auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>()) Mode->Repeat(*this);
}

void AFrontRoomsSP4Walker::ToggleBody()
{
    SetRelayBody(!IsRelayBody());
}

AFrontRoomsStructuresSP4Mode::AFrontRoomsStructuresSP4Mode()
{
    DefaultPawnClass=AFrontRoomsSP4Walker::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}

void AFrontRoomsStructuresSP4Mode::InitGame(const FString& Map,const FString& Options,FString& Error)
{
    Super::InitGame(Map,Options,Error);
    if (!Error.IsEmpty()) return;
    FActorSpawnParameters Spawn;
    Spawn.Name=TEXT("FrontRoomsSP4Office");
    District=GetWorld()->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    if (!District)
    {
        Error=TEXT("Could not create the SP4 Office district.");
        return;
    }

    auto* Root=NewObject<USceneComponent>(District,TEXT("SP4Site"));
    District->AddInstanceComponent(Root);
    District->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(Cm(Source::Site));
    const int32 FirstOrdinal=FMath::Max(0,UGameplayStatics::GetIntOption(Options,TEXT("SP4FirstLampOrdinal"),0));
    if (!FrontRoomsStructuresSP4::BuildFullPlate(*District,*Root,Scene,FirstOrdinal))
    {
        Error=Scene.Error;
        District->Destroy();
        District=nullptr;
        return;
    }
    Scene.SetAssetsToday(FrontRoomsStructuresGallery::AssetsToday(*GetWorld()));
}

void AFrontRoomsStructuresSP4Mode::RestartPlayer(AController* Player)
{
    if (!Player || !District) return;
    const auto At=Source::Observe(Source::OfficeStops.front());
    const auto Facing=Rotation(At);
    RestartPlayerAtTransform(Player,FTransform(FRotator(0.,Facing.Yaw,0.),
        Cm(At.feet)+FVector(0.,0.,HalfHeightCm(false))));
    if (auto* Walker=Cast<AFrontRoomsSP4Walker>(Player->GetPawn()))
    {
        Visit(*Walker,0);
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]{return Walker->SetRelayBody(true);});
    }
}

void AFrontRoomsStructuresSP4Mode::Visit(AFrontRoomsSP4Walker& Walker,int32 Index)
{
    StopIndex=Source::WrapStop(Index);
    const auto At=Source::Observe(Source::OfficeStops[StopIndex]);
    const FRotator Facing=Rotation(At);
    const FVector Centre=Cm(At.feet)+FVector(0.,0.,Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
    auto* Movement=Walker.GetCharacterMovement();
    Walker.ConsumeMovementInputVector();
    Movement->StopMovementImmediately();
    Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    Walker.SetActorLocationAndRotation(Centre,FRotator(0.,Facing.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
    if (auto* Player=Walker.GetController()) Player->SetControlRotation(Facing);

#if WITH_DEV_AUTOMATION_TESTS
    const auto& Capsule=*Walker.GetCapsuleComponent();
    LastPlacement.Feet=Walker.GetActorLocation()-FVector(0.,0.,Capsule.GetUnscaledCapsuleHalfHeight());
    LastPlacement.Eye=Walker.FrontRoomsCamera->GetComponentLocation();
    LastPlacement.Control=Walker.GetControlRotation();
    LastPlacement.Stop=StopIndex;
    LastPlacement.bInitialOverlap=GetWorld()->OverlapBlockingTestByProfile(Centre,FQuat::Identity,
        Capsule.GetCollisionProfileName(),FCollisionShape::MakeCapsule(Capsule.GetUnscaledCapsuleRadius(),
        Capsule.GetUnscaledCapsuleHalfHeight()),FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP4Stop),false,&Walker));
#endif
}

void AFrontRoomsStructuresSP4Mode::Step(AFrontRoomsSP4Walker& Walker,int32 Direction)
{
    Visit(Walker,StopIndex+Direction);
}

void AFrontRoomsStructuresSP4Mode::Repeat(AFrontRoomsSP4Walker& Walker)
{
    Visit(Walker,StopIndex);
}

FString AFrontRoomsStructuresSP4Mode::GetStopName() const
{
    return UTF8_TO_TCHAR(Source::OfficeStops[StopIndex].name);
}

void AFrontRoomsStructuresSP4Mode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Player=GetWorld()->GetFirstPlayerController();
    auto* Walker=Player?Cast<AFrontRoomsSP4Walker>(Player->GetPawn()):nullptr;
    if (!Walker || !District) return;
    Scene.SetAssetsToday(FrontRoomsStructuresGallery::AssetsToday(*GetWorld()));
    const double Feet=Walker->GetActorLocation().Z-Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    if (Feet<Cm(Source::Site).Z+Source::FallRecovery*100.f) Visit(*Walker,0);
    FMinimalViewInfo View;
    Walker->CalcCamera(0.f,View);
    Scene.Tick(DeltaSeconds,View.Location,true,false,FrontRoomsProceduralLighting::GetReduceFlashing(),
        FrontRoomsStructuresGallery::GameLampModes(*GetWorld()));
}

void AFrontRoomsStructuresSP4Mode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(District) && !District->IsActorBeingDestroyed())
    {
        Scene.Reset(*District);
        District->Destroy();
    }
    District=nullptr;
    Super::EndPlay(Reason);
}
