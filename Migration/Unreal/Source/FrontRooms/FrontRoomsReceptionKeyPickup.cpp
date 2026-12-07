#include "FrontRoomsReceptionKeyPickup.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "SceneView.h"

namespace Pickup = frontrooms::migration::key_pickup;

namespace
{
    int32 PartIndex(const UStaticMesh& Asset, EFrontRoomsKeyPickupKind Kind)
    {
        const FString Folder = FPackageName::GetLongPackagePath(Asset.GetOutermost()->GetName());
        const FString Kit = FPackageName::GetShortName(Folder);
        if (Kit == TEXT("Kit_KeyRing")) return 1;
        if (Kind == EFrontRoomsKeyPickupKind::Stair)
        {
            // Unity's BlankFor permits the zone blank when the nickel asset is absent.
            if (Kit == TEXT("Kit_Key_Zone_Nickel") || Kit == TEXT("Kit_Key_Zone")) return 0;
            if (Kit == TEXT("Kit_KeyTag_Long_White")) return 2;
        }
        else
        {
            if (Kit == TEXT("Kit_Key_RoundBow")) return 0;
            if (Kit == TEXT("Kit_KeyTag_Round_White")) return 2;
        }
        return INDEX_NONE;
    }

    FQuat UnityRotation(double X, double Y, double Z, double W)
    {
        return FQuat(Z, X, Y, W).GetNormalized();
    }

    FVector UnityPosition(double X, double Y, double Z)
    {
        return 100. * FVector(Z, X, Y);
    }

    FVector HeldPoint(FMinimalViewInfo View, const APlayerController& Player)
    {
        int32 Width = 0;
        int32 Height = 0;
        Player.GetViewportSize(Width, Height);
        if (Width <= 0 || Height <= 0)
        {
            Height = 1080;
            Width = FMath::RoundToInt(View.AspectRatio * Height);
        }
        const FIntRect Bounds(0, 0, FMath::Max(1, Width), FMath::Max(1, Height));
        FSceneViewProjectionData Projection;
        Projection.SetViewRectangle(Bounds);
        const auto* Local = Player.GetLocalPlayer();
        FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(View,
            View.AspectRatioAxisConstraint.Get(Local ? Local->AspectRatioAxisConstraint.GetValue() : AspectRatio_MaintainXFOV),
            Bounds, Projection);
        const FMatrix& Matrix = Projection.ProjectionMatrix;
        const FVector CameraLocal(Pickup::HeldDepthCm,
            Pickup::HeldDepthCm * (2. * Pickup::HeldViewportX - 1. - Matrix.M[2][0]) / Matrix.M[0][0],
            Pickup::HeldDepthCm * (2. * Pickup::HeldViewportY - 1. - Matrix.M[2][1]) / Matrix.M[1][1]);
        return View.Location + View.Rotation.RotateVector(CameraLocal);
    }

    FVector ClampContact(const UCameraComponent& Camera, const APawn* Pawn, const UPrimitiveComponent* Trigger, FVector Eye, FVector Target)
    {
        TArray<FHitResult> Hits;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsReceptionHeldKey), false, Pawn);
        if (Trigger) Query.AddIgnoredComponent(Trigger);
        Camera.GetWorld()->SweepMultiByObjectType(Hits, Eye, Target, FQuat::Identity,
            FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(10.f), Query);
        double Fraction = 1.;
        for (const auto& Hit : Hits)
            if (const auto* Part = Hit.GetComponent(); Part && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
                Fraction = FMath::Min(Fraction, static_cast<double>(Hit.Time));
        return FMath::Lerp(Eye, Target, Fraction);
    }
}

bool FFrontRoomsKeyPickupPresentation::Begin(USceneComponent* InRoot, UPrimitiveComponent* InUseTarget,
    APlayerController* Player, EFrontRoomsKeyPickupKind InKind)
{
    const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    auto* View = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
    if (!InRoot || !View || !View->GetWorld() || View->ProjectionMode != ECameraProjectionMode::Perspective) return false;
    FPart Found[3];
    for (USceneComponent* Child : InRoot->GetAttachChildren())
    {
        auto* Mesh = Cast<UStaticMeshComponent>(Child);
        const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
        if (!Asset || Mesh->Mobility != EComponentMobility::Movable) continue;
        const int32 Index = PartIndex(*Asset, InKind);
        if (Index != INDEX_NONE)
        {
            if (Found[Index].Mesh.IsValid()) return false;
            Found[Index] = {Mesh, Mesh->GetRelativeTransform()};
        }
    }
    for (const auto& Part : Found)
        if (!Part.Mesh.IsValid()) return false;

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Parts); ++Index) Parts[Index] = Found[Index];
    Kind = InKind;
    Root = InRoot;
    UseTarget = InUseTarget;
    Reader = Player;
    Camera = View;
    RootRest = InRoot->GetRelativeTransform();
    From = InRoot->GetComponentTransform();
    Clock.Begin();

    // The source uses the base eye, before rendered camera motion. Positive UE pitch looks up.
    static const auto* CameraMotion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    const float Motion = CameraMotion ? FMath::Clamp(CameraMotion->GetFloat(), 0.f, 1.f) : 1.f;
    const FVector To = From.GetLocation() - View->GetComponentLocation();
    const FVector Forward = Player->GetControlRotation().Vector();
    const double ToPitch = FMath::RadiansToDegrees(FMath::Atan2(To.Z, To.Size2D()));
    const double ViewPitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Forward.Z, -1., 1.)));
    Aim.Begin(static_cast<float>(To.SizeSquared() * .0001),
        static_cast<float>(FVector::DotProduct(Forward, To.GetSafeNormal())),
        static_cast<float>(ToPitch - ViewPitch), Motion);
    return true;
}

bool FFrontRoomsKeyPickupPresentation::HasView() const
{
    return Root.IsValid() && Camera.IsValid() && Reader.IsValid() && Camera->GetOwner() == Reader->GetPawn();
}

float FFrontRoomsKeyPickupPresentation::StepAim(float WorldSeconds, float LookDegrees)
{
    return Clock.Active() && HasView() ? Aim.Step(WorldSeconds, LookDegrees) : 0.f;
}

void FFrontRoomsKeyPickupPresentation::Place()
{
    if (!HasView()) return;
    auto& View = *Camera.Get();
    FMinimalViewInfo Lens;
    View.GetCameraView(0.f, Lens);
    const FVector Eye = Lens.Location;
    const FQuat Orientation = Lens.Rotation.Quaternion();
    const FVector Target = ClampContact(View, Reader->GetPawn(), UseTarget.Get(), Eye, HeldPoint(Lens, *Reader.Get()));
    const FQuat Facing = FRotationMatrix::MakeFromXZ((Eye - Target).GetSafeNormal(UE_SMALL_NUMBER, -Orientation.GetForwardVector()),
        Orientation.GetUpVector()).ToQuat();
    const double Travel = Pickup::Travel(Clock.Age());
    const FVector At = FMath::Lerp(From.GetLocation(), Target, Travel);
    Root->SetWorldLocationAndRotation(At, FQuat::Slerp(From.GetRotation(), Facing, Travel));

    // FrontRoomsKeyAssembly uses its held pose with a per-tag offset and the blank's ring hole.
    const FQuat Key = UnityRotation(.108778, -.679604, -.110192, .717052);
    const FQuat Ring = UnityRotation(-.10795, .538633, .394987, .736347);
    const bool bStair = Kind == EFrontRoomsKeyPickupKind::Stair;
    const FVector Shift = bStair ? UnityPosition(.00266, .00107, 0.) : UnityPosition(.00176, .00173, 0.);
    const FVector HoleShift = bStair ? FVector::ZeroVector : Key.RotateVector(UnityPosition(0., 0., -.0015));
    const FVector Points[] = {
        UnityPosition(-.025498, .019907, .00237) + Shift + HoleShift,
        UnityPosition(.000461, .02477, -.004402) + Shift,
        UnityPosition(.012725, .008633, -.0021) + Shift
    };
    const FQuat Rotations[] = {Key, Ring, FQuat::Identity};
    const double Depth = FVector::DotProduct(At - Eye, Orientation.GetForwardVector());
    const bool bUseHeldLayer = bHeldLayer || Depth < 1.5 * Pickup::HeldDepthCm;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Parts); ++Index)
    {
        const auto& Part = Parts[Index];
        auto* Mesh = Part.Mesh.Get();
        if (!Mesh) continue;
        if (bUseHeldLayer && !bHeldLayer) Mesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        FQuat PartRotation = FQuat::Slerp(Part.Rest.GetRotation(), Rotations[Index], Travel);
        if (Index == 2)
            PartRotation *= FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Pickup::TagAngle(Clock.SwayAge())));
        Mesh->SetRelativeTransform(FTransform(PartRotation,
            FMath::Lerp(Part.Rest.GetLocation(), Points[Index], Travel),
            FMath::Lerp(Part.Rest.GetScale3D(), FVector::OneVector, Travel)));
    }
    bHeldLayer = bUseHeldLayer;
}

void FFrontRoomsKeyPickupPresentation::Release()
{
    Aim.Reset();
    if (auto* InRoot = Root.Get()) InRoot->SetRelativeTransform(RootRest);
    for (auto& Part : Parts)
    {
        if (auto* Mesh = Part.Mesh.Get())
        {
            if (bHeldLayer) Mesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
            Mesh->SetRelativeTransform(Part.Rest);
        }
        Part = {};
    }
    Root.Reset();
    UseTarget.Reset();
    Reader.Reset();
    Camera.Reset();
    bHeldLayer = false;
}
