#include "FrontRoomsPhoneChargerShot.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "FrontRoomsPhoneCardPrint.h"
#include "FrontRoomsPlayerPhone.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr double CardHeight = 7.62;
    constexpr double CardWidth = 12.70;
    constexpr double CardShare = 0.50;
    constexpr double CardVerticalFov = 36.0;
    constexpr float CancelAfter = 0.20f;
    constexpr float ReturnSeconds = 0.40f;
    constexpr float CardDelay = 0.12f;

    UStaticMesh* FindChargerMesh(const TCHAR* Kit, const TCHAR* Part = nullptr)
    {
        const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Kit, Part ? Part : Kit);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Kit, *Object, *Object);
        return ConstructorHelpers::FObjectFinderOptional<UStaticMesh>(*Path).Get();
    }

    bool ReadFace(UStaticMesh* Mesh, FName CentreName, FName NormalName, FName UpName, FVector& Centre, FQuat& Basis)
    {
        const UStaticMeshSocket* Face = Mesh ? Mesh->FindSocket(CentreName) : nullptr;
        const UStaticMeshSocket* Normal = Mesh ? Mesh->FindSocket(NormalName) : nullptr;
        const UStaticMeshSocket* Up = Mesh ? Mesh->FindSocket(UpName) : nullptr;
        if (!Face || !Normal || !Up) return false;
        Centre = Face->RelativeLocation;
        const FVector Forward = Normal->RelativeLocation - Centre;
        const FVector Vertical = Up->RelativeLocation - Centre;
        if (Forward.IsNearlyZero() || Vertical.IsNearlyZero() || FVector::CrossProduct(Forward, Vertical).IsNearlyZero()) return false;
        Basis = FRotationMatrix::MakeFromXZ(Forward, Vertical).ToQuat();
        return true;
    }

    FVector ObjectPath(FVector From, FVector Deflection, FVector To, double Alpha)
    {
        const double Left = 1.0 - Alpha;
        return From * Left * Left + (From + Deflection) * (2.0 * Left * Alpha) + To * Alpha * Alpha;
    }

    void PutPart(UStaticMeshComponent& Part, FVector Reference, FVector At, FQuat Rotation)
    {
        Part.SetRelativeLocationAndRotation(At - Rotation.RotateVector(Reference * Part.GetRelativeScale3D()), Rotation);
    }

    float Ratio(float Time, float Duration)
    {
        return Duration <= UE_SMALL_NUMBER ? 1.0f : FMath::Clamp(Time / Duration, 0.0f, 1.0f);
    }

    void RemovePart(UStaticMeshComponent* Part)
    {
        if (!Part) return;
        if (AActor* Actor = Part->GetOwner()) Actor->RemoveInstanceComponent(Part);
        Part->DestroyComponent();
    }
}

UFrontRoomsPhoneChargerShotComponent::UFrontRoomsPhoneChargerShotComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetMesh = FindChargerMesh(TEXT("Kit_PhoneChargeSet"));
    FoundCardMesh = FindChargerMesh(TEXT("Kit_PhoneChargeSet"), TEXT("card"));
    CardMesh = FindChargerMesh(TEXT("Kit_PhoneChargeCard"));
    ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Plastic(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PhonePlastic.M_Prop_PhonePlastic"), LOAD_NoWarn);
    HeldPlastic = Plastic.Get();
}

bool UFrontRoomsPhoneChargerShotComponent::BeginShot(UFrontRoomsPlayerPhoneComponent* Phone, UCameraComponent* Camera,
    APlayerController* Player, const FTransform& AuthoredDeskPose, float MotionTimeScale)
{
    auto* Teaching = Player && Player->GetGameInstance() ? Player->GetGameInstance()->GetSubsystem<UFrontRoomsPhoneChargerTeaching>() : nullptr;
    if (IsPresenting() || !Teaching || Teaching->bPresented || !Phone || !Camera || !Player->IsLocalController() ||
        !SetMesh || !CardMesh || !FApp::CanEverRender()) return false;

    FVector FoundFace;
    FQuat FoundBasis;
    // Both set meshes use the kit origin. The split import stores the authored anchors on the found card.
    const bool bFoundCardPose = ReadFace(SetMesh, TEXT("card"), TEXT("card_dir"), TEXT("card_up"), FoundFace, FoundBasis) ||
        ReadFace(FoundCardMesh, TEXT("card"), TEXT("card_dir"), TEXT("card_up"), FoundFace, FoundBasis);
    if (!bFoundCardPose || !ReadFace(CardMesh, TEXT("face"), TEXT("face_dir"), TEXT("up"), CardFace, CardBasis)) return false;
    const FQuat FoundRotation = FoundBasis * CardBasis.Inverse();
    FoundCard = FTransform(FoundRotation, FoundFace - FoundRotation.RotateVector(CardFace));

    SetPart = MakePart(SetMesh, *Camera);
    CardPart = MakePart(CardMesh, *Camera);
    if (!SetPart || !CardPart)
    {
        ShutdownShot();
        return false;
    }
    FrontRoomsPhoneCardPrint::Follow(*CardPart, CardPrintLanguage);
    if (HeldPlastic)
    {
        const TArray<FStaticMaterial>& Slots = SetMesh->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            if (Slots[Index].MaterialSlotName == TEXT("Prop_PlasticBlack") ||
                (Slots[Index].MaterialInterface && Slots[Index].MaterialInterface->GetFName() == TEXT("M_Prop_PlasticBlack")))
                SetPart->SetMaterial(Index, HeldPlastic);
        }
    }

    SetCentre = SetMesh->GetBounds().Origin;
    DeskPose = AuthoredDeskPose;
    SourcePhone = Phone;
    ViewCamera = Camera;
    ViewPlayer = Player;
    SavedFov = Camera->FieldOfView;
    SavedFirstPersonFov = Camera->FirstPersonFieldOfView;
    const double Metres = FVector::Dist(Camera->GetComponentLocation(), DeskPose.TransformPosition(SetCentre)) * 0.01;
    MotionScale = FMath::Max(0.0f, MotionTimeScale);
    EnterDuration = FMath::Clamp(static_cast<float>(0.30 + 0.12 * Metres), 0.40f, 0.55f) * MotionScale;
    ReadAge = Time = 0.0f;
    Phase = EShotPhase::Opening;
    Teaching->bPresented = true;
    UpdateOpening();
    return true;
}

bool UFrontRoomsPhoneChargerShotComponent::IsReading() const
{
    return Phase == EShotPhase::Opening || Phase == EShotPhase::Reading;
}

void UFrontRoomsPhoneChargerShotComponent::TickShot(float RealDelta)
{
    if (!IsPresenting()) return;
    if (!ViewCamera.IsValid() || !ViewPlayer.IsValid() || !SourcePhone.IsValid() ||
        !SourcePhone->IsActive() || !SetPart || !CardPart)
    {
        ShutdownShot();
        return;
    }

    FrontRoomsPhoneCardPrint::Follow(*CardPart, CardPrintLanguage);
    const float Step = FMath::Clamp(RealDelta, 0.0f, 0.25f);
    Time += Step;
    if (IsReading())
    {
        ReadAge += Step;
        UpdateOpening();
        if (Time >= EnterDuration) Phase = EShotPhase::Reading;
    }
    else if (Phase == EShotPhase::Pocketing)
    {
        UpdatePocket();
        if (Time >= ReturnSeconds * MotionScale) ShutdownShot();
    }
}

bool UFrontRoomsPhoneChargerShotComponent::TryCloseShot()
{
    if (!IsReading()) return false;
    if (ReadAge < CancelAfter) return true;
    if (!ViewCamera.IsValid() || !SetPart || !CardPart)
    {
        ShutdownShot();
        return true;
    }
    SetStart = SetPart->GetRelativeTransform();
    CardStart = CardPart->GetRelativeTransform();
    PocketFromFov = ViewCamera->FieldOfView;
    PocketFromFirstPersonFov = ViewCamera->FirstPersonFieldOfView;
    Time = 0.0f;
    Phase = EShotPhase::Pocketing;
    if (auto* Phone = SourcePhone.Get()) Phone->FinalizeChargerCard();
    if (MotionScale == 0.0f) ShutdownShot();
    return true;
}

void UFrontRoomsPhoneChargerShotComponent::ShutdownShot()
{
    if (IsPresenting())
    {
        if (auto* Camera = ViewCamera.Get())
        {
            Camera->SetFieldOfView(SavedFov);
            Camera->FirstPersonFieldOfView = SavedFirstPersonFov;
        }
        if (auto* Phone = SourcePhone.Get()) Phone->FinalizeChargerCard();
    }
    Phase = EShotPhase::Idle;
    RemovePart(SetPart.Get());
    RemovePart(CardPart.Get());
    SetPart = nullptr;
    CardPart = nullptr;
    CardPrintLanguage.Reset();
    SourcePhone.Reset();
    ViewCamera.Reset();
    ViewPlayer.Reset();
}

void UFrontRoomsPhoneChargerShotComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ShutdownShot();
    Super::EndPlay(EndPlayReason);
}

UStaticMeshComponent* UFrontRoomsPhoneChargerShotComponent::MakePart(UStaticMesh* Asset, UCameraComponent& Camera) const
{
    AActor* Actor = GetOwner();
    if (!Actor || !Asset) return nullptr;
    auto* Part = NewObject<UStaticMeshComponent>(Actor, NAME_None, RF_Transient);
    Part->SetStaticMesh(Asset);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->SetOnlyOwnerSee(true);
    Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    Part->SetupAttachment(&Camera);
    Actor->AddInstanceComponent(Part);
    Part->RegisterComponent();
    return Part;
}

double UFrontRoomsPhoneChargerShotComponent::Aspect() const
{
    int32 Width = 0, Height = 0;
    if (const auto* Player = ViewPlayer.Get()) Player->GetViewportSize(Width, Height);
    return Width > 0 && Height > 0 ? double(Width) / Height : 16.0 / 9.0;
}

void UFrontRoomsPhoneChargerShotComponent::UpdateOpening()
{
    UCameraComponent& Camera = *ViewCamera.Get();
    const float Alpha = Ratio(Time, EnterDuration);
    const double Weight = (1.0 - FMath::Cos(UE_PI * Alpha)) * 0.5;
    const double Delayed = FMath::Clamp((Weight - CardDelay) / (1.0 - CardDelay), 0.0, 1.0);
    const double AspectRatio = Aspect();
    const double TargetVerticalTangent = FMath::Tan(FMath::DegreesToRadians(CardVerticalFov * 0.5));
    const float TargetHorizontalFov = static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(AspectRatio * TargetVerticalTangent)));
    Camera.SetFieldOfView(FMath::Lerp(SavedFov, TargetHorizontalFov, static_cast<float>(Weight)));
    Camera.FirstPersonFieldOfView = FMath::Lerp(SavedFirstPersonFov, TargetHorizontalFov, static_cast<float>(Weight));
    const double ShownFov = Camera.bEnableFirstPersonFieldOfView ? Camera.FirstPersonFieldOfView : Camera.FieldOfView;
    const double TanH = FMath::Tan(FMath::DegreesToRadians(ShownFov * 0.5));
    const double TanV = TanH / AspectRatio;

    const double Share = FMath::Min(CardShare, 0.90 * AspectRatio * CardHeight / CardWidth);
    CardDistance = CardHeight / (2.0 * Share * TanV);
    const FVector CardAt(CardDistance, 0.0, 0.20 * TanV * CardDistance);
    const double SetScreenY = 0.60 - Share * 0.5 - 0.06;
    const FVector SetRay(1.0, 0.20 * TanH, (2.0 * SetScreenY - 1.0) * TanV);
    double SetDepth = 2.6 * CardDistance;
    const FTransform CameraPose = Camera.GetComponentTransform();
    const FVector Eye = CameraPose.GetLocation();
    FHitResult Sweep;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsChargerCloseUp), false, GetOwner());
    if (GetWorld()->SweepSingleByChannel(Sweep, Eye, CameraPose.TransformPosition(SetRay * SetDepth), FQuat::Identity,
        ECC_Visibility, FCollisionShape::MakeSphere(13.0f), Query))
    {
        SetDepth = FMath::Max(1.6 * CardDistance, Sweep.Distance / SetRay.Size());
    }
    const FVector SetAt = SetRay * SetDepth;
    const FQuat Facing = FRotationMatrix::MakeFromXZ(-SetAt.GetSafeNormal(), FVector::UpVector).ToQuat();
    const FQuat SetView = FQuat(Facing.GetRightVector(), FMath::DegreesToRadians(40.0)) * Facing *
        FQuat(FVector::UpVector, FMath::DegreesToRadians(15.0));
    const FQuat CardView = FRotationMatrix::MakeFromXZ(-FVector::ForwardVector, FVector::UpVector).ToQuat() * CardBasis.Inverse();

    const FTransform DeskRelative = DeskPose.GetRelativeTransform(CameraPose);
    const FTransform FoundRelative = FoundCard * DeskRelative;
    const FVector SetFrom = DeskRelative.TransformPosition(SetCentre);
    const FVector CardFrom = FoundRelative.TransformPosition(CardFace);
    const FVector Slide = CameraPose.InverseTransformVectorNoScale((Eye - DeskPose.TransformPosition(FoundCard.GetLocation())).GetSafeNormal2D()) * 6.0;
    const FVector Lift = CameraPose.InverseTransformVectorNoScale(FVector::UpVector) * 12.0;

    PutPart(*SetPart, SetCentre, ObjectPath(SetFrom, Lift, SetAt, Weight), FQuat::Slerp(DeskRelative.GetRotation(), SetView, Weight));
    PutPart(*CardPart, CardFace, ObjectPath(CardFrom, Slide, CardAt, Delayed), FQuat::Slerp(FoundRelative.GetRotation(), CardView, Delayed));
}

void UFrontRoomsPhoneChargerShotComponent::UpdatePocket()
{
    UCameraComponent& Camera = *ViewCamera.Get();
    const double P = FMath::Sin(Ratio(Time, ReturnSeconds * MotionScale) * UE_HALF_PI);
    Camera.SetFieldOfView(FMath::Lerp(PocketFromFov, SavedFov, static_cast<float>(P)));
    Camera.FirstPersonFieldOfView = FMath::Lerp(PocketFromFirstPersonFov, SavedFirstPersonFov, static_cast<float>(P));
    const double ShownFov = Camera.bEnableFirstPersonFieldOfView ? Camera.FirstPersonFieldOfView : Camera.FieldOfView;
    const double TanV = FMath::Tan(FMath::DegreesToRadians(ShownFov * 0.5)) / Aspect();
    const auto Drop = [&](UStaticMeshComponent& Part, const FTransform& Start, FVector Reference, bool bTip)
    {
        const FVector From = Start.TransformPosition(Reference);
        const double Depth = FMath::Max(8.0, From.X - 0.25 * CardDistance);
        const FVector To(Depth, From.Y + 0.30 * CardDistance, -1.4 * Depth * TanV);
        const FVector Mid = FMath::Lerp(From, To, 0.5) + FVector::RightVector * (0.15 * CardDistance);
        const FQuat Initial = Start.GetRotation();
        const FQuat End = bTip ? FQuat(FVector::RightVector, FMath::DegreesToRadians(-25.0)) * Initial : Initial;
        PutPart(Part, Reference, ObjectPath(From, Mid - From, To, P), FQuat::Slerp(Initial, End, P));
        Part.SetVisibility(1.0 - P >= 0.04);
    };
    Drop(*SetPart, SetStart, SetCentre, false);
    Drop(*CardPart, CardStart, CardFace, true);
}
