#include "FrontRoomsStructuresKitRowMode.h"
#include "FrontRoomsGrade.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRoomAmbient.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "SceneView.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
    namespace Kit=FrontRoomsStructuresKitRow;
    namespace Source=Kit::Source;
    constexpr float EyeCm=162.f, PlayerHalf=87.5f, RelayHalf=102.5f, StopLift=2.f;
    constexpr float NearClipCm=6.f, VerticalFov=76.f, Aspect=16.f/9.f;

    FRotator Facing(const Source::Stop& At) { return FRotator(-At.pitch,At.yaw,0.); }

    const TCHAR* const StopNames[]={
        TEXT("到达点：Level 0 版，从西头看过去"),
        TEXT("Level 0 版：台子正面"),
        TEXT("Level 0 版：空洞边"),
        TEXT("瓷砖版，从西头看过去"),
        TEXT("瓷砖版：台子正面"),
        TEXT("瓷砖版：空洞边")
    };
}

AFrontRoomsStructuresKitRowWalker::AFrontRoomsStructuresKitRowWalker()
{
    const float Horizontal=FMath::RadiansToDegrees(2.f*FMath::Atan(
        FMath::Tan(FMath::DegreesToRadians(VerticalFov*.5f))*Aspect));
    FrontRoomsCamera->SetAspectRatio(Aspect);
    FrontRoomsCamera->SetFieldOfView(Horizontal);
}

void AFrontRoomsStructuresKitRowWalker::CalcCamera(float DeltaSeconds,FMinimalViewInfo& View)
{
    Super::CalcCamera(DeltaSeconds,View);
    View.PerspectiveNearClipPlane=NearClipCm;
}

void AFrontRoomsStructuresKitRowWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::LeftBracket,IE_Pressed,this,&AFrontRoomsStructuresKitRowWalker::ChangeStop<-1>);
    Input->BindKey(EKeys::RightBracket,IE_Pressed,this,&AFrontRoomsStructuresKitRowWalker::ChangeStop<1>);
    Input->BindKey(EKeys::R,IE_Pressed,this,&AFrontRoomsStructuresKitRowWalker::ChangeStop<0>);
    Input->BindKey(EKeys::C,IE_Pressed,this,&AFrontRoomsStructuresKitRowWalker::ToggleBody);
}

template<int32 Offset>
void AFrontRoomsStructuresKitRowWalker::ChangeStop()
{
    GoToStop(Stop+Offset);
}

void AFrontRoomsStructuresKitRowWalker::GoToStop(int32 Index)
{
    const auto Stops=Source::Stops();
    const int32 Count=static_cast<int32>(Stops.size());
    Stop=(Index%Count+Count)%Count;
    const auto& At=Stops[Stop];
    const FRotator View=Facing(At);
    const float Half=GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const FVector Centre=Kit::ToWorld(At.floor)+FVector(0.,0.,Half+StopLift);
    ConsumeMovementInputVector();
    GetCharacterMovement()->StopMovementImmediately();
    SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    SetActorLocationAndRotation(Centre,FRotator(0.,View.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
    if(auto* Player=GetController())Player->SetControlRotation(View);
}

void AFrontRoomsStructuresKitRowWalker::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Half=GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const auto Feet=Kit::ToLocal(GetActorLocation()-FVector(0.,0.,Half));
    if(Feet.y<Source::BelowY(Source::Hall::Tile)-3.f)GoToStop(0);
    // Halfway through the gap between the halls.
    const bool bPool=Feet.z>=12.f;
    BaseLook->SetLook(bPool?FrontRoomsGrade::EZone::DisplayPool:FrontRoomsGrade::EZone::Level0);
    using FrontRoomsRoomAmbient::ESet;
    FrontRoomsRoomAmbient::Want(GetWorld(),bPool?ESet::DisplayPool:ESet::Level0);
}

bool AFrontRoomsStructuresKitRowWalker::IsRelayBody() const
{
    return FMath::IsNearlyEqual(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(),RelayHalf);
}

FString AFrontRoomsStructuresKitRowWalker::GetStopName() const
{
    return StopNames[Stop];
}

void AFrontRoomsStructuresKitRowWalker::ToggleBody()
{
    SetRelayBody(!IsRelayBody());
}

bool AFrontRoomsStructuresKitRowWalker::SetRelayBody(bool bEnabled)
{
    auto& Capsule=*GetCapsuleComponent();
    const float Half=Capsule.GetUnscaledCapsuleHalfHeight();
    const float Target=bEnabled?RelayHalf:PlayerHalf;
    const FVector At=GetActorLocation()+FVector(0.,0.,Target-Half);
    if(Target>Half && GetWorld()->OverlapBlockingTestByProfile(At,FQuat::Identity,
        Capsule.GetCollisionProfileName(),FCollisionShape::MakeCapsule(Capsule.GetUnscaledCapsuleRadius(),Target),
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsKitRowBodyFit),false,this)))return false;
    SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    Capsule.SetCapsuleHalfHeight(Target,true);
    FrontRoomsCamera->SetRelativeLocation(FVector(0.,0.,EyeCm-Target));
    return true;
}

AFrontRoomsStructuresKitRowMode::AFrontRoomsStructuresKitRowMode()
{
    DefaultPawnClass=AFrontRoomsStructuresKitRowWalker::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}

void AFrontRoomsStructuresKitRowMode::InitGame(const FString& MapName,const FString& Options,FString& Error)
{
    Super::InitGame(MapName,Options,Error);
    constexpr int32 DefaultOrdinal=FrontRoomsStructuresKitLights::Source::FirstHubOrdinal;
    const int32 FirstOrdinal=FMath::Max(0,UGameplayStatics::GetIntOption(Options,TEXT("KitFirstLampOrdinal"),DefaultOrdinal));
    if(Error.IsEmpty() && (!Scene.Build(*GetWorld()) || !Lights.Build(*GetWorld(),FirstOrdinal) ||
        !Presentation.Build(*GetWorld()) || !TileFinish.Build(*GetWorld())))
    {
        Error=TEXT("The original KIT hall, fixture kit, finish or signs could not be mounted.");
        TileFinish.Reset();
        Presentation.Reset();
        Lights.Reset();
        Scene.Reset();
        UE_LOG(LogTemp,Error,TEXT("%s"),*Error);
    }
}

void AFrontRoomsStructuresKitRowMode::RestartPlayer(AController* Player)
{
    if(!Player || !Scene.IsBuilt())return;
    const auto At=Source::Stops().front();
    RestartPlayerAtTransform(Player,FTransform(FRotator(0.,At.yaw,0.),
        Kit::ToWorld(At.floor)+FVector(0.,0.,PlayerHalf+StopLift)));
    if (auto* Walker=Cast<AFrontRoomsStructuresKitRowWalker>(Player->GetPawn()))
    {
        Walker->GoToStop(0);
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]{return Walker->SetRelayBody(true);});
    }
}

void AFrontRoomsStructuresKitRowMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Player=GetWorld()->GetFirstPlayerController();
    if(!Player || !Scene.IsBuilt())return;
    FVector ViewLocation;
    FRotator Facing;
    Player->GetPlayerViewPoint(ViewLocation,Facing);
    FSceneViewProjectionData Projection;
    FConvexVolume Frustum;
    const auto* Local=Player->GetLocalPlayer();
    const bool bHasView=Local && Local->ViewportClient && Local->ViewportClient->Viewport &&
        Local->GetProjectionData(Local->ViewportClient->Viewport,Projection);
    if(bHasView)GetViewFrustumBounds(Frustum,Projection.ComputeViewProjectionMatrix(),true,true);
    Lights.Tick(DeltaSeconds,ViewLocation,true,FrontRoomsProceduralLighting::GetReduceFlashing(),[&](FVector Position)
    {
        return !bHasView || Frustum.IntersectSphere(Position,70.f);
    },false,FrontRoomsStructuresGallery::GameLampModes(*GetWorld()));
}

void AFrontRoomsStructuresKitRowMode::EndPlay(const EEndPlayReason::Type Reason)
{
    TileFinish.Reset();
    Presentation.Reset();
    Lights.Reset();
    Scene.Reset();
    Super::EndPlay(Reason);
}
