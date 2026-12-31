#include "FrontRoomsStructuresSP2Mode.h"
#include "FrontRoomsStructuresDryHidSession.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "../../../UnrealCore/FrontRoomsStructuresWellStops.hpp"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "FrontRoomsStructuresWellArcadeArt.h"
#include "FrontRoomsStructuresWellB3Art.h"
#include "FrontRoomsStructuresWellB3GuardArt.h"
#include "FrontRoomsStructuresWellF1MeshGuard.h"
#include "FrontRoomsStructuresWellF2GlassGuard.h"
#include "FrontRoomsStructuresWellRelayWitness.h"
#include "Components/SphereComponent.h"
#include "../../../UnrealCore/FrontRoomsStructuresWellUpperDetails.hpp"

#include <type_traits>
#include "FrontRoomsPoolLook.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRoomAmbient.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "SceneView.h"
#include "FrontRoomsStructuresWellSurfaces.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
    namespace Well=frontrooms::migration::structures_well;
    namespace Source=Well::view;

    FVector Cm(Well::Point P) { return FVector(P.north,P.east,P.up)*100.; }

    FRotator Camera(Source::Placement P) { return FRotator(-P.sourcePitch,P.sourceYaw,0.); }

    constexpr float BodyHalfHeight(bool bRelay) { return bRelay?102.5f:87.5f; }

    TOptional<int32> NavigationOffset(const APlayerController& Player)
    {
        if (Player.WasInputKeyJustPressed(EKeys::R)) return 0;
        if (Player.WasInputKeyJustPressed(EKeys::LeftBracket)) return -1;
        if (Player.WasInputKeyJustPressed(EKeys::RightBracket)) return 1;
        return {};
    }

    void MountRelayWitnessCollision(AActor& Owner,USceneComponent& Root)
    {
        Well::upper::EmitServiceDetails([&](const auto& Piece)
        {
            if constexpr (std::is_same_v<std::remove_cvref_t<decltype(Piece)>,Well::upper::RelayWitness>)
            {
                // Source Unity capsule stands 1.75 m tall with radius .3 m. The .3 m sphere sits at the source's 1.90 m height.
                const FVector Floor=Cm(Piece.feet);
                auto* Body=NewObject<UCapsuleComponent>(&Owner,TEXT("SP2RelayWitnessBody"));
                Owner.AddInstanceComponent(Body);
                Body->SetupAttachment(&Root);
                Body->SetRelativeLocation(Floor+FVector(0.,0.,87.5));
                Body->InitCapsuleSize(30.f,87.5f);
                Body->SetCollisionProfileName(TEXT("BlockAll"));
                Body->SetGenerateOverlapEvents(false);
                Body->SetCanEverAffectNavigation(false);
                Body->RegisterComponent();
                auto* Head=NewObject<USphereComponent>(&Owner,TEXT("SP2RelayWitnessHead"));
                Owner.AddInstanceComponent(Head);
                Head->SetupAttachment(&Root);
                Head->SetRelativeLocation(Floor+FVector(0.,0.,190.));
                Head->InitSphereRadius(15.f);
                Head->SetCollisionProfileName(TEXT("BlockAll"));
                Head->SetGenerateOverlapEvents(false);
                Head->SetCanEverAffectNavigation(false);
                Head->RegisterComponent();
            }
        });
    }
}

AFrontRoomsSP2Walker::AFrontRoomsSP2Walker()
{
    constexpr float Aspect=16.f/9.f;
    const float Horizontal=FMath::RadiansToDegrees(2.f*FMath::Atan(
        FMath::Tan(FMath::DegreesToRadians(Source::VerticalFov*.5f))*Aspect));
    FrontRoomsCamera->SetAspectRatio(Aspect);
    FrontRoomsCamera->SetFieldOfView(Horizontal);
}

void AFrontRoomsSP2Walker::CalcCamera(float DeltaSeconds,FMinimalViewInfo& View)
{
    Super::CalcCamera(DeltaSeconds,View);
    View.PerspectiveNearClipPlane=Source::Near*100.f;
}

void AFrontRoomsSP2Walker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::LeftBracket,IE_Pressed,this,&AFrontRoomsSP2Walker::ChooseStop<-1>);
    Input->BindKey(EKeys::RightBracket,IE_Pressed,this,&AFrontRoomsSP2Walker::ChooseStop<1>);
    Input->BindKey(EKeys::R,IE_Pressed,this,&AFrontRoomsSP2Walker::ChooseStop<0>);
    Input->BindKey(EKeys::C,IE_Pressed,this,&AFrontRoomsSP2Walker::ToggleBody);
    Input->BindKey(EKeys::Home,IE_Pressed,this,&AFrontRoomsSP2Walker::DipPoolLine);
}

template<int32 Offset>
void AFrontRoomsSP2Walker::ChooseStop()
{
    const auto* Player=Cast<APlayerController>(GetController());
    if (!Player || LastNavigationFrame==GFrameCounter || FrontRoomsStructuresGallery::NumberedTravelRequested(*Player))
        return;

    const auto Requested=NavigationOffset(*Player);
    if (!Requested.IsSet() || Requested.GetValue()!=Offset) return;

    if (auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>())
    {
        LastNavigationFrame=GFrameCounter;
        Mode->Step(*this,Offset);
    }
}

void AFrontRoomsSP2Walker::DipPoolLine()
{
    const auto* Player=Cast<APlayerController>(GetController());
    if (!Player || FrontRoomsStructuresGallery::NumberedTravelRequested(*Player) || NavigationOffset(*Player).IsSet() ||
        FrontRoomsStructuresGallery::LampModeRequested(*Player)) return;
    auto* World=GetWorld();
    if (World->URL.HasOption(TEXT("StructuresGallery")) && Player->WasInputKeyJustPressed(EKeys::Semicolon))
        return;
    if (auto* Mode=World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>())
        Mode->DipPoolLine(Player->IsInputKeyDown(EKeys::LeftShift) || Player->IsInputKeyDown(EKeys::RightShift));
}

bool AFrontRoomsSP2Walker::IsRelayBody() const
{
    return FMath::IsNearlyEqual(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(),BodyHalfHeight(true));
}

void AFrontRoomsSP2Walker::ToggleBody()
{
    const auto* Player=Cast<APlayerController>(GetController());
    if (Player && (FrontRoomsStructuresGallery::NumberedTravelRequested(*Player) || NavigationOffset(*Player).IsSet()))
        return;
    SetRelayBody(!IsRelayBody());
}

bool AFrontRoomsSP2Walker::ToggleSpiralAssets(bool bToday)
{
    const auto* Player=Cast<APlayerController>(GetController());
    if (!Player || FrontRoomsStructuresGallery::NumberedTravelRequested(*Player) || NavigationOffset(*Player).IsSet())
        return false;
    auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>();
    return Mode && Mode->SetSpiralAssets(*this,bToday);
}

bool AFrontRoomsSP2Walker::SetRelayBody(bool bRelay)
{
    auto& Capsule=*GetCapsuleComponent();
    const float Half=BodyHalfHeight(bRelay);
    const FVector Centre=GetActorLocation()+FVector(0.,0.,Half-Capsule.GetUnscaledCapsuleHalfHeight());
    if(bRelay && GetWorld()->OverlapBlockingTestByProfile(Centre,FQuat::Identity,Capsule.GetCollisionProfileName(),
        FCollisionShape::MakeCapsule(Capsule.GetUnscaledCapsuleRadius(),Half),
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP2RelayFit),false,this)))return false;
    SetActorLocation(Centre,false,nullptr,ETeleportType::TeleportPhysics);
    Capsule.SetCapsuleHalfHeight(Half,true);
    FrontRoomsCamera->SetRelativeLocation(FVector(0.,0.,Source::Eye*100.f-Half));
    if(auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>())Mode->SetRelayRestriction(bRelay);
    return true;
}

AFrontRoomsStructuresSP2Mode::AFrontRoomsStructuresSP2Mode()
{
    DefaultPawnClass=AFrontRoomsSP2Walker::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}

void AFrontRoomsStructuresSP2Mode::InitGame(const FString& MapName,const FString& Options,FString& Error)
{
    Super::InitGame(MapName,Options,Error);
    if(!Error.IsEmpty())return;
    FActorSpawnParameters Spawn;
    Spawn.Name=TEXT("FrontRoomsSP2DryWell");
    District=GetWorld()->SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    if(!District)
    {
        Error=TEXT("SP2 dry Well could not allocate its district.");
        return;
    }
    auto* Root=NewObject<USceneComponent>(District,TEXT("SP2SourceSite"));
    District->AddInstanceComponent(Root);
    District->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(Cm(Source::Site));

    // Every floor has its own look. The pool's reaches up to the service floor, so it shows only from below.
    const auto FloorLook=[&](const TCHAR* Name,FrontRoomsGrade::EZone Zone,Well::Point Centre,Well::Point Size)
    {
        UFrontRoomsGradeVolume::Attach(*District,*Root,Name,Zone,FTransform(Cm(Centre)),Cm(Size)*.5,250.f,1.f);
    };
    FloorLook(TEXT("OfficeLook"),FrontRoomsGrade::EZone::Office,{12.f,Source::F2+1.6f,10.5f},{24.f,3.4f,21.f});
    FloorLook(TEXT("RunLook"),FrontRoomsGrade::EZone::Run,{12.f,Source::F1+1.45f,10.5f},{24.f,3.1f,21.f});
    PoolLook=FrontRoomsPoolLook::Hang(*District,*Root,FrontRoomsGrade::EZone::PoolLevel,{0.,0.,24.,21.,0.,Source::Lid0});

    FrontRoomsStructuresWellSurfaces::FParts Shell;
    FrontRoomsStructuresWellArcadeArt::FParts Arcade;
    FrontRoomsStructuresWellB3Art::FParts Core;
    FrontRoomsStructuresWellB3GuardArt::FParts Guard;
    FrontRoomsStructuresWellF1MeshGuard::FParts MeshGuard;
    FrontRoomsStructuresWellF2GlassGuard::FParts BridgeFittings;
    FrontRoomsStructuresWellRelayWitness::FParts RelayWitness;
    const bool bToday=FrontRoomsStructuresGallery::AssetsToday(*GetWorld());
    const int32 FirstOrdinal=FMath::Max(0,UGameplayStatics::GetIntOption(Options,TEXT("SP2FirstLampOrdinal"),40));
    if(!FrontRoomsStructuresWellSurfaces::BuildDryShell(*District,*Root,Shell) ||
        !FrontRoomsStructuresWellSpiralArt::Build(*District,*Root,Spiral,bToday) ||
        !FrontRoomsStructuresWellArcadeArt::Build(*District,*Root,Arcade) ||
        !FrontRoomsStructuresWellB3Art::Build(*District,*Root,Core) ||
        !FrontRoomsStructuresWellB3GuardArt::Build(*District,*Root,Guard) ||
        !FrontRoomsStructuresWellF3Pavers::Build(*District,*Root,Glass,false,bToday) ||
        !FrontRoomsStructuresWellF1MeshGuard::Build(*District,*Root,MeshGuard) ||
        !FrontRoomsStructuresWellF2GlassGuard::Build(*District,*Root,BridgeFittings) ||
        !FrontRoomsStructuresWellRelayWitness::Build(*District,*Root,RelayWitness) ||
        !UpperFixtures.Build(*District,*Root,FirstOrdinal) ||
        !FrontRoomsStructuresWellOffice::Build(*District,*Root,OfficeDressing))
    {
        Error=TEXT("SP2 dry Well is missing a required original surface, stair part, or lamp.");
        UE_LOG(LogTemp,Error,TEXT("%s %s %s %s %s %s %s"),*Error,*Spiral.Error,*Arcade.Error,*Core.Error,*Guard.Error,*Glass.Error,*MeshGuard.Error);
        District->Destroy();
        District=nullptr;
        return;
    }
    FrontRoomsStructuresWellCollision::Build(*District,*Root,Collision);
    MountRelayWitnessCollision(*District,*Root);
    if (!DeckDrains.Build(*District,*Root,bToday))
    {
        Error=TEXT("SP2 dry deck requires the original floor drain meshes and both finish slots.");
        UE_LOG(LogTemp,Error,TEXT("%s"),*Error);
        District->Destroy();
        District=nullptr;
        return;
    }
    if(!LowerFixtures.Build(*District,*Root,FirstOrdinal) || !SpiralFixtures.Build(*District,*Root,FirstOrdinal))
    {
        Error=LowerFixtures.GetError().IsEmpty()?SpiralFixtures.GetError():LowerFixtures.GetError();
        UE_LOG(LogTemp,Error,TEXT("SP2 dry fixtures: %s"),*Error);
        District->Destroy();
        District=nullptr;
        return;
    }

    auto& World=*GetWorld();
    constexpr auto Well=FrontRoomsGalleryDryHid::District::Well;
    DryHid=FrontRoomsStructuresGallery::DryHidSession(World,Well);
    if (auto* Session=DryHid.Get())
    {
        Session->SelectBuild(World,Well,FrontRoomsGalleryDryHid::SourceSignature(!bToday));
        LowerFixtures.RestoreDryHid(*Session,World);
    }
}

void AFrontRoomsStructuresSP2Mode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Session=DryHid.Get(); Session && Reason==EEndPlayReason::LevelTransition)
        LowerFixtures.SaveDryHid(*Session,*GetWorld());
    Super::EndPlay(Reason);
}

void AFrontRoomsStructuresSP2Mode::RestartPlayer(AController* Player)
{
    if(!Player || !District)return;
    const auto At=Source::Place(Source::Stops.front());
    const auto View=Camera(At);
    RestartPlayerAtTransform(Player,FTransform(FRotator(0.,View.Yaw,0.),
        Cm(At.feet)+FVector(0.,0.,BodyHalfHeight(false))));
    if (auto* Walker=Cast<AFrontRoomsSP2Walker>(Player->GetPawn()))
    {
        Visit(*Walker,0);
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]{return Walker->SetRelayBody(true);});
    }
}

void AFrontRoomsStructuresSP2Mode::Visit(AFrontRoomsSP2Walker& Walker,int32 Index)
{
    StopIndex=Source::Wrap(Index);
    const auto At=Source::Place(Source::Stops[StopIndex]);
    const FRotator View=Camera(At);
    const float Half=Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const FVector Centre=Cm(At.feet)+FVector(0.,0.,Half);
    Walker.ConsumeMovementInputVector();
    Walker.GetCharacterMovement()->StopMovementImmediately();
    Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
    Walker.SetActorLocationAndRotation(Centre,FRotator(0.,View.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
    if(auto* Controller=Walker.GetController())Controller->SetControlRotation(View);
#if WITH_DEV_AUTOMATION_TESTS
    Last={Walker.GetActorLocation()-FVector(0.,0.,Half),Walker.FrontRoomsCamera->GetComponentLocation(),Walker.GetControlRotation(),StopIndex};
#endif
}

void AFrontRoomsStructuresSP2Mode::Step(AFrontRoomsSP2Walker& Walker,int32 Offset)
{
    Visit(Walker,StopIndex+Offset);
}

bool AFrontRoomsStructuresSP2Mode::SetSpiralAssets(AFrontRoomsSP2Walker& Walker,bool bToday)
{
    auto* Root=District ? District->GetRootComponent() : nullptr;
    if (!Root || Walker.GetWorld()!=GetWorld()) return false;
    const bool bWasToday=Spiral.bToday;
    if (!FrontRoomsStructuresWellSpiralArt::Build(*District,*Root,Spiral,bToday))
    {
        UE_LOG(LogTemp,Error,TEXT("SP2 B4-L assets could not switch: %s"),*Spiral.Error);
        return false;
    }
    if (!FrontRoomsStructuresWellF3Pavers::Build(*District,*Root,Glass,Glass.bPhoneTier,bToday))
    {
        UE_LOG(LogTemp,Error,TEXT("SP2 F3 E7 assets could not switch: %s"),*Glass.Error);
        if (!FrontRoomsStructuresWellSpiralArt::Build(*District,*Root,Spiral,bWasToday))
            UE_LOG(LogTemp,Error,TEXT("SP2 B4-L previous art could not be restored: %s"),*Spiral.Error);
        return false;
    }

    DeckDrains.SetToday(bToday);
    if (bToday!=bWasToday)
    {
        LowerFixtures.RestartPoolArcs();
        if (auto* Session=DryHid.Get())
            Session->SelectBuild(*GetWorld(),FrontRoomsGalleryDryHid::District::Well,
                FrontRoomsGalleryDryHid::SourceSignature(!bToday));
    }
    // The source keeps feet and view when refreshing a district, with the walk speed reset.
    Walker.ConsumeMovementInputVector();
    Walker.GetCharacterMovement()->StopMovementImmediately();
    return true;
}

FString AFrontRoomsStructuresSP2Mode::GetStopName() const
{
    return UTF8_TO_TCHAR(Source::Stops[StopIndex].label);
}

void AFrontRoomsStructuresSP2Mode::DipPoolLine(bool bShift)
{
    const auto& World=*GetWorld();
    if (auto* Session=DryHid.Get())
        Session->Home(World,FrontRoomsGalleryDryHid::District::Well,bShift);
    else
        PoolLine.Home(static_cast<float>(World.GetTimeSeconds()),FrontRoomsStructuresGallery::AssetsToday(World),bShift);
}

float AFrontRoomsStructuresSP2Mode::ReadPoolMains() const
{
    const auto& World=*GetWorld();
    if (auto* Session=DryHid.Get())
    {
        const auto Frame=Session->TickFor(World,FrontRoomsGalleryDryHid::District::Well,0.f);
        return Frame ? Frame->mains : 1.f;
    }
    return PoolLine.Mains(static_cast<float>(World.GetTimeSeconds()),FrontRoomsStructuresGallery::AssetsToday(World));
}

void AFrontRoomsStructuresSP2Mode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Player=GetWorld()->GetFirstPlayerController();
    auto* Walker=Player?Cast<AFrontRoomsSP2Walker>(Player->GetPawn()):nullptr;
    if(Walker)
    {
        const double Feet=Walker->GetActorLocation().Z-Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
        if(Feet<(Source::Site.up-1.12-3.)*100.)Visit(*Walker,0);
        const bool bPool=Feet<=(Source::Site.up+Source::F1-.3)*100.;
        if(PoolLook.IsValid())PoolLook->SetVisibility(bPool && FrontRoomsPoolLook::RoomLooksOn());
        Walker->BaseLook->SetLook(bPool?FrontRoomsGrade::EZone::DisplayPool:FrontRoomsGrade::EZone::Level0);
        using FrontRoomsRoomAmbient::ESet;
        const bool bRun=Feet<=(Source::Site.up+Source::F2-.3)*100.;
        FrontRoomsRoomAmbient::Want(GetWorld(),bPool?ESet::DisplayPool:bRun?ESet::Run:ESet::Level0);
        FSceneViewProjectionData Projection;
        FConvexVolume Frustum;
        const auto* Local=Player->GetLocalPlayer();
        const bool bHasView=Local && Local->ViewportClient && Local->ViewportClient->Viewport &&
            Local->GetProjectionData(Local->ViewportClient->Viewport,Projection);
        if(bHasView)GetViewFrustumBounds(Frustum,Projection.ComputeViewProjectionMatrix(),true,true);
        const FVector Eye=Walker->FrontRoomsCamera->GetComponentLocation();
        const bool bReduceFlashing=FrontRoomsProceduralLighting::GetReduceFlashing();
        FrontRoomsStructuresWellLowerFixtures::FDrive Drive;
        Drive.bReduceFlashing=bReduceFlashing;
        Drive.bGameModes=FrontRoomsStructuresGallery::GameLampModes(*GetWorld());
        float DrySeconds=DeltaSeconds;
        if (auto* Session=DryHid.Get())
        {
            const auto Frame=Session->TickFor(*GetWorld(),FrontRoomsGalleryDryHid::District::Well,DeltaSeconds);
            if (Frame)
            {
                Drive.PoolMains=Frame->mains;
                DrySeconds=Frame->deltaSeconds;
            }
        }
        else
            Drive.PoolMains=ReadPoolMains();
        LowerFixtures.Tick(DrySeconds,Eye,Drive);
        SpiralFixtures.Tick(DeltaSeconds,Eye);
        DeckDrains.Update(Eye);
        UpperFixtures.Tick(DeltaSeconds,Eye,
            bReduceFlashing,[&](FVector Position)
        {
            return !bHasView || Frustum.IntersectSphere(Position,70.f);
        },Drive.bGameModes);
    }
}
