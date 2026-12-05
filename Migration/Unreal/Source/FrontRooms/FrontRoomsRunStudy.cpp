#include "FrontRoomsRunStudy.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "../../../UnrealCore/FrontRoomsRunStudyLamps.hpp"

namespace
{
    UMaterialInterface* RunMaterial(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path));
    }

    UStaticMesh* RunMesh(const TCHAR* Path)
    {
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, Path));
    }

    template <typename T>
    T* Part(AActor& Owner, USceneComponent& Parent, FVector At)
    {
        auto* Component = NewObject<T>(&Owner);
        Owner.AddInstanceComponent(Component);
        Component->SetupAttachment(&Parent);
        Component->SetRelativeLocation(At);
        Component->SetMobility(EComponentMobility::Movable);
        return Component;
    }

    void Surface(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube, UMaterialInterface& Material,
        FVector Minimum, FVector Maximum)
    {
        auto* Component = Part<UStaticMeshComponent>(Owner, Parent, (Minimum + Maximum) * .5);
        Component->SetRelativeScale3D((Maximum - Minimum) / 100.);
        Component->SetStaticMesh(&Cube);
        Component->SetMaterial(0, &Material);
        Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Component->RegisterComponent();
    }
}

AFrontRoomsRunStudyMode::AFrontRoomsRunStudyMode()
{
    DefaultPawnClass = AFrontRoomsRunStudyWalker::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

void AFrontRoomsRunStudyMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    const bool bPhone = UGameplayStatics::HasOption(Options, TEXT("RunPhoneStrips"));
    if (ErrorMessage.IsEmpty() && !BuildStudy(bPhone)) ErrorMessage = TEXT("Run! native preview could not load the authored assets.");
}

bool AFrontRoomsRunStudyMode::BuildStudy(bool bPhoneStrips)
{
    auto* Cube = RunMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Floor = RunMaterial(TEXT("RunB_Floor"));
    auto* Lane = RunMaterial(TEXT("RunB_FloorLane"));
    auto* Accent = RunMaterial(TEXT("RunB_FloorAccent"));
    auto* LowerWall = RunMaterial(TEXT("RunB_BlockLower"));
    auto* UpperWall = RunMaterial(TEXT("RunB_BlockUpper"));
    auto* Soffit = RunMaterial(TEXT("RunB_Soffit"));
    auto* Door = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_SteelRun_DA/")
        TEXT("Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0.Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0"));
    auto* Housing = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Strip/Models/ZL_STRIP/ZL_STRIP_Housing_L0.ZL_STRIP_Housing_L0"));
    auto* Lens = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Strip/Models/ZL_STRIP/ZL_STRIP_Lens.ZL_STRIP_Lens"));
    auto* RedLens = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Strip/Models/ZL_STRIP/ZL_STRIP_LensRed.ZL_STRIP_LensRed"));
    if (!Cube || !Floor || !Lane || !Accent || !LowerWall || !UpperWall || !Soffit || !Door || !Housing || !Lens || !RedLens) return false;

    const FTransform Pose = FTransform::Identity;
    Mechanism = GetWorld()->SpawnActorDeferred<AFrontRoomsRecedingRun>(AFrontRoomsRecedingRun::StaticClass(), Pose);
    if (!Mechanism) return false;
    Mechanism->UsePhoneStrips(bPhoneStrips);
    Mechanism->FinishSpawning(Pose);
    if (!Mechanism || !Mechanism->Build() || !Mechanism->GetGoalMount()) return false;
    auto& Root = *Mechanism->GetRootComponent();
    auto& StudyActor = *Mechanism;
    AddTickPrerequisiteActor(Mechanism);
    Mechanism->OnCue.AddWeakLambda(this, [this](frontrooms::migration::run_recede::Cue Cue, int32 Index, FVector)
    {
        if (Cue == frontrooms::migration::run_recede::Cue::StripStrike && Strips.IsValidIndex(9 + Index))
            Strips[9 + Index].StrikeAt = FMath::Max(0.f, LightClock);
    });
    const auto Box = [&](UMaterialInterface& Material, FVector A, FVector B)
    {
        Surface(StudyActor, Root, *Cube, Material, A, B);
    };
    // Scene 4 SP7, 1 x 14 cells. The lane, accent and field are adjoining surfaces.
    Box(*Floor, {-600., -142., -16.}, {0., 142., 0.});
    Box(*Lane, {0., -45., -16.}, {4200., 45., 0.});
    Box(*Accent, {0., -75., -16.}, {4200., -45., 0.});
    Box(*Accent, {0., 45., -16.}, {4200., 75., 0.});
    Box(*Floor, {0., -142., -16.}, {4200., -75., 0.});
    Box(*Floor, {0., 75., -16.}, {4200., 142., 0.});
    Box(*Soffit, {-600., -142., 290.}, {4200., 142., 306.});
    for (const double Across : {-150., 150.})
    {
        Box(*LowerWall, {-600., Across - 8., 0.}, {4200., Across + 8., 120.});
        Box(*UpperWall, {-600., Across - 8., 120.}, {4200., Across + 8., 290.});
    }
    Box(*UpperWall, {-616., -158., 0.}, {-600., 158., 290.});
    Box(*UpperWall, {-8., -142., 0.}, {8., -70., 220.});
    Box(*UpperWall, {-8., 70., 0.}, {8., 142., 220.});
    Box(*UpperWall, {-8., -142., 220.}, {8., 142., 290.});

    Box(*Floor, {4200., -150., -20.}, {5100., 750., 0.});
    Box(*Soffit, {4200., -150., 540.}, {5100., 750., 556.});
    Box(*UpperWall, {5100., -150., 0.}, {5116., 750., 540.});
    Box(*UpperWall, {4200., -166., 0.}, {5100., -150., 540.});
    Box(*UpperWall, {4200., 750., 0.}, {5100., 766., 540.});
    Box(*UpperWall, {4200., 142., 0.}, {4216., 750., 540.});
    Box(*UpperWall, {4200., -150., 290.}, {4216., 142., 540.});

    auto* DoorPanel = Part<UStaticMeshComponent>(StudyActor, *Mechanism->GetGoalMount(), FVector::ZeroVector);
    DoorPanel->SetStaticMesh(Door);
    DoorPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DoorPanel->RegisterComponent();
    GoalCollider = Part<UBoxComponent>(StudyActor, *Mechanism->GetGoalMount(), {50., 0., 105.});
    GoalCollider->SetBoxExtent({49., 2.25, 104.});
    GoalCollider->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    GoalCollider->RegisterComponent();

    const auto Lamp = [&](FVector At, bool bHall)
    {
        const auto DrawPart = [&](UStaticMesh& Source)
        {
            auto* Draw = Part<UStaticMeshComponent>(StudyActor, Root, At);
            Draw->SetStaticMesh(&Source);
            Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Draw->SetCastShadow(false);
            if (bHall) Draw->SetRelativeScale3D(FVector(1.6));
            Draw->RegisterComponent();
            return Draw;
        };
        auto* Body = DrawPart(*Housing);
        auto* White = DrawPart(*Lens);
        auto* Red = bHall ? nullptr : DrawPart(*RedLens);
        auto* Spot = Part<USpotLightComponent>(StudyActor, Root, At - FVector(0., 0., 11.));
        Spot->SetRelativeRotation(FRotator(-90., 0., 0.));
        Spot->SetAttenuationRadius(bHall ? 1400.f : 1000.f);
        Spot->SetInnerConeAngle(62.f);
        Spot->SetOuterConeAngle(86.f);
        Spot->SetIntensityUnits(ELightUnits::Lumens);
        Spot->SetIntensity(350.f * 5.5f * (bHall ? 1.6f : 1.f));
        Spot->SetLightColor(FLinearColor(.7874f, .8900f, 1.f));
        Spot->RegisterComponent();
        if (!bHall)
        {
            Strips.Add({Body, White, Red, Spot});
            const bool bOpen = Strips.Num() <= 9;
            Body->SetVisibility(bOpen);
            White->SetVisibility(bOpen);
            Red->SetVisibility(false);
            Spot->SetVisibility(bOpen);
        }
    };
    for (int32 I = 0; I < 14; ++I) Lamp({180. + 300. * I, 0., 290.}, false);
    for (int32 X = 0; X < 3; ++X)
        for (int32 Y = 0; Y < 3; ++Y)
            Lamp({4350. + 300. * X, 300. * Y, 540.}, true);

    return true;
}

void AFrontRoomsRunStudyMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Motion = Mechanism ? Mechanism->GetMotion() : nullptr;
    if (!Motion || Motion->Clock() < 0.f) return;
    LightClock = LightClock < 0.f ? Motion->Clock() : LightClock + FMath::Clamp(DeltaSeconds, 0.f, .1f);
    if (FinalSeatAt < 0.f && Motion->Current().phase == frontrooms::migration::run_recede::Phase::Seated)
        FinalSeatAt = LightClock;

    const int32 Revealed = 9 + Motion->RevealedCells();
    const FLinearColor White(.7874f, .89f, 1.f), Alarm(1.f, .00490f, .00598f);
    for (int32 I = 0; I < Strips.Num(); ++I)
    {
        auto& Strip = Strips[I];
        const auto Levels = frontrooms::migration::run_study::LookB(I, Revealed, LightClock, Strip.StrikeAt, FinalSeatAt);
        Strip.Housing->SetVisibility(I < Revealed);
        Strip.White->SetVisibility(Levels.white > .001f);
        Strip.Red->SetVisibility(Levels.red > .001f);
        const float A = 5.5f * Levels.white, B = 3.5f * Levels.red;
        const float Sum = A + B;
        Strip.Light->SetVisibility(Sum > .001f);
        if (Sum <= .001f) continue;
        Strip.Light->SetIntensity(350.f * Sum);
        Strip.Light->SetLightColor((White * A + Alarm * B) / Sum);
    }
}

void AFrontRoomsRunStudyMode::RestartPlayer(AController* NewPlayer)
{
    if (!NewPlayer || !Mechanism) return;
    RestartPlayerAtTransform(NewPlayer, FTransform(FRotator::ZeroRotator, FVector(-200., 0., 90.)));
    if (auto* Player = Cast<APlayerController>(NewPlayer)) Player->SetControlRotation(FRotator::ZeroRotator);
}

void AFrontRoomsRunStudyMode::TryGoal(AFrontRoomsRunStudyWalker& Walker)
{
    if (!Mechanism || !GoalCollider || !Mechanism->GetMotion() ||
        Mechanism->GetMotion()->Current().phase != frontrooms::migration::run_recede::Phase::Seated) return;
    const auto* Camera = Walker.FrontRoomsCamera.Get();
    const FVector Eye = Camera->GetComponentLocation();
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + 240. * Camera->GetForwardVector(), ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(RunGoalUse), false, &Walker)) || Hit.GetComponent() != GoalCollider) return;
    bGoalOpen = !bGoalOpen;
    Mechanism->GetGoalMount()->SetRelativeRotation(FRotator(0., bGoalOpen ? -5. : 90., 0.));
}

void AFrontRoomsRunStudyWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAction(TEXT("Interact"), IE_Pressed, this, &AFrontRoomsRunStudyWalker::TryGoal);
}

void AFrontRoomsRunStudyWalker::TryGoal()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsRunStudyMode>()) Mode->TryGoal(*this);
}
