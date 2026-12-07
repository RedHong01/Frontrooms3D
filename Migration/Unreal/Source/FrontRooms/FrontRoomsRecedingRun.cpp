#include "FrontRoomsRecedingRun.h"

#include "Camera/CameraTypes.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ConvexVolume.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsRunStudy.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "SceneView.h"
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

    FVector Centimetres(Run::Point Native)
    {
        return FVector(Native.z,Native.x,Native.y)*100.;
    }

    FQuat SourceRotation(Run::Point Degrees)
    {
        // Unity Euler applies Z, X, Y. The corridor maps those axes to UE X, Y, Z.
        return FQuat(FVector::UpVector,FMath::DegreesToRadians(Degrees.y)) *
            FQuat(FVector::RightVector,FMath::DegreesToRadians(Degrees.x)) *
            FQuat(FVector::ForwardVector,FMath::DegreesToRadians(Degrees.z));
    }

    UMaterialInterface* LookBackMaterial(const TCHAR* Name)
    {
        const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
    }

    bool CameraFrustum(const APlayerController& Player,FConvexVolume& Frustum)
    {
        const auto* Local=Player.GetLocalPlayer();
        FSceneViewProjectionData Projection;
        if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport ||
            !Local->GetProjectionData(Local->ViewportClient->Viewport,Projection)) return false;
        GetViewFrustumBounds(Frustum,Projection.ComputeViewProjectionMatrix(),true,true);
        return !Frustum.Planes.IsEmpty();
    }
}

AFrontRoomsRecedingRun::AFrontRoomsRecedingRun()
{
    PrimaryActorTick.bCanEverTick = true;
    CorridorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CorridorRoot"));
    SetRootComponent(CorridorRoot);
}

void AFrontRoomsRecedingRun::SetStudyLength(frontrooms::migration::run_study::LengthVariant Variant)
{
    if (Assembly.IsReady()) return;
    const auto Length=frontrooms::migration::run_study::DescribeLength(Variant);
    FirstLineMeters=Length.rest;
    FinalLineMeters=Length.final;
    bStaticStudy=!Length.Receding();
    LookBackAlarm.SetReceding(!bStaticStudy);
}

bool AFrontRoomsRecedingRun::Build()
{
    if (Motion || LookBack || LightLeaves || ((bUseFarShore || bUseDreamRun || bStaticStudy) && Assembly.IsReady())) return true;
    if (FirstLineMeters<=0.f || (bStaticStudy?FinalLineMeters!=FirstLineMeters:FinalLineMeters<=FirstLineMeters) ||
        !FMath::IsNearlyEqual(FMath::Fmod(FinalLineMeters - FirstLineMeters, Run::Motion::Cell), 0.f) ||
        HalfWidthMeters * 100.f <= DoorHalfCm || HeightMeters * 100.f <= DoorHeadCm)
    {
        UE_LOG(LogTemp, Error, TEXT("Run! receding head needs a valid corridor and a whole-cell reserve."));
        return false;
    }

    FString Error;
    const bool bLightLeaves=LightLeavesRow!=INDEX_NONE;
    const bool bSourceHead=bUseLookBack || bLightLeaves;
    const run_recede_art::FLayout Art{FirstLineMeters, FinalLineMeters, HeightMeters,
        HalfWidthMeters, WallHalfCm / 100.f, 0.f, DoorHalfCm / 100.f, bSourceHead || bStaticStudy,
        bSourceHead || bUseFarShore,bLightLeaves,bStaticStudy};
    if (!Assembly.Build(*this, *CorridorRoot, Art, &Error))
    {
        UE_LOG(LogTemp, Error, TEXT("Run! head art could not load: %s"), *Error);
        return false;
    }

    if (bSourceHead || bStaticStudy)
    {
        for (const auto& Face : Run::look_back::WallFaces())
        {
            AddWallCollision({0.,(Face.x+Face.XMax())*50.,(Face.y+Face.YMax())*50.},
                {WallHalfCm,Face.width*50.,Face.height*50.});
        }
        if (bStaticStudy)
        {
            Assembly.ApplyPose(FirstLineMeters,0.f,true,0,true);
            return true;
        }
        return bLightLeaves ? BuildLightLeaves() : BuildLookBack();
    }
    if (!bUseFarShore && !bUseDreamRun && (bRestackTiming || bStudyFrameChoices) && !Restack.Build(*this, *Assembly.HeadRoot(), bPhoneStrips))
        UE_LOG(LogTemp, Warning, TEXT("Run! re-stack kits or clips are incomplete. The authored wall stays assembled."));

    const double halfWidth = HalfWidthMeters * 100.;
    const double wallTop = HeightMeters * 100. - 2.;
    const double jambHalf = (halfWidth - DoorHalfCm) * .5;
    AddWallCollision({0., DoorHalfCm + jambHalf, wallTop * .5}, {WallHalfCm, jambHalf, wallTop * .5});
    AddWallCollision({0., -DoorHalfCm - jambHalf, wallTop * .5}, {WallHalfCm, jambHalf, wallTop * .5});
    AddWallCollision({0., 0., (wallTop + DoorHeadCm) * .5}, {WallHalfCm, DoorHalfCm, (wallTop - DoorHeadCm) * .5});

    if (bUseFarShore) return true;
    if (bUseDreamRun)
    {
        Assembly.ApplyPose(FirstLineMeters,0.f,true,0,true);
        using Kind=run_recede_art::EPart;
        for (const auto& Part : Assembly.GetParts())
            if (Part.Kind==Kind::Gear || Part.Kind==Kind::Track || Part.Kind==Kind::TrackStop || Part.Kind==Kind::FloorSlot
                || (Part.Kind==Kind::MagnetHolder && Part.MagnetLine>FirstLineMeters+.01f))
                if (auto* Mesh=Part.Mesh.Get()) Mesh->SetVisibility(false);
        return true;
    }

    ResetStudyStockMotion();
    return true;
}


bool AFrontRoomsRecedingRun::BuildLookBack()
{
    auto* Cube=FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    UMaterialInterface* Materials[]={
        LookBackMaterial(TEXT("RunB_BlockLower")),LookBackMaterial(TEXT("RunB_BlockUpper")),LookBackMaterial(TEXT("RunB_Cove"))
    };
    UMaterialInterface* GhostMaterials[]={
        LookBackMaterial(TEXT("RunB_BlockLower_Ghost")),LookBackMaterial(TEXT("RunB_BlockUpper_Ghost")),
        LookBackMaterial(TEXT("RunB_Soffit_Ghost")),LookBackMaterial(TEXT("RunB_FloorWax_Ghost"))
    };
    if (!Cube || !Materials[0] || !Materials[1] || !Materials[2] || !Assembly.HeadRoot() ||
        !GhostMaterials[0] || !GhostMaterials[1] || !GhostMaterials[2] || !GhostMaterials[3]) return false;

    if (!LookBackSweeps.Build(*this,*Assembly.HeadRoot())) return false;
    LookBack.emplace(FirstLineMeters,FinalLineMeters);
    LookBack->SetAtStep(bLookBackAtStep);
    for (float Line : LookBack->Lines()) LookBackMagnetLines.Add(Line);
    const auto MakeBox=[&](USceneComponent& Parent,Run::Point Center,Run::Point Size,UMaterialInterface& Material)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        AddInstanceComponent(Piece);
        Piece->SetupAttachment(&Parent);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetStaticMesh(Cube);
        Piece->SetMaterial(0,&Material);
        Piece->SetRelativeLocation(Centimetres(Center));
        Piece->SetRelativeScale3D(Centimetres(Size)/100.);
        Piece->RegisterComponent();
        return Piece;
    };
    for (const auto& Box : LookBack->Geometry().Twin())
        MakeBox(*Assembly.HeadRoot(),Box.bounds.center,Box.bounds.size,*Materials[static_cast<uint8>(Box.material)]);
    for (const auto& Block : LookBack->Geometry().Blocks())
        LookBackBricks.Add(MakeBox(*Assembly.HeadRoot(),Block.seat,Block.size,*Materials[1]));
    for (float Line : Run::look_back::GhostLines)
    {
        auto& Pieces=LookBackGhostBands.Add(FMath::RoundToInt(Line));
        for (const auto& Box : Run::look_back::GhostBand(Line))
        {
            const auto Min=Box.minimum;
            const auto Max=Box.maximum;
            auto* Piece=MakeBox(*CorridorRoot,{(Min.x+Max.x)*.5f,(Min.y+Max.y)*.5f,(Min.z+Max.z)*.5f},
                {Max.x-Min.x,Max.y-Min.y,Max.z-Min.z},*GhostMaterials[static_cast<uint8>(Box.finish)]);
            Piece->SetVisibility(false);
            Pieces.Add(Piece);
        }
    }
    ApplyLookBack();
    return true;
}

void AFrontRoomsRecedingRun::ApplyLookBack()
{
    const auto& State=*LookBack;
    const int32 Revealed=FMath::RoundToInt((State.HeadLine()-FirstLineMeters)/Run::Motion::Cell);
    Assembly.ApplyPose(State.HeadLine(),0.f,State.DoorReachable(),Revealed,false,LookBackMagnetLines);
    LookBackSweeps.Apply(State);
    for (int32 Index=0;Index<LookBackBricks.Num();++Index)
    {
        const auto Pose=State.Sample(static_cast<std::size_t>(Index));
        if (auto* Brick=LookBackBricks[Index].Get())
            Brick->SetRelativeLocationAndRotation(Centimetres(Pose.center),SourceRotation(Pose.angles));
    }
}


bool AFrontRoomsRecedingRun::IsReducingFlashes() const
{
    const auto* World=GetWorld();
    return (World && FrontRoomsStructuresGallery::SP7ReduceFlashing(*World)) ||
        FrontRoomsProceduralLighting::GetReduceFlashing();
}

void AFrontRoomsRecedingRun::ResetStudyStockMotion()
{
    Motion.emplace(Run::Layout{FirstLineMeters,FinalLineMeters,HeightMeters,HalfWidthMeters,
        {0.f,1.3843f,FinalLineMeters},bRestackTiming?Run::Body::Restack:Run::Body::Roll});
    StudyTravelStep=INDEX_NONE;
    bStudyTravelRestack=false;
    Restack.ClearPose();
    ApplyMotion();
}

void AFrontRoomsRecedingRun::SetStudyFrameChoices(bool bBodyT2,bool bTodayLook)
{
    bStudyFrameChoices=true;
    bStudyTodayLook=bTodayLook;
    const bool bChangeBody=bRestackTiming!=bBodyT2;
    bRestackTiming=bBodyT2;
    if (bChangeBody && Motion && Motion->Current().phase==Run::Phase::Armed) ResetStudyStockMotion();
}

void AFrontRoomsRecedingRun::SeedStudyArrival(const ACharacter& Walker)
{
    const float Feet=Meters(CorridorRoot->GetComponentTransform().InverseTransformPosition(Walker.GetActorLocation())).z;
    RebaseStudyFeet(Feet);
    if (LookBack || LightLeaves || bStudyFrameChoices) LookBackAlarm.FullReset(Feet);
}

void AFrontRoomsRecedingRun::RebaseStudyFeet(float Feet)
{
    if (Motion) StudyPreviousFeet=Feet;
    LookBackAlarm.Arrived(Feet);
    if (LightLeaves) LightLeavesFeet=Feet;
}

void AFrontRoomsRecedingRun::PressLookBackAlarm()
{
    if (LightLeaves)
    {
        if (!LookBackAlarm.PressT()) return;
        if (LookBackAlarm.Current()==Run::look_back::Phase::Tripped) StartLightLeaves(LightLeavesFeet);
        else
        {
            LightLeaves->Restrike();
            LightLeavesLiving.Calm(static_cast<float>(GetWorld()->GetTimeSeconds()));
            if (!bLightLeavesHaulMoving) LightLeavesHaul.reset();
        }
        return;
    }
    if (LookBack)
    {
        if (LookBackAlarm.PressT() && LookBackAlarm.Current()==Run::look_back::Phase::Tripped) LookBack->TripOrRearm();
        return;
    }
    if (bStaticStudy)
    {
        LookBackAlarm.PressT();
        return;
    }
    if (!Motion || !bStudyFrameChoices || !LookBackAlarm.PressT()) return;
    if (LookBackAlarm.Current()==Run::look_back::Phase::Tripped) Motion->Trip();
    else if (Motion->Current().phase==Run::Phase::Waiting) ResetStudyStockMotion();
}

void AFrontRoomsRecedingRun::ResetLookBack(APlayerController& Player)
{
    if (!LookBack && !LightLeaves && !bStaticStudy && !(bStudyFrameChoices && Motion)) return;
    const auto Corridor=CorridorRoot->GetComponentTransform();
    float WalkerTravel=-2.f;
    if (APawn* Pawn=Player.GetPawn())
    {
        WalkerTravel=Meters(Corridor.InverseTransformPosition(Pawn->GetActorLocation())).z;
        if (Run::look_back::AlarmCycle::ReturnsToEntrance(WalkerTravel,FirstLineMeters))
        {
            if (auto* Character=Cast<ACharacter>(Pawn))
                Character->GetCharacterMovement()->StopMovementImmediately();
            const auto Rotation=Corridor.Rotator();
            const auto Arrival=Corridor.TransformPosition(FVector(-200.,0.,Pawn->GetSimpleCollisionHalfHeight()));
            Pawn->SetActorLocationAndRotation(Arrival,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
            Player.SetControlRotation(Rotation);
            WalkerTravel=Meters(Corridor.InverseTransformPosition(Pawn->GetActorLocation())).z;
        }
    }
    LookBackAlarm.FullReset(WalkerTravel);
    if (LightLeaves)
    {
        LightLeaves->Reset();
        LightLeavesBody.Reset(FirstLineMeters);
        LightLeavesLiving.Reset();
        LightLeavesRailSparks.Reset();
        LightLeavesHaul.reset();
        LightLeavesShown=LightLeavesOpen=9;
        LightLeavesFeet=WalkerTravel;
        bLightLeavesHaulMoving=false;
        Restack.ClearPose();
        for (const auto& Band : LightLeavesGhosts)
            for (const auto& Weak : Band.Value)
                if (auto* Piece=Weak.Get()) Piece->SetVisibility(false);
        for (float& Time : LightLeavesReveal) Time=-std::numeric_limits<float>::infinity();
        CycleLightLeavesMagnets();
        ApplyLightLeaves(false);
        OnLookBackReset.Broadcast();
        return;
    }
    if (!LookBack)
    {
        if (Motion)
        {
            StudyPreviousFeet=WalkerTravel;
            ResetStudyStockMotion();
        }
        OnLookBackReset.Broadcast();
        return;
    }
    LookBackGritClock+=10.f;
    LookBack->Reset();
    bLookBackGoalOpen=false;
    for (auto& Pair : LookBackGhostBands)
        for (const auto& Weak : Pair.Value)
            if (auto* Band=Weak.Get()) Band->SetVisibility(false);
    ApplyLookBack();
    OnLookBackReset.Broadcast();
}

bool AFrontRoomsRecedingRun::IsLookBackGhostVisible(int32 Metre) const
{
    const auto* Pieces=LookBackGhostBands.Find(Metre);
    return Pieces && !Pieces->IsEmpty() && (*Pieces)[0].IsValid() && (*Pieces)[0]->GetVisibleFlag();
}

int32 AFrontRoomsRecedingRun::CountLookBackMagnets(float Metre) const
{
    int32 Visible=0;
    for (const auto& Part : Assembly.GetParts())
        if (Part.Kind==run_recede_art::EPart::MagnetHolder && FMath::IsNearlyEqual(Part.MagnetLine,Metre,.01f))
            if (const auto* Mesh=Part.Mesh.Get(); Mesh && Mesh->GetVisibleFlag()) ++Visible;
    return Visible;
}

void AFrontRoomsRecedingRun::TickLookBack(float DeltaSeconds)
{
    const auto* Player=GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->GetPawn()) return;
    const FTransform Corridor=CorridorRoot->GetComponentTransform();
    const auto Foot=Meters(Corridor.InverseTransformPosition(Player->GetPawn()->GetActorLocation()));
    if (LookBackAlarm.ObserveFeet(Foot.x,Foot.z)) LookBack->TripOrRearm();
    LookBackAlarm.Advance(DeltaSeconds);

    FVector Eye;
    FRotator Facing;
    Player->GetPlayerViewPoint(Eye,Facing);
    const FVector Forward=Corridor.InverseTransformVectorNoScale(Facing.Vector());
    const float Angle=static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Forward.X,-1.,1.))));
    FConvexVolume Frustum;
    const bool bHasView=CameraFrustum(*Player,Frustum);
    const auto FormerLine=LookBack->HeadLine();
    const auto FormerTail=LookBack->TailState();
    LookBackGritClock+=DeltaSeconds;
    const Run::look_back::Frame Frame{LookBackAlarm.Current(),
        DeltaSeconds,Foot.z,Angle,bLookBackGoalOpen};
    LookBack->Tick(Frame,[&](const Run::look_back::Bounds& Volume)
    {
        if (!bHasView) return true;
        const FVector Center=Centimetres(Volume.center);
        const FVector Extent=Centimetres(Volume.size)*.5;
        const FBox Bounds=FBox(Center-Extent,Center+Extent).TransformBy(Corridor);
        return Frustum.IntersectBox(Bounds.GetCenter(),Bounds.GetExtent());
    },[&](const Run::look_back::Signal& Signal)
    {
        using Event=Run::look_back::Event;
        if (Signal.event==Event::CloseDoor) bLookBackGoalOpen=false;
        else if (Signal.event==Event::Leave)
        {
            if (const auto* Pieces=LookBackGhostBands.Find(FMath::RoundToInt(Signal.from)))
                for (const auto& Weak : *Pieces)
                    if (auto* Band=Weak.Get()) Band->SetVisibility(true);
        }
        else if (Signal.event==Event::Done) LookBackAlarm.ReachedFinal();
        OnLookBackSignal.Broadcast(Signal);

        const auto Emit=[&](Run::Cue Cue,int32 Index,Run::Point At)
        {
            OnCue.Broadcast(Cue,Index,Corridor.TransformPosition(Centimetres(At)));
        };
        if (Signal.event==Event::Leave)
            Emit(Run::Cue::MagnetRelease,INDEX_NONE,{0.f,0.f,Signal.from});
        else if (Signal.event==Event::QuietSeat)
        {
            const int32 First=FMath::RoundToInt((Signal.from-FirstLineMeters)/Run::Motion::Cell);
            const int32 Last=FMath::RoundToInt((Signal.to-FirstLineMeters)/Run::Motion::Cell);
            for (int32 Index=First;Index<Last;++Index)
                Emit(Run::Cue::CellUncovered,Index,{0.f,0.f,FirstLineMeters+Run::Motion::Cell*(static_cast<float>(Index)+.5f)});
            Emit(Run::Cue::Seat,INDEX_NONE,{0.f,0.f,Signal.to});
        }
        else if (Signal.event==Event::Done)
            Emit(Run::Cue::FinalSeat,INDEX_NONE,{0.f,0.f,Signal.to});
        else if (Signal.event==Event::Land)
        {
            const auto& Block=LookBack->Geometry().Blocks()[static_cast<std::size_t>(Signal.block)];
            Emit(Run::Cue::CourseLand,Signal.block,{Block.seat.x,Block.seat.y,Signal.to});
        }
    });
    if (LookBack->HeadLine()!=FormerLine || LookBack->TailState()!=FormerTail ||
        LookBack->TailState()==Run::look_back::TailPhase::Settling) ApplyLookBack();
    if (LookBackAlarm.FinishRestrike(LookBack->HeadLine(),IsReducingFlashes()))
        LookBack->TripOrRearm();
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
    if (!Build() || !Motion) return;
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
    const auto Cue=[this](Run::Cue Event,int32 Index,FVector At){ OnCue.Broadcast(Event,Index,At); };
    const auto* Travel=bStudyFrameChoices?Motion->StudyTravelStep():nullptr;
    if (Travel && StudyTravelStep!=Pose.step)
    {
        StudyTravelStep=Pose.step;
        bStudyTravelRestack=bRestackTiming;
    }
    const bool bAnimated=bStudyFrameChoices?
        Restack.Sample(bStudyTravelRestack?Travel:nullptr,Pose,*Eye,Cue):Restack.Sample(*Motion,*Eye,Cue);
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
    LookBack.reset();
    LightLeavesRailSparks.Reset();
    LookBackBricks.Reset();
    LookBackGhostBands.Reset();
    Restack.Reset();
    Assembly.Reset();
    Super::EndPlay(Reason);
}

void AFrontRoomsRecedingRun::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bStudyFrameChoices)
        if (auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsRunStudyMode>(); Mode && Mode->GetMechanism()==this)
        {
            Mode->ProcessStudyInput();
            if (Mode->GetMechanism()!=this || IsActorBeingDestroyed()) return;
        }
    if (LightLeaves)
    {
        TickLightLeaves(DeltaSeconds);
        return;
    }
    if (LookBack)
    {
        TickLookBack(DeltaSeconds);
        return;
    }
    if (bStaticStudy)
    {
        const auto* Player=GetWorld()->GetFirstPlayerController();
        if (Player && Player->GetPawn())
        {
            const auto Feet=Meters(CorridorRoot->GetComponentTransform().InverseTransformPosition(Player->GetPawn()->GetActorLocation()));
            LookBackAlarm.ObserveFeet(Feet.x,Feet.z);
        }
        LookBackAlarm.Advance(DeltaSeconds);
        LookBackAlarm.FinishRestrike(FirstLineMeters,IsReducingFlashes());
        return;
    }
    if (!Motion || (!bStudyFrameChoices && Motion->Current().phase==Run::Phase::Seated)) return;
    auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->GetPawn()) return;

    const FTransform Corridor = CorridorRoot->GetComponentTransform();
    FVector Eye;
    FRotator Rotation;
    if (bStudyFrameChoices && Player->IsLocalController() && Player->GetViewTarget()==Player->GetPawn())
    {
        FMinimalViewInfo View;
        Player->GetPawn()->CalcCamera(DeltaSeconds,View);
        Eye=View.Location;
        Rotation=View.Rotation;
    }
    else Player->GetPlayerViewPoint(Eye,Rotation);
    const FVector Body = Corridor.InverseTransformPosition(Player->GetPawn()->GetActorLocation());
    const float Feet=static_cast<float>(Body.X/100.);
    const bool bCrossing=!StudyPreviousFeet || *StudyPreviousFeet<Motion->TripLine();
    if (StudyPreviousFeet) StudyPreviousFeet=Feet;
    const FVector Forward=Corridor.InverseTransformVectorNoScale(Rotation.Vector());
    std::optional<bool> StudyGate;
    if (bStudyFrameChoices)
    {
        if (LookBackAlarm.ObserveFeet(float(Body.Y/100.),Feet)) Motion->Trip();
        const bool bReduce=IsReducingFlashes();
        LookBackAlarm.Advance(DeltaSeconds);
        const bool bReady=Run::light_leaves::Haul::HeadsReady(FirstLineMeters,LookBackAlarm.Clock(),bStudyTodayLook,bReduce);
        const bool bGaze=Forward.X>=FMath::Cos(FMath::DegreesToRadians(35.f)) || Feet>=18.f;
        StudyGate=bReady && bGaze;
    }
    else if (bCrossing && Feet>=Motion->TripLine() && Feet<FinalLineMeters &&
        FMath::Abs(Body.Y)<HalfWidthMeters*100.f) Motion->Trip();
    const auto Before=Motion->Current().phase;
    const Run::Viewer Viewer{Meters(Corridor.InverseTransformPosition(Eye)),
        {static_cast<float>(Forward.Y), static_cast<float>(Forward.Z), static_cast<float>(Forward.X)}};
    Motion->Tick(DeltaSeconds, Viewer, [&](const Run::Signal& Signal)
    {
        const FVector Local(Signal.at.z * 100., Signal.at.x * 100., Signal.at.y * 100.);
        OnCue.Broadcast(Signal.cue,Signal.index,Corridor.TransformPosition(Local));
    },false,StudyGate);
    if (bStudyFrameChoices)
    {
        if (Before!=Run::Phase::Seated && Motion->Current().phase==Run::Phase::Seated) LookBackAlarm.ReachedFinal();
        LookBackAlarm.FinishRestrike(Motion->Current().line,IsReducingFlashes());
    }
    ApplyMotion(Eye);
}
