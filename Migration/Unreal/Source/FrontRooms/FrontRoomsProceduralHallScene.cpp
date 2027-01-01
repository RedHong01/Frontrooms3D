#include "FrontRoomsProceduralWorld.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ConvexVolume.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsFirstRoom.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayBody.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsStreamedWindow.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"
#include "../../../UnrealCore/FrontRoomsRelayPursuit.hpp"
#include "../../../UnrealCore/FrontRoomsRunRecords.hpp"

namespace
{
    namespace Hall = frontrooms::migration::hall_scene;
    namespace Relay = frontrooms::migration::relay;
    using frontrooms::migration::GridCoord;
    using frontrooms::migration::MapConstants;
    using frontrooms::migration::MapGenerator;

    constexpr double CellCm = MapConstants::CellSizeMeters * 100.;
    constexpr double EyeCm = 160., PlayerBodyCm = 45.;
    // The ring: two seconds in every six, its lamp half of every second; the glow is a sixtieth of the picture high at any distance.
    constexpr float FlashSeconds = 1.f, SoftFloor = .3f, GlowShare = 1.f / 60.f, LightIntensity = .9f, LightNearShare = .35f;
    const FVector LampInPhone(-2.05, -5.95, 4.74);

    FVector ToLocal(Relay::Point At) { return FVector(At.z, At.x, At.y) * 100.; }
    Relay::Point ToMetres(FVector Local) { return {float(Local.Y / 100.), float(Local.Z / 100.), float(Local.X / 100.)}; }
    FIntPoint CellOf(FVector Local) { return {FMath::FloorToInt32(Local.Y / CellCm), FMath::FloorToInt32(Local.X / CellCm)}; }

    UStaticMesh* LoadKit(const TCHAR* Kit)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_%s_LOD0.%s_%s_LOD0"), Kit, Kit, Kit, Kit, Kit);
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn));
    }

    bool ReadFrustum(const APlayerController& Player, FConvexVolume& Frustum)
    {
        FSceneViewProjectionData Projection;
        const ULocalPlayer* Local = Player.GetLocalPlayer();
        if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport ||
            !Local->GetProjectionData(Local->ViewportClient->Viewport, Projection)) return false;
        GetViewFrustumBounds(Frustum, Projection.ComputeViewProjectionMatrix(), false);
        return true;
    }
}

void AFrontRoomsProceduralWorld::OpenHall()
{
    const auto& Layout = Opening->Plan.layout;
    if (!Layout.HasGallery()) return;
    const Hall::Places Places(Layout, Opening->FloorSeed);
    auto Room = MakeShared<FFrontRoomsHallScene>(Places);
    Opening->HallScene = Room;

    const auto Mount = [&](const TCHAR* Kit, const FTransform& Pose, bool bSolid) -> UStaticMeshComponent*
    {
        UStaticMesh* Mesh = LoadKit(Kit);
        if (!Mesh)
        {
            UE_LOG(LogTemp, Error, TEXT("FrontRooms hall scene: there is no %s."), Kit);
            return nullptr;
        }
        auto* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
        AddInstanceComponent(Part);
        Part->SetupAttachment(SceneRoot);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Mesh);
        Part->SetRelativeTransform(Pose);
        Part->SetLightingChannels(true, false, true);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionProfileName(bSolid ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
        Part->RegisterComponent();
        Room->Furniture.Add(Part);
        return Part;
    };
    // The desk stands across the hall with its back to the far wall, its chair pushed aside, and its phone at the outer edge, so that
    // the phone is seen past somebody who stands before the desk.
    const double WallHalf = .08;
    const float Out = Places.farWall - float(WallHalf) - Hall::DeskGap - Hall::DeskDepth * .5f;
    const FTransform Desk(FRotator(0., Places.side < 0 ? 90. : 270., 0.), ToLocal(Places.On(Out)));
    const auto OnDesk = [&Desk](FVector Metres, double Yaw) { return FTransform(FRotator(0., Yaw, 0.), FVector(Metres.Z, Metres.X, Metres.Y) * 100.) * Desk; };
    Mount(TEXT("Kit_OfficeDesk"), Desk, true);
    Mount(TEXT("Kit_TaskChair_Charcoal"), OnDesk(FVector(-.25, 0., .7), 200.), true);
    Room->Phone = Mount(TEXT("Kit_DeskPhone_Corded"), OnDesk(FVector(.58, .74, .02), 15.), false);

    if (auto* Handset = Room->Phone.Get())
    {
        auto* Lamp = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
        AddInstanceComponent(Lamp);
        Lamp->SetupAttachment(Handset);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetRelativeLocation(LampInPhone + FVector(60., 0., 60.));
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetLightColor(FLinearColor::FromSRGBColor(FColor(255, 23, 10)));
        Lamp->SetAttenuationRadius(260.f);
        Lamp->SetCastShadows(false);
        Lamp->SetVolumetricScatteringIntensity(0.f);
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        Room->RingLight = Lamp;

        using namespace FrontRoomsLampSpecialMaterials;
        auto* Ink = LoadMaterial(EPart::PendantGlow);
        if (Ink && GlowCard)
        {
            auto* Glow = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
            AddInstanceComponent(Glow);
            Glow->SetupAttachment(SceneRoot);
            Glow->SetMobility(EComponentMobility::Movable);
            Glow->SetStaticMesh(GlowCard);
            Glow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Glow->SetCastShadow(false);
            Glow->SetCanEverAffectNavigation(false);
            Glow->SetVisibility(false);
            auto* Drive = UMaterialInstanceDynamic::Create(Ink, this);
            Glow->SetMaterial(0, Drive);
            Glow->RegisterComponent();
            Room->Glow = Glow;
            Room->GlowInk = Drive;
        }
    }

    // Its body is made ready with the floor, so that its coming costs the game no frame.
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Body = GetWorld()->SpawnActor<AFrontRoomsRelayActor>(GetActorTransform().TransformPosition(ToLocal(Places.gone)), FRotator::ZeroRotator, Params);
    if (Body && Body->PrepareBody(MapConstants::CeilingMeters(frontrooms::migration::ZoneHeight::Standard) * 100.f))
    {
        Body->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
        Room->Body = Body;
    }
    else if (Body) Body->Destroy();
}

void AFrontRoomsProceduralWorld::CloseHall()
{
    if (!Opening || !Opening->HallScene) return;
    auto& Room = *Opening->HallScene;
    const auto Drop = [this](USceneComponent* Part)
    {
        if (!Part) return;
        RemoveInstanceComponent(Part);
        Part->DestroyComponent();
    };
    Drop(Room.RingLight.Get());
    Drop(Room.Glow.Get());
    for (const auto& Part : Room.Furniture) Drop(Part.Get());
    if (auto* Body = Room.Body.Get()) Body->Destroy();
    Opening->HallScene.Reset();
}

const FFrontRoomsHallScene* AFrontRoomsProceduralWorld::GetHall() const
{
    return Opening ? Opening->HallScene.Get() : nullptr;
}

const Hall::Scene* AFrontRoomsProceduralWorld::GetHallScene() const
{
    return Opening && Opening->HallScene ? &Opening->HallScene->Scene : nullptr;
}

AFrontRoomsRelayActor* AFrontRoomsProceduralWorld::GetStagedRelay() const
{
    return Opening && Opening->HallScene && Opening->HallScene->Scene.Playing() ? Opening->HallScene->Body.Get() : nullptr;
}

bool AFrontRoomsProceduralWorld::IsHallWarning() const
{
    return Opening && Opening->HallScene && Opening->HallScene->Scene.Warns() && IsPlayerInFirstRoom();
}

bool AFrontRoomsProceduralWorld::IsFirstRoomCell(FIntPoint Cell) const
{
    return Opening && Opening->Floor == 1 && Opening->Plan.layout.InStation({Cell.X, Cell.Y});
}

bool AFrontRoomsProceduralWorld::IsPlayerInFirstRoom() const
{
    const auto* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    return Player && Player->GetPawn() &&
        IsFirstRoomCell(CellOf(GetActorTransform().InverseTransformPosition(Player->GetPawn()->GetActorLocation())));
}

bool AFrontRoomsProceduralWorld::IsClearButForGlass(FVector From, FVector To, const AActor* Viewer) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsHallSight), false, Viewer);
    if (const auto* Body = Opening->HallScene->Body.Get()) Query.AddIgnoredActor(Body);
    const auto In = Opening->Plan.layout.GalleryWindowIn(), Behind = Opening->Plan.layout.Gallery(0);
    if (const auto* Pane = FindLoadedWindow({FIntPoint(FMath::Min(In.x, Behind.x), In.y), false})) Query.AddIgnoredActor(Pane);
    return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Query);
}

bool AFrontRoomsProceduralWorld::IsStagedRelayInSight() const
{
    const auto* Player = GetWorld()->GetFirstPlayerController();
    const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    if (!GetStagedRelay() || !Pawn) return false;
    const FVector Body = GetStagedRelay()->GetActorLocation() + FVector::UpVector * EyeCm, ToEye = GetStandingEye(*Player).GetLocation() - Body;
    return ToEye.Size() <= PlayerBodyCm || IsClearButForGlass(Body, Body + ToEye.GetSafeNormal() * (ToEye.Size() - PlayerBodyCm), Pawn);
}

Hall::Input AFrontRoomsProceduralWorld::ReadHall(const APlayerController& Player, float DeltaSeconds) const
{
    const auto& Room = *Opening->HallScene;
    const auto& Places = Room.Scene.Where();
    const FTransform& Map = GetActorTransform();
    const APawn* Pawn = Player.GetPawn();
    Hall::Input In;
    In.seconds = DeltaSeconds;
    // From the touch on, while the key is still shown in the hand: the terminal must not open the door before the scene has begun.
    In.keyTaken = ExitInteraction->IsStairKeyTaken() || Reception->IsKeyTaken();
    In.hunterCame = HasRelayCome();
    In.signedIn = GetDesk() && GetDesk()->SignedIn();
    In.phoneStands = Room.bStands && Room.Phone.IsValid();
    In.player = ToMetres(Map.InverseTransformPosition(Pawn->GetActorLocation()));
    In.chaseSpeed = Relay::Pursuit::ChaseMetres(GetLiveTier());
    if (!Room.Scene.Playing()) return In;

    // The eye is the game's camera, as in the original: at the terminal it is the one that reads, close to the glass of the screen.
    const auto* Camera = Player.PlayerCameraManager.Get();
    const bool bCamera = Camera && Camera->GetCameraCacheTime() > 0.f;
    const FTransform Seen = bCamera ? FTransform(Camera->GetCameraRotation(), Camera->GetCameraLocation()) : GetStandingEye(Player);
    const FVector Eye = Seen.GetLocation(), Look = Seen.GetUnitAxis(EAxis::X);
    const bool bInRoom = IsPlayerInFirstRoom();
    const FVector Body = Map.TransformPosition(ToLocal(Room.Scene.Feet())) + FVector::UpVector * EyeCm;
    const FVector ToEye = Eye - Body;
    // No range and no light: whoever watches through the glass is seen.
    In.seen = bInRoom && (ToEye.Size() <= PlayerBodyCm || IsClearButForGlass(Body, Eye - ToEye.GetSafeNormal() * PlayerBodyCm, Pawn));

    FConvexVolume Frustum;
    const bool bView = ReadFrustum(Player, Frustum);
    const auto InView = [&](FVector At, FVector Half) { return !bView || Frustum.IntersectBox(At, Half); };
    const FVector Pane = Map.TransformPosition(ToLocal(Places.Pane())), ToPane = Pane - Eye;
    const double Away = ToPane.Size();
    if (bInRoom && Away >= 30. && Away <= 100. * Hall::ViewMetres &&
        FVector::DotProduct(Look, ToPane / Away) >= FMath::Cos(FMath::DegreesToRadians(double(Hall::ViewDegrees))) &&
        InView(Pane, FVector(Hall::GlassWidth * 50., 10., Hall::GlassHeight * 50.)))
    {
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsHallPane), false, Pawn);
        In.paneInView = !GetWorld()->LineTraceTestByChannel(Eye, Pane - ToPane / Away * 30., ECC_Visibility, Query);
    }
    if (const auto* Handset = Room.Phone.Get(); Handset && Room.Scene.Ringing())
    {
        const FVector At = Handset->GetComponentLocation() + FVector::UpVector * 12.;
        In.phoneInView = FVector::DistSquared(Eye, At) <= FMath::Square(100. * Hall::RingSeenMetres) &&
            InView(At, FVector(15., 15., 10.)) && IsClearButForGlass(Eye, At, Pawn);
    }
    return In;
}

void AFrontRoomsProceduralWorld::TickHall(APlayerController& Player, float DeltaSeconds)
{
    if (!Opening || !Opening->HallScene || Opening->Floor != 1 || !Player.GetPawn()) return;
    auto& Room = *Opening->HallScene;
    const auto Far = Opening->Plan.layout.GalleryArchIn();
    const auto Chunk = MapGenerator::ChunkOf(Far);
    if (const bool bStands = Chunks.Contains(FIntPoint(Chunk.x, Chunk.y)); bStands != Room.bStands)
    {
        Room.bStands = bStands;
        for (const auto& Part : Room.Furniture)
            if (auto* Mesh = Part.Get()) Mesh->SetVisibility(bStands);
    }
    Room.Scene.Step(ReadHall(Player, DeltaSeconds));
    PlayHall(Player, DeltaSeconds);
}

void AFrontRoomsProceduralWorld::CallHall(const APlayerController& Player)
{
    if (!Opening || !Opening->HallScene) return;
    auto& Scene = Opening->HallScene->Scene;
    Scene.Call(ReadHall(Player, 0.f));
    PlayHall(Player, 0.f);
}

void AFrontRoomsProceduralWorld::PlayHall(const APlayerController& Player, float DeltaSeconds)
{
    auto& Room = *Opening->HallScene;
    const auto News = Room.Scene.TakeNews();
    const auto& Scene = Room.Scene;
    auto* Body = Room.Body.Get();
    const FTransform& Map = GetActorTransform();
    const FVector Feet = Map.TransformPosition(ToLocal(Scene.Feet()));
    const FVector Facing = Map.TransformVectorNoScale(FRotator(0., Scene.Yaw(), 0.).Vector());
    const auto Cell = CellOf(ToLocal(Scene.Feet()));
    const bool bReduced = FrontRoomsProceduralLighting::GetReduceFlashing();

    if (News.started)
    {
        UE_LOG(LogTemp, Display, TEXT("FrontRooms hall scene: the Relay comes in by the far arch."));
        if (Body)
        {
            Body->StageAt(Feet, Facing, RelayCeiling(Cell));
            Body->SetActorHiddenInGame(false);
        }
    }
    if (News.charged) UE_LOG(LogTemp, Display, TEXT("FrontRooms hall scene: it sees the player and runs at the glass."));
    if (News.rang)
    {
        Room.RingClock = 0.f;
        UE_LOG(LogTemp, Display, TEXT("FrontRooms hall scene: the phone at the far end rings."));
    }
    if (News.learned) LearnRule(frontrooms::migration::run_records::Rule::GoesToRingingPhone);
    if (News.gone) UE_LOG(LogTemp, Display, TEXT("FrontRooms hall scene: it has left by the arch."));
    if (News.skipped) UE_LOG(LogTemp, Display, TEXT("FrontRooms hall scene: given up, the Relay itself is out."));

    if (Scene.Playing() && Body && DeltaSeconds > 0.f)
    {
        using State = EFrontRoomsRelayRigState;
        Body->SetActorLocationAndRotation(Feet, Facing.Rotation());
        FFrontRoomsRelayBodyInput Pose;
        Pose.DeltaSeconds = DeltaSeconds;
        Pose.CeilingCm = RelayCeiling(Cell);
        Pose.bMoving = Scene.Moving();
        Pose.bRunning = Scene.Moving() && Scene.Running();
        Pose.State = Pose.bRunning ? State::Chase : Pose.bMoving ? State::Hunt : Scene.Staring() ? State::Search : State::Listen;
        Pose.bReducedFlashing = bReduced;
        if (Scene.Listening()) Pose.LookWorld = Map.TransformPosition(ToLocal(Scene.ListensTo()));
        // While it runs its head turns to whoever looks at it.
        FVector Viewer;
        FRotator Ignored;
        Player.GetPlayerViewPoint(Viewer, Ignored);
        Pose.ViewerWorld = Viewer;
        // At the sealed pane the body is drawn a step behind its place by the rules. Its hood and its hands reach more than a metre ahead,
        // and an arm swings out at every side as it turns round there.
        constexpr double StepCm = 60., FromCm = 100. * Hall::StopMetres, ToCm = 220.;
        const auto& Places = Scene.Where();
        const double Away = (ToLocal(Scene.Feet()).Y - 100. * Places.glassX) * Places.side;
        FFrontRoomsRelayStage Around;
        Around.CeilingCm = Pose.CeilingCm;
        Around.Aside = Map.TransformVectorNoScale(FVector(0., Places.side, 0.)) * (StepCm * (1. - FMath::SmoothStep(FromCm, ToCm, Away)));
        Pose.Stage = MoveTemp(Around);
        Body->SetState(Pose.State);
        FFrontRoomsRelayLensInput Lens;
        Lens.DeltaSeconds = DeltaSeconds;
        Lens.Motion = Pose.bRunning ? Relay::LensMotion::Run : Pose.bMoving ? Relay::LensMotion::Walk :
            Scene.Staring() ? Relay::LensMotion::Search : Relay::LensMotion::IdleListen;
        Lens.bReducedFlashing = bReduced;
        Lens.bInTheDark = IsDarkFromRelay(Cell);
        Body->ApplyPose(Pose, Lens);
    }
    else if (!Scene.Playing() && Body && !Body->IsHidden())
    {
        Body->Destroy();
        Room.Body.Reset();
    }
    ShowRinging(Player, DeltaSeconds);
}

void AFrontRoomsProceduralWorld::ShowRinging(const APlayerController& Player, float DeltaSeconds)
{
    auto& Room = *Opening->HallScene;
    Room.RingClock += DeltaSeconds;
    float Level = 0.f;
    if (Room.Scene.Ringing() && Room.bStands)
    {
        const float Phase = FMath::Fmod(Room.RingClock, FlashSeconds) / FlashSeconds;
        Level = !FrontRoomsProceduralLighting::GetReduceFlashing() ? (Phase < .5f ? 1.f : 0.f) :
            SoftFloor + (1.f - SoftFloor) * (.5f + .5f * FMath::Cos(2.f * UE_PI * (Phase - .25f)));
    }
    auto* Light = Room.RingLight.Get();
    auto* Glow = Room.Glow.Get();
    const auto* Handset = Room.Phone.Get();
    if (Light && Light->IsVisible() != (Level > 0.f)) Light->SetVisibility(Level > 0.f);
    if (Glow && Glow->IsVisible() != (Level > 0.f)) Glow->SetVisibility(Level > 0.f);
    if (Level <= 0.f || !Handset) return;

    FVector Eye;
    FRotator View;
    Player.GetPlayerViewPoint(Eye, View);
    const FVector Lamp = Handset->GetComponentTransform().TransformPosition(LampInPhone);
    const double Away = FMath::Max(1., FVector::Dist(Eye, Lamp));
    if (Light)
    {
        const float Near = FMath::SmoothStep(300.f, 1000.f, float(Away));
        Light->SetIntensity(LightIntensity * Level * FMath::Lerp(LightNearShare, 1.f, Near) * FrontRoomsPhotometry::CandelaPerUnityIntensity);
    }
    auto* Ink = Room.GlowInk.Get();
    if (!Glow || !Ink) return;
    // It is as high on the screen from everywhere, comes forward by most of its size so that the desk never cuts it, and goes at hand.
    const FMinimalViewInfo Camera = Player.PlayerCameraManager ? Player.PlayerCameraManager->GetCameraCacheView() : FMinimalViewInfo();
    const double Aspect = Camera.AspectRatio > 0.f ? Camera.AspectRatio : 16. / 9.;
    const double Height = 2. * Away * FMath::Tan(FMath::DegreesToRadians(Camera.FOV * .5)) / Aspect;
    const double Size = FMath::Max(3., GlowShare * Height);
    const double Pull = FMath::Min3(Size * .9, 60., Away * .5);
    const FVector Forward = View.Vector();
    // The card's own soft spot is wider than the original's .24: .30 of it upward, .36 across.
    Glow->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(-Forward, FRotationMatrix(View).GetUnitAxis(EAxis::Z)).ToQuat(),
        Lamp + (Eye - Lamp) * (Pull / Away), FVector(Size * .24 / .30, Size * .24 / .36, 1.) / 100.));
    using namespace FrontRoomsLampSpecialMaterials;
    const float Fade = FMath::Clamp(float((Away - 150.) / 250.), 0.f, 1.f);
    SetGlowDrive(*Ink, EPart::PendantGlow, FLinearColor(1.f, .09f, .04f) * (Level * Fade * 2.4f / .42f));
}
