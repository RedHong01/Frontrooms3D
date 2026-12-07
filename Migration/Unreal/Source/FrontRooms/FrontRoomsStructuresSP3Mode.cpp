#include "FrontRoomsStructuresSP3Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "FrontRoomsAuthoredReflection.h"
#include "FrontRoomsProceduralLighting.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3Background.hpp"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "ConvexVolume.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"

namespace
{
    struct FStop
    {
        FVector SourceFloor;
        double Yaw;
        double Pitch;
        FVector FloorCm() const { return FVector(SourceFloor.Z, SourceFloor.X, SourceFloor.Y) * 100.; }
        FRotator Direction() const { return FRotator(-Pitch, Yaw, 0.); }
    };

    // The original authored district's fifteen stops, measured in the
    // pinned Unity play session. The eastern extensions have their own builders.
    const FStop Stops[] = {
        {{1.5, 0., 10.5}, 90., 0.},
        {{9., 0., 10.7}, 0., 30.},
        {{32., 0., 10.7}, -13.547958, 25.213917},
        {{33., -2.4, 15.5}, -131.987213, -11.593330},
        {{45., 0., 9.}, -18.434948, -30.},
        {{46.5, 0., 12.}, -99.833473, -20.063253},
        {{11.6, 0., 6.6}, -128.156967, 10.500436},
        {{27.6, 0., 4.6}, 90.830116, -4.804374},
        {{29., 2.7, 7.8}, 170.980667, 26.063982},
        {{56., 0., 7.6}, 23.051249, 13.857030},
        {{84., 0., 7.6}, 0., 2.194370},
        {{103.5, 0., 7.6}, 52.263172, 3.227470},
        {{147.8, 0., 6.8}, 44.999897, 20.493534},
        {{178.5, 0., 7.4}, -24.057444, -14.447288},
        {{202.5, 0., 7.5}, -33.690067, 14.612267},
    };
    constexpr float PlayerHalfHeight = 87.5f;
    constexpr float RelayHalfHeight = 102.5f;
    constexpr float FallRecoveryCm = -540.f;
    constexpr float SourceStartClearanceCm = 2.f;

    FVector CentreForStop(int32 Index, double HalfHeight)
    {
        return Stops[Index].FloorCm() + FVector(0., 0., HalfHeight + SourceStartClearanceCm);
    }

    FKey NavigationKey(const APlayerController& Player)
    {
        for (const auto& Key : {EKeys::R,EKeys::LeftBracket,EKeys::RightBracket})
            if (Player.WasInputKeyJustPressed(Key)) return Key;
        return EKeys::Invalid;
    }
}

AFrontRoomsSP3Walker::AFrontRoomsSP3Walker()
{
    auto& Post = FrontRoomsCamera->PostProcessSettings;
    // Source URP has a fixed +0.15 EV base. The Tall preset changes the reflection box.
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Post.AutoExposureApplyPhysicalCameraExposure = false;
}

bool AFrontRoomsSP3Walker::SetRelayBody(bool bEnabled)
{
    auto& Body = *GetCapsuleComponent();
    const float HalfHeight = bEnabled ? RelayHalfHeight : PlayerHalfHeight;
    const FVector Goal = GetActorLocation() + FVector(0., 0., HalfHeight - Body.GetUnscaledCapsuleHalfHeight());
    if (GetWorld()->OverlapBlockingTestByProfile(Goal, FQuat::Identity, Body.GetCollisionProfileName(),
        FCollisionShape::MakeCapsule(Body.GetUnscaledCapsuleRadius(), HalfHeight),
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsStructureRelayBody), false, this))) return false;
    SetActorLocation(Goal, false, nullptr, ETeleportType::TeleportPhysics);
    Body.SetCapsuleHalfHeight(HalfHeight, true);
    FrontRoomsCamera->SetRelativeLocation(FVector(0., 0., 162. - HalfHeight));
    return true;
}

void AFrontRoomsSP3Walker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    for (const auto& Key : {EKeys::R,EKeys::LeftBracket,EKeys::RightBracket})
        Input->BindKey(Key,IE_Pressed,this,&AFrontRoomsSP3Walker::Navigate);
    Input->BindKey(EKeys::C, IE_Pressed, this, &AFrontRoomsSP3Walker::ToggleBody);
}

void AFrontRoomsSP3Walker::Navigate(FKey Key)
{
    const auto* Player=Cast<APlayerController>(GetController());
    if (!Player || LastNavigationFrame==GFrameCounter ||
        FrontRoomsStructuresGallery::NumberedTravelRequested(*Player) || NavigationKey(*Player)!=Key)
        return;

    if (auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>())
    {
        LastNavigationFrame=GFrameCounter;
        const int32 Offset=Key==EKeys::R?0:Key==EKeys::LeftBracket?-1:1;
        Mode->Step(*this,Offset);
    }
}

void AFrontRoomsSP3Walker::ToggleBody()
{
    const auto* Player=Cast<APlayerController>(GetController());
    if (Player && (FrontRoomsStructuresGallery::NumberedTravelRequested(*Player) || NavigationKey(*Player).IsValid()))
        return;
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>()) Mode->ToggleBody(*this);
}

AFrontRoomsStructuresSP3Mode::AFrontRoomsStructuresSP3Mode()
{
    DefaultPawnClass = AFrontRoomsSP3Walker::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

void AFrontRoomsStructuresSP3Mode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
    Super::InitGame(Map, Options, Error);
    if (!Error.IsEmpty()) return;

    FActorSpawnParameters Spawn;
    Spawn.Name = TEXT("StructuresSP3");
    District = GetWorld()->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    if (!District)
    {
        Error = TEXT("SP3 could not allocate its authored district.");
        return;
    }
    auto* Root = NewObject<USceneComponent>(District, TEXT("SP3Origin"));
    District->AddInstanceComponent(Root);
    District->SetRootComponent(Root);
    Root->RegisterComponent();

    FrontRoomsStructuresSP3::FOptions Parts;
    Parts.bV2 = Parts.bV4 = Parts.bComputerRamp = Parts.bSpiral = true;
    Parts.bF8FlatLid = true;
    if (!FrontRoomsStructuresSP3::Build(*District, *Root, Plate, Parts))
    {
        Error = Plate.Error.IsEmpty() ? TEXT("SP3 failed to assemble the authored rooms.") : Plate.Error;
        Plate.Reset(*District);
        District->Destroy();
        District = nullptr;
        return;
    }
    if (UGameplayStatics::GetIntOption(Options,TEXT("SP3AuthoredReflection"),0)==1) BindAuthoredBackground(*Root);
}

void AFrontRoomsStructuresSP3Mode::BindAuthoredBackground(USceneComponent& Root)
{
    constexpr TCHAR ProbeFolder[]=TEXT("/Game/FrontRooms/Structures/SP3/Reflections/");
    const auto ReadCube=[&](const TCHAR* Name)
    {
        const FString Path=FString(ProbeFolder)+Name+TEXT(".")+Name;
        return LoadObject<UTextureCube>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
    };
    Level0Background.Reset(ReadCube(TEXT("T_SP3Probe_Level0")));
    TallBackground.Reset(ReadCube(TEXT("T_SP3Probe_Tall")));
    if (!Level0Background.IsValid() || !TallBackground.IsValid())
    {
        UE_LOG(LogTemp,Warning,TEXT("SP3 authored background requires the existing Level0 and Tall cubemaps."));
        return;
    }
#if WITH_EDITOR
    Level0Background->BlockOnAnyAsyncBuild();
    TallBackground->BlockOnAnyAsyncBuild();
#endif
    auto* Volume=NewObject<UPostProcessComponent>(District,TEXT("SP3AuthoredBackground"),RF_Transient);
    namespace Source=frontrooms::migration::structures_sp3::background;
    auto* MID=FrontRoomsAuthoredReflection::Bind(*Volume,*Level0Background.Get(),Source::LinearGain(Source::Cube::Level0));
    if (!MID)
    {
        UE_LOG(LogTemp,Warning,TEXT("SP3 authored background requires the shared authored environment material."));
        return;
    }
    Background=MID;
    District->AddInstanceComponent(Volume);
    Volume->SetupAttachment(&Root);
    Volume->bUnbound=true;
    Volume->Priority=6.f;
    Volume->RegisterComponent();
}

void AFrontRoomsStructuresSP3Mode::ApplyAuthoredBackground(const AFrontRoomsSP3Walker& Walker)
{
    auto* MID=Background.Get();
    if (!MID || !District || !District->GetRootComponent()) return;
    const FVector Feet=Walker.GetActorLocation()-FVector::UpVector*Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Local=District->GetRootComponent()->GetComponentTransform().InverseTransformPosition(Feet);
    namespace Source=frontrooms::migration::structures_sp3::background;
    const auto Set=Source::AtUnrealCentimetres(Local.X,Local.Y);
    const bool bTall=Set==Source::Cube::Tall;
    if (bTall==bTallBackground) return;
    bTallBackground=bTall;
    FrontRoomsAuthoredReflection::Update(*MID,*(bTall?TallBackground.Get():Level0Background.Get()),Source::LinearGain(Set));
}

void AFrontRoomsStructuresSP3Mode::RestartPlayer(AController* Player)
{
    if (!District || !Player) return;
    const auto& Start = Stops[0];
    RestartPlayerAtTransform(Player, FTransform(Start.Direction(), CentreForStop(0, PlayerHalfHeight)));
    Player->SetControlRotation(Start.Direction());
    if (auto* Walker=Cast<AFrontRoomsSP3Walker>(Player->GetPawn()))
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]{return SetRelayBody(*Walker,true);});
}

void AFrontRoomsStructuresSP3Mode::Step(AFrontRoomsSP3Walker& Walker, int32 Direction)
{
    const int32 Count = UE_ARRAY_COUNT(Stops);
    Jump(Walker, (Stop + Direction + Count) % Count);
}

void AFrontRoomsStructuresSP3Mode::Jump(AFrontRoomsSP3Walker& Walker, int32 Index)
{
    Walker.GetCharacterMovement()->StopMovementImmediately();
    Walker.SetActorLocation(CentreForStop(Index, Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()),
        false, nullptr, ETeleportType::TeleportPhysics);
    if (auto* Player = Walker.GetController()) Player->SetControlRotation(Stops[Index].Direction());
    Stop = Index;
    ApplyAuthoredBackground(Walker);
#if WITH_DEV_AUTOMATION_TESTS
    const auto* Capsule=Walker.GetCapsuleComponent();
    const FVector Centre=Walker.GetActorLocation();
    AuthoredPlacement.Index=Index;
    AuthoredPlacement.SourceFeet=Stops[Index].FloorCm()+FVector(0.,0.,SourceStartClearanceCm);
    AuthoredPlacement.PlacedFeet=Centre-FVector(0.,0.,Capsule->GetUnscaledCapsuleHalfHeight());
    AuthoredPlacement.PlacedEye=Walker.FrontRoomsCamera->GetComponentLocation();
    AuthoredPlacement.bInitialOverlap=GetWorld()->OverlapBlockingTestByProfile(Centre,FQuat::Identity,
        Capsule->GetCollisionProfileName(),FCollisionShape::MakeCapsule(
        Capsule->GetUnscaledCapsuleRadius(),Capsule->GetUnscaledCapsuleHalfHeight()),
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP3AuthoredStop),false,&Walker));
#endif
}

void AFrontRoomsStructuresSP3Mode::ToggleBody(AFrontRoomsSP3Walker& Walker)
{
    SetRelayBody(Walker,!bRelayBody);
}

bool AFrontRoomsStructuresSP3Mode::SetRelayBody(AFrontRoomsSP3Walker& Walker,bool bEnabled)
{
    Plate.SetSpiralRelayBody(bEnabled);
    if (!Walker.SetRelayBody(bEnabled))
    {
        Plate.SetSpiralRelayBody(bRelayBody);
        return false;
    }
    bRelayBody=bEnabled;
    return true;
}

void AFrontRoomsStructuresSP3Mode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Player = GetWorld()->GetFirstPlayerController();
    auto* Walker = Player ? Cast<AFrontRoomsSP3Walker>(Player->GetPawn()) : nullptr;
    if (!Walker || !Plate.Lighting) return;
    if (Walker->GetActorLocation().Z - Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() < FallRecoveryCm)
        Jump(*Walker, 0);
    ApplyAuthoredBackground(*Walker);

    FVector Eye;
    FRotator Facing;
    Player->GetPlayerViewPoint(Eye, Facing);

    FSceneViewProjectionData Projection;
    FConvexVolume Frustum;
    const auto* Local = Player->GetLocalPlayer();
    const bool bValidProjection = Local && Local->ViewportClient && Local->ViewportClient->Viewport &&
        Local->GetProjectionData(Local->ViewportClient->Viewport, Projection);
    if (bValidProjection) GetViewFrustumBounds(Frustum, Projection.ComputeViewProjectionMatrix(), true, true);
    Plate.Lighting->Tick(DeltaSeconds, Eye, true, false,
        FrontRoomsProceduralLighting::GetReduceFlashing(), FrontRoomsStructuresGallery::GameLampModes(*GetWorld()),
        [&](const FVector& Lamp)
        {
            return !bValidProjection || Frustum.IntersectSphere(Lamp, 70.f);
        });
}
