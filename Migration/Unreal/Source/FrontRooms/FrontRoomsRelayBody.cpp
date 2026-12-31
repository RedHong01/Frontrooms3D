#include "FrontRoomsRelayBody.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsRelayAnimation.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReferenceSkeleton.h"

namespace
{
    constexpr TCHAR MeshPath[] = TEXT("/Game/FrontRooms/UnityImported/Characters/Relay/Relay_NightShift.Relay_NightShift");
    constexpr TCHAR PosePath[] = TEXT("FrontRooms/RuntimeData/relay-night-shift-poses.json");
    /** From here the cords and keys can be seen to swing. */
    constexpr double UpCloseCm = 800.;

#if !UE_BUILD_SHIPPING
    // Look at the body as it was before it learned to use doorways.
    TAutoConsoleVariable<bool> PlainBody(TEXT("FrontRooms.Relay.PlainBody"), false,
        TEXT("Draw the pursuer exactly on its own feet and heading: it snaps round, and walks upright through doorways."));
#endif
}

UFrontRoomsRelayBodyComponent::UFrontRoomsRelayBodyComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
    // UpdateBody moves it, and whoever calls that reads its bones next. The engine must not move it a second time.
    PrimaryComponentTick.bStartWithTickEnabled = false;
    AnimClass = UFrontRoomsRelayAnimation::StaticClass();
}

bool UFrontRoomsRelayBodyComponent::InitializeBody(FString& Error)
{
    if (bReady) return true;
    FString Json;
    const FString Path = FPaths::ProjectContentDir() / PosePath;
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
    if (!Mesh || !FFileHelper::LoadFileToString(Json, *Path))
    {
        Error = FString::Printf(TEXT("Relay requires its Night Shift mesh and authored pose file %s."), *Path);
        return false;
    }
    const TSharedRef<FFrontRoomsRelayRig> Read = MakeShared<FFrontRoomsRelayRig>();
    if (!Read->Read(Json, Mesh->GetRefSkeleton(), Error)) return false;
    Read->BindReport.Lods = Mesh->GetLODNum();
    Rig = Read;
    Perceiving.Bind(Read);
    Mount = Read->Mount();
    SetRelativeTransform(Mount);
    SetSkeletalMesh(Mesh, true);
    Dangles.Bind(*Read);
    bReady = true;
    ResetArrival(290.f);
    bReady = UpdateBody({});
    if (!bReady) Error = TEXT("Relay failed to initialize its skeletal transforms.");
    return bReady;
}

FTransform UFrontRoomsRelayBodyComponent::PlainTransform() const
{
    // On its own, the component stands wherever it was put. Carried, it has left the feet it is attached to.
    const USceneComponent* Feet = bCarried ? GetAttachParent() : nullptr;
    return Feet ? Mount * Feet->GetComponentTransform() : GetComponentTransform();
}

void UFrontRoomsRelayBodyComponent::ResetArrival(float CeilingCm)
{
    if (!bReady) return;
    if (bCarried) SetRelativeTransform(Mount);
    bCarried = false;
    Perceiving.Reset(GetComponentTransform(), CeilingCm);
    Drawn = Perceiving;
    Dangles.Reset();
    Lens.Reset();
    LastLensLevel = -1.f;
    if (LensSpot) LensSpot->SetVisibility(false);
}

bool UFrontRoomsRelayBodyComponent::UpdateBody(const FFrontRoomsRelayBodyInput& Input)
{
    if (!bReady || !GetSkinnedAsset()) return false;
    if (Perceiving.HasJumped(PlainTransform())) ResetArrival(Input.CeilingCm);
    if (!Perceiving.Update(Input, PlainTransform())) return false;

    const USceneComponent* Feet = GetAttachParent();
    bool bCarry = Input.Stage.IsSet() && Feet;
#if !UE_BUILD_SHIPPING
    bCarry &= !PlainBody.GetValueOnGameThread();
#endif
    if (bCarry)
    {
        const FTransform Ground = Feet->GetComponentTransform();
        if (!bCarried) Carriage.Reset(Ground);
        bCarried = true;
        const FFrontRoomsRelayCarried& Carried = Carriage.Advance(Ground, *Input.Stage, Input.DeltaSeconds);
        FFrontRoomsRelayBodyInput Shown = Input;
        Shown.CeilingCm = Carried.CeilingCm;
        Shown.DoorWeight = Carried.DoorWeight;
        Shown.DoorTravelCm = Carried.DoorTravelCm;
        SetWorldTransform(Mount * Carried.Root);
        if (!Drawn.Update(Shown, GetComponentTransform(), &Carried, &Perceiving)) return false;
    }
    else
    {
        if (bCarried) SetRelativeTransform(Mount);
        bCarried = false;
        Drawn = Perceiving;
    }
    if (Drawn.HeadSnapped()) Lens.SearchSnap(Input.bReducedFlashing);
    JoltDangles(Input);
    Dangles.Advance(Drawn, GetComponentTransform(), Input.DeltaSeconds, IsUpClose());

    auto* Animation = Cast<UFrontRoomsRelayAnimation>(GetAnimInstance());
    if (!Animation) return false;
    Drawn.WriteMeshPose(GetSkeletalMeshAsset()->GetRefSkeleton(), MeshPose, Animation->Pose);
    UpdateLODStatus();
    TickAnimation(Input.DeltaSeconds, false);
    RefreshBoneTransforms();
    return true;
}

void UFrontRoomsRelayBodyComponent::JoltDangles(const FFrontRoomsRelayBodyInput& Input)
{
    const FVector Forward = GetComponentTransform().TransformVectorNoScale(Rig->BindReport.ModelForward);
    if (Input.Stage && Input.Stage->Blows)
    {
        const FFrontRoomsRelayBlows& Blows = *Input.Stage->Blows;
        if (Blows.Last && *Blows.Last <= Blows.Clock && *Blows.Last > Blows.Clock - Input.DeltaSeconds)
            Dangles.Jolt(Forward * (Blows.bLastWasFinal ? -60. : -35.));
    }
    // The body checks at every footfall, and what hangs on it does not.
    FVector Ball;
    for (int32 Leg = 0; Leg < 2; ++Leg)
        if (Drawn.ReadFootPlant(Leg, Ball)) Dangles.Jolt(Forward * (Input.bRunning ? 16. : 9.));
}

bool UFrontRoomsRelayBodyComponent::IsUpClose() const
{
    const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    return Player && Player->PlayerCameraManager &&
        FVector::DistSquared(Player->PlayerCameraManager->GetCameraLocation(), GetComponentLocation()) < FMath::Square(UpCloseCm);
}

bool UFrontRoomsRelayBodyComponent::UpdateLens(const FFrontRoomsRelayLensInput& Input)
{
    if (!bReady || !FMath::IsFinite(Input.DeltaSeconds)) return false;
    if (Input.bSearchSnap) Lens.SearchSnap(Input.bReducedFlashing);
    if (Input.bDoorBlow) Lens.DoorBlow(Input.bFinalDoorBlow, Input.bReducedFlashing);
    Lens.Tick(FMath::Clamp(Input.DeltaSeconds, 0.f, .1f), Input.Motion, Input.bReducedFlashing, Input.bAllowWalkLight, Input.bInTheDark);

    const FName EmissionName(TEXT("RelayLensEmission"));
    if (!LensMaterial)
    {
        const int32 Slot = GetMaterialIndex(TEXT("Creature_LensOpal"));
        UMaterialInterface* Material = Slot != INDEX_NONE ? GetMaterial(Slot) : nullptr;
        FLinearColor Existing;
        if (Material && Material->GetVectorParameterValue(FMaterialParameterInfo(EmissionName), Existing))
            LensMaterial = CreateDynamicMaterialInstance(Slot);
    }
    const float Level = Lens.Level();
    if (LensMaterial && FMath::Abs(LastLensLevel - Level) > .0005f)
    {
        const FLinearColor FullEmission = FLinearColor::FromSRGBColor(FColor(204, 194, 166));
        LensMaterial->SetVectorParameterValue(EmissionName,
            FLinearColor(FullEmission.R * Level, FullEmission.G * Level, FullEmission.B * Level, 1.f));
        LastLensLevel = Level;
    }

    if (Lens.LightOn())
    {
        FVector Position, Direction;
        if (!GetBodyLocator(TEXT("lens"), Position, Direction)) return false;
        if (!LensSpot)
        {
            AActor* Owner = GetOwner();
            if (!IsValid(Owner)) return false;
            LensSpot = NewObject<USpotLightComponent>(Owner, NAME_None, RF_Transient);
            Owner->AddInstanceComponent(LensSpot);
            LensSpot->SetupAttachment(this);
            LensSpot->SetMobility(EComponentMobility::Movable);
            LensSpot->SetIntensityUnits(ELightUnits::Lumens);
            LensSpot->SetInnerConeAngle(35.f);
            LensSpot->SetOuterConeAngle(70.f);
            LensSpot->SetCastShadows(false);
            LensSpot->SetLightColor(FLinearColor::FromSRGBColor(FColor(255, 237, 204)));
            LensSpot->RegisterComponent();
        }
        const float FullSpotLumens = FrontRoomsPhotometry::SpotLumens(1.6f, LensSpot->OuterConeAngle);
        LensSpot->SetWorldLocationAndRotation(Position + Direction * 3.f, Direction.Rotation());
        LensSpot->SetAttenuationRadius(Lens.LightRangeMetres() * 100.f);
        LensSpot->SetIntensity(FullSpotLumens * Lens.LightLevel());
        LensSpot->SetVisibility(true);
    }
    else if (LensSpot)
    {
        LensSpot->SetVisibility(false);
        LensSpot->SetIntensity(0.f);
    }
    return LensMaterial != nullptr;
}

void UFrontRoomsRelayBodyComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    if (IsValid(LensSpot)) LensSpot->DestroyComponent();
    LensSpot = nullptr;
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

TArray<UFrontRoomsRelayBodyComponent::FLegPart, TInlineAllocator<6>> UFrontRoomsRelayBodyComponent::ReadLegs() const
{
    constexpr float RadiiCm[] = {22.f, 15.3f, 16.f};
    TArray<FLegPart, TInlineAllocator<6>> Parts;
    if (!bReady) return Parts;
    const auto At = [this](int32 Bone) { return GetBoneTransform(Rig->Bones[Bone].MeshIndex).GetLocation(); };
    for (const auto& Leg : Rig->Legs)
    {
        const FVector Joints[] = {At(Leg.Thigh), At(Leg.Shin), At(Leg.Foot), At(Leg.Toe != INDEX_NONE ? Leg.Toe : Leg.Foot)};
        for (int32 Part = 0; Part < UE_ARRAY_COUNT(RadiiCm); ++Part) Parts.Add({Joints[Part], Joints[Part + 1], RadiiCm[Part]});
    }
    return Parts;
}

bool UFrontRoomsRelayBodyComponent::GetBodyLocator(FName Name, FVector& WorldPosition, FVector& WorldDirection) const
{
    FVector Position, Direction;
    if (!bReady || !Drawn.Locate(Name, Position, Direction)) return false;
    WorldPosition = GetComponentTransform().TransformPosition(Position);
    WorldDirection = GetComponentTransform().TransformVectorNoScale(Direction);
    return true;
}

bool UFrontRoomsRelayBodyComponent::ReadLensForward(FVector& WorldDirection) const
{
    FVector Position, Direction;
    if (!bReady || !Perceiving.Locate(TEXT("lens"), Position, Direction)) return false;
    WorldDirection = PlainTransform().TransformVectorNoScale(Direction);
    return true;
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayBodyTest, "FrontRooms.Relay.Body",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayBodyTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay body test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Relay body test actor"), Owner)) return false;
    auto* Body = NewObject<UFrontRoomsRelayBodyComponent>(Owner);
    Owner->AddInstanceComponent(Body);
    Owner->SetRootComponent(Body);
    Body->RegisterComponent();
    FString Error;
    if (!Body->InitializeBody(Error))
    {
        AddError(Error);
        return false;
    }

    const FFrontRoomsRelayBindReport& Fit = Body->ReadBindReport();
    AddInfo(FString::Printf(TEXT("Night Shift bones %d poses %d LODs %d, bind scale %.9f cm/m residual %.9f cm origin %s"),
        Fit.Bones, Fit.Poses, Fit.Lods, Fit.ScaleCm, Fit.ResidualCm, *Fit.OriginCm.ToString()));
    TestEqual(TEXT("Authored bones"), Fit.Bones, 36);
    TestEqual(TEXT("Authored pose keys"), Fit.Poses, 10);
    TestEqual(TEXT("Imported skeletal LODs"), Fit.Lods, 3);
    TestTrue(TEXT("Reference skeleton fits the authored centimetre scale"),
        FMath::Abs(Fit.ScaleCm - 100.) < .1 && Fit.ResidualCm <= .5);
    TestTrue(TEXT("Body preserves the imported skinned asset"), Body->GetSkinnedAsset() != nullptr);

    const FTransform BodyTransform = Body->GetComponentTransform();
    const auto CheckLens = [&](const TCHAR* Label, double X, double Z)
    {
        FVector Position, Direction;
        if (!TestTrue(Label, Body->GetBodyLocator(TEXT("lens"), Position, Direction))) return;
        TestTrue(FString(Label) + TEXT(" authored position"), FMath::Abs(Position.X - X) < .15 && FMath::Abs(Position.Z - Z) < .15);
        TestTrue(FString(Label) + TEXT(" points forward and down"), Direction.X > .85 && Direction.Z < -.2);
    };
    // Numerically evaluated from the source JSON, Blender armature convention, and Unity’s original blend/pin rules.
    CheckLens(TEXT("Standard listen"), 78.0287, 172.7898);
    FFrontRoomsRelayBodyInput Input;
    Input.FaceLift = 1.f;
    TestTrue(TEXT("Update face lift"), Body->UpdateBody(Input));
    CheckLens(TEXT("Raised listen"), 72.0297, 202.7885);

    Input.FaceLift = 0.f;
    Input.CeilingCm = 520.f;
    Body->ResetArrival(Input.CeilingCm);
    TestTrue(TEXT("Update tall room"), Body->UpdateBody(Input));
    CheckLens(TEXT("Tall room"), 59.9993, 292.1418);

    Input.DoorWeight = 1.f;
    constexpr float Travels[] = { -62.f, 0.f, 60.f };
    constexpr double LensX[] = { 108.0045, 98.0065, 70.0074 };
    constexpr double LensZ[] = { 145.1406, 148.1398, 174.1409 };
    for (int32 Phase = 0; Phase < 3; ++Phase)
    {
        Input.DoorTravelCm = Travels[Phase];
        TestTrue(TEXT("Update door pose"), Body->UpdateBody(Input));
        const FString Label = FString::Printf(TEXT("Door phase %d"), Phase);
        CheckLens(*Label, LensX[Phase], LensZ[Phase]);
    }

    TestTrue(TEXT("Pose update leaves the mounted body frame in place"), Body->GetComponentTransform().Equals(BodyTransform));
    TestTrue(TEXT("Pose updates skin bones rather than just locators"),
        FMath::Abs(Body->GetBoneLocation(TEXT("head")).Z - LensZ[2]) > 1.);
    return !HasAnyErrors();
}
#endif
