#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneHeldLcd.h"
#include "FrontRoomsPhoneHintOverlaySubsystem.h"
#include "FrontRoomsPhoneLcdOptics.h"
#include "FrontRoomsPhoneRegisteredLayer.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneText.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsPhoneHand.hpp"
#include "HAL/IConsoleManager.h"

#include "Camera/CameraComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "UObject/ConstructorHelpers.h"

namespace PhoneHints = frontrooms::migration::phone_hints;

namespace
{
    constexpr double DotHeight = 192.0;
    constexpr double DotWidth = 144.0;
    constexpr float ReadableLift = .72f;

    constexpr double HandsetHeightAboveScreen = 0.43036;
    constexpr double AuthoredHandViewDistanceMetres = .28;
    constexpr double AuthoredShellAboveGlass = .25893;

    frontrooms::migration::phoneMotion::GlassMetrics ReadPhoneGlass(int32 Width, int32 Height, int32 Percent, bool bCjk)
    {
        return frontrooms::migration::phoneMotion::MeasureGlass(
            FrontRoomsTouchDisplay::PhoneViewport({double(Width), double(Height)}), Percent, bCjk);
    }

    FVector2D GlassDots(const FFrontRoomsPhoneTouchGeometry& Geometry, frontrooms::migration::phoneTouch::Point Point)
    {
        const auto& Glass = Geometry.Glass;
        return FVector2D(FMath::Clamp((Point.x - Glass.left) / (Glass.right - Glass.left) * DotWidth, 0.0, DotWidth - .5),
            FMath::Clamp((Glass.top - Point.y) / (Glass.top - Glass.bottom) * DotHeight, 0.0, DotHeight - .5));
    }
    constexpr double WireRadius = 0.18;

    UStaticMesh* ImportedPhoneMesh(const TCHAR* Kit)
    {
        const FString ObjectName = FString::Printf(TEXT("%s_%s_LOD0"), Kit, Kit);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Kit, *ObjectName, *ObjectName);
        return ConstructorHelpers::FObjectFinderOptional<UStaticMesh>(*Path, LOAD_NoWarn).Get();
    }

    UMaterialInterface* ImportedPhoneSurface(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return ConstructorHelpers::FObjectFinderOptional<UMaterialInterface>(*Path, LOAD_NoWarn).Get();
    }

    void RemovePhonePart(UActorComponent* Part)
    {
        if (!Part) return;
        if (AActor* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
        Part->DestroyComponent();
    }

    UMaterialInterface* PhoneStairSurface(UMaterialInterface* Surface)
    {
        if (!Surface) return nullptr;
        // The authored LCD uses its dedicated shader on both lighting tiers.
        if (Surface->GetFName() == TEXT("M_Prop_PhoneLCD")) return Surface;
        const FString Name = Surface->GetName() + TEXT("_StairInside");
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Name, *Name);
        if (auto* StairSurface = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn)) return StairSurface;
        return Surface;
    }

    void UseStairLighting(UStaticMeshComponent& Mesh)
    {
        Mesh.SetLightingChannels(false, true, false);
        for (int32 Index = 0; Index < Mesh.GetNumMaterials(); ++Index)
            if (auto* Surface = Mesh.GetMaterial(Index))
                Mesh.SetMaterial(Index, PhoneStairSurface(Surface));
    }

    void OverrideSlot(UStaticMeshComponent& Mesh, FName SlotName, UMaterialInterface* Surface, bool bStairLighting)
    {
        const UStaticMesh* Asset = Mesh.GetStaticMesh();
        if (!Asset) return;
        const FName ImportedName(*FString::Printf(TEXT("M_%s"), *SlotName.ToString()));
        const TArray<FStaticMaterial>& Slots = Asset->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
            if (Slots[Index].MaterialSlotName == SlotName ||
                (Slots[Index].MaterialInterface && Slots[Index].MaterialInterface->GetFName() == ImportedName))
                Mesh.SetMaterial(Index, bStairLighting ? PhoneStairSurface(Surface ? Surface : Slots[Index].MaterialInterface.Get()) : Surface);
    }

    TAutoConsoleVariable<float> PhoneCameraMotion(TEXT("FrontRooms.Phone.CameraMotion"), 1.0f,
        TEXT("Camera motion share for the held phone (0 to 1)."), ECVF_Default);

    frontrooms::migration::phoneHand::Vector ToAuthoredAxes(FVector V)
    {
        return {static_cast<float>(V.Y), static_cast<float>(V.Z), static_cast<float>(V.X)};
    }

    FQuat ToUnrealHandTurn(frontrooms::migration::phoneHand::Vector Euler)
    {
        return FQuat(FVector::UpVector, FMath::DegreesToRadians(Euler.y)) *
            FQuat(FVector::RightVector, FMath::DegreesToRadians(Euler.x)) *
            FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Euler.z));
    }

    float WarningLevel(float Time, int32 Frames, bool bSteady)
    {
        if (!bSteady) return Time < 1.0f / 30.0f || Frames > 0 ? 0.35f : 1.0f;
        if (Time < 0.3f) return FMath::Lerp(1.0f, 0.6f, FMath::SmoothStep(0.0f, 0.3f, Time));
        if (Time < 0.9f) return 0.6f;
        return FMath::Lerp(0.6f, 1.0f, FMath::SmoothStep(0.9f, 1.2f, Time));
    }

    int32 PhoneDate()
    {
        const FDateTime Today = FDateTime::Now();
        return Today.GetMonth() * 100 + Today.GetDay();
    }

    void PresentLcd(UWidgetComponent* Screen, const FFrontRoomsPhoneLcdFrame& Frame,
        const FFrontRoomsPhoneRecords* Records = nullptr)
    {
        if (!Screen) return;
        if (auto* Widget = Cast<UFrontRoomsPhoneLcdWidget>(Screen->GetUserWidgetObject()))
            if (Widget->Present(Frame, Records)) Screen->RequestRedraw();
    }

    FVector Catmull(FVector A, FVector B, FVector C, FVector D, double T)
    {
        const double T2 = T * T;
        return 0.5 * (2.0 * B + (-A + C) * T + (2.0 * A - 5.0 * B + 4.0 * C - D) * T2 +
            (-A + 3.0 * B - 3.0 * C + D) * (T2 * T));
    }

    FVector CatmullCentripetal(FVector A, FVector B, FVector C, FVector D, double T)
    {
        const auto Knot = [](double Start, FVector From, FVector To)
        {
            return Start + FMath::Max(FMath::Sqrt(FVector::Distance(From, To)), 0.01);
        };
        const double T1 = Knot(0.0, A, B);
        const double T2 = Knot(T1, B, C);
        const double T3 = Knot(T2, C, D);
        const double Sample = FMath::Lerp(T1, T2, T);
        const auto At = [Sample](FVector From, FVector To, double Start, double End)
        {
            return FMath::Lerp(From, To, (Sample - Start) / (End - Start));
        };
        const FVector L = At(A, B, 0.0, T1);
        const FVector M = At(B, C, T1, T2);
        const FVector R = At(C, D, T2, T3);
        return At(At(L, M, 0.0, T2), At(M, R, T1, T3), T1, T2);
    }

    TArray<FVector> LeadRoute(FVector Start, FVector End, FVector Exit, FVector Forward, FVector Right, double FloorZ)
    {
        // FrontRoomsPhoneCharger.BuildLead, centimetres. The floor never cuts through the lead.
        const double Floor = FloorZ + WireRadius;
        FVector Behind = End - Forward * 6.0;
        Behind.Z = Floor;
        TArray<FVector> Control;
        Control.Add(Start);
        const bool bUpright = Exit.Z < -0.7;
        if (bUpright)
        {
            const FVector WallFoot = FVector(Start.X, Start.Y, Floor) + Forward * 3.5;
            Control.Add(Start - FVector::UpVector * 5.0 + Forward * 0.4);
            Control.Add(FMath::Lerp(Start, WallFoot, 0.55) + Forward * 1.2);
            Control.Add(WallFoot + FVector::UpVector * 1.2);
            Control.Add(WallFoot + Forward * 3.0 + Right * 2.0);
            Control.Add(FMath::Lerp(WallFoot, Behind, 0.5) + Forward * 2.0);
        }
        else
        {
            const bool bUp = Exit.Z > 0.3;
            const FVector Relief = Start + Exit * 1.5;
            const FVector Down = -FVector::UpVector;
            const FVector Bend = FVector::VectorPlaneProject(bUp ? Forward : Down, Exit)
                .GetSafeNormal(UE_SMALL_NUMBER, FVector::VectorPlaneProject(Right, Exit).GetSafeNormal());
            const double Turn = bUp ? UE_DOUBLE_PI : FMath::Acos(FMath::Clamp(FVector::DotProduct(Exit, Down), -1.0, 1.0));
            const int32 Steps = FMath::Max(2, FMath::CeilToInt(Turn / FMath::DegreesToRadians(30.0)));
            const FVector Centre = Relief + Bend * 1.8;
            Control.Add(Relief);
            for (int32 Step = 1; Step <= Steps; ++Step)
            {
                const double Angle = Turn * Step / Steps;
                Control.Add(Centre - Bend * (1.8 * FMath::Cos(Angle)) + Exit * (1.8 * FMath::Sin(Angle)));
            }
            const FVector BendEnd = Control.Last();
            const FVector Foot = FVector(BendEnd.X, BendEnd.Y, Floor) + Forward;
            const FVector Drop = BendEnd + Down * 3.0;
            if (Drop.Z > Foot.Z + 5.0)
            {
                Control.Add(Drop);
                Control.Add(FMath::Lerp(Drop, Foot, 0.5) + Forward * 0.4);
            }
            const double Lift = FMath::Min(1.2, (BendEnd.Z - Floor) * 0.5);
            if (Lift > 0.2) Control.Add(Foot + FVector::UpVector * Lift);
            Control.Add(Foot + Forward * 3.0 + Right * 2.0);
            Control.Add(FMath::Lerp(Foot, Behind, 0.5) + Forward * 2.0);
        }
        Control.Add(Behind);
        Control.Add(End);

        TArray<FVector> Path;
        for (int32 Index = 0; Index + 1 < Control.Num(); ++Index)
        {
            const FVector B = Control[Index];
            const FVector C = Control[Index + 1];
            const FVector A = Index > 0 ? Control[Index - 1] : (bUpright ? B : B * 2.0 - C);
            const FVector D = Control.IsValidIndex(Index + 2) ? Control[Index + 2] : (bUpright ? C : C * 2.0 - B);
            for (int32 Sample = 0; Sample < 6; ++Sample)
            {
                const double T = Sample / 6.0;
                FVector Point = bUpright ? Catmull(A, B, C, D, T) : CatmullCentripetal(A, B, C, D, T);
                if (!Path.IsEmpty()) Point.Z = FMath::Max(Point.Z, Floor);
                Path.Add(Point);
            }
        }
        Path.Add(End);
        return Path;
    }
}

struct FFrontRoomsPhoneHandMotion
{
    frontrooms::migration::phoneHand::Sway Sway;
    frontrooms::migration::phoneHand::Backlight Light;
    FrontRoomsPhoneHeldLcd::FState Optics;
    FrontRoomsPhoneRegisteredLayer::FState RegisteredLayer;
    uint64 LastFrame = MAX_uint64;
    float RegisteredWeight = 1.f;
};

UFrontRoomsPhoneVisualsComponent::UFrontRoomsPhoneVisualsComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    static UStaticMesh* const AuthoredHandset = ImportedPhoneMesh(TEXT("Kit_Phone_Handset"));
    static UStaticMesh* const AuthoredCradle = ImportedPhoneMesh(TEXT("Kit_PhoneCradle"));
    static UStaticMesh* const AuthoredTransformer = ImportedPhoneMesh(TEXT("Kit_PhoneTransformer"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static UMaterialInterface* const AuthoredLead = ImportedPhoneSurface(TEXT("Prop_PlasticBlack"));
    static UMaterialInterface* const AuthoredRed = ImportedPhoneSurface(TEXT("Prop_LEDRed"));
    static UMaterialInterface* const AuthoredGreen = ImportedPhoneSurface(TEXT("Prop_LEDGreen"));
    HandsetMesh = AuthoredHandset;
    CradleMesh = AuthoredCradle;
    TransformerMesh = AuthoredTransformer;
    LeadCrossSection = Cylinder.Object;
    LeadMaterial = AuthoredLead;
    RedLamp = AuthoredRed;
    GreenLamp = AuthoredGreen;
}

bool UFrontRoomsPhoneVisualsComponent::HasAuthoredAssets() const
{
    return HandsetMesh && HandsetMesh->FindSocket(TEXT("lcd")) && HandsetMesh->FindSocket(TEXT("lcd_active_tr")) &&
        CradleMesh && CradleMesh->FindSocket(TEXT("seat")) && CradleMesh->FindSocket(TEXT("seat_up")) &&
        CradleMesh->FindSocket(TEXT("seat_front")) && CradleMesh->FindSocket(TEXT("cord_in")) &&
        TransformerMesh && TransformerMesh->FindSocket(TEXT("cord_out")) && LeadMaterial && RedLamp && GreenLamp;
}

bool UFrontRoomsPhoneVisualsComponent::IsShowingHeld() const
{
    return HeldBody && HeldBody->IsVisible();
}

bool UFrontRoomsPhoneVisualsComponent::IsShowingDock() const
{
    return DockBody && DockCradle && DockTransformer;
}

UStaticMeshComponent* UFrontRoomsPhoneVisualsComponent::MakeMesh(UStaticMesh* Mesh, USceneComponent* Parent, bool bFirstPerson) const
{
    AActor* Owner = GetOwner();
    if (!Owner || !Mesh) return nullptr;
    auto* Part = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
    Part->SetStaticMesh(Mesh);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCastShadow(!bFirstPerson);
    if (Parent) Part->SetupAttachment(Parent);
    if (bFirstPerson)
    {
        Part->SetOnlyOwnerSee(true);
        Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    }
    Owner->AddInstanceComponent(Part);
    Part->RegisterComponent();
    return Part;
}

UWidgetComponent* UFrontRoomsPhoneVisualsComponent::MakeScreen(UStaticMeshComponent* Body, APlayerController* Player, bool bFirstPerson) const
{
    if (!Body || !Player || !FApp::CanEverRender()) return nullptr;
    const UStaticMesh* Asset = Body->GetStaticMesh();
    const UStaticMeshSocket* Centre = Asset ? Asset->FindSocket(TEXT("lcd")) : nullptr;
    const UStaticMeshSocket* Active = Asset ? Asset->FindSocket(TEXT("lcd_active_tr")) : nullptr;
    if (!Centre || !Active) return nullptr;
    const UStaticMeshSocket* Window = Asset->FindSocket(TEXT("lcd_window_tr"));
    FTransform Panel;
    FVector Face = Centre->RelativeLocation;
    // The source LCD lies in a recess. The widget covers only its active rectangle
    // and comes just past the imported glass, independently of that asset's blend mode.
    Face.X = FMath::Max(Face.X + 0.01, Window ? Window->RelativeLocation.X + 0.01 : Face.X);
    Panel.SetLocation(Face);
    Panel.SetScale3D(FVector(1.0, 2.0 * FMath::Abs(Active->RelativeLocation.Y - Face.Y) / DotWidth,
        2.0 * FMath::Abs(Active->RelativeLocation.Z - Face.Z) / DotHeight));

    AActor* Owner = GetOwner();
    auto* Screen = NewObject<UWidgetComponent>(Owner, NAME_None, RF_Transient);
    Screen->SetupAttachment(Body);
    Screen->SetRelativeTransform(Panel);
    Screen->SetWidgetSpace(EWidgetSpace::World);
    Screen->SetDrawSize(FVector2D(DotWidth, DotHeight));
    Screen->SetPivot(FVector2D(0.5, 0.5));
    Screen->SetBlendMode(EWidgetBlendMode::Opaque);
    Screen->SetTwoSided(false);
    Screen->SetManuallyRedraw(true);
    Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Screen->SetCanEverAffectNavigation(false);
    Screen->SetCastShadow(false);
    Screen->SetOwnerPlayer(Player->GetLocalPlayer());
    if (bFirstPerson)
    {
        Screen->SetOnlyOwnerSee(true);
        Screen->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    }
    Owner->AddInstanceComponent(Screen);
    Screen->RegisterComponent();
    Screen->SetWidget(CreateWidget<UFrontRoomsPhoneLcdWidget>(Player, UFrontRoomsPhoneLcdWidget::StaticClass()));
    return Screen;
}

PhoneHints::Frame UFrontRoomsPhoneVisualsComponent::GetPhoneHintFrame(PhoneHints::Device Device) const
{
    using PhoneHints::Bit;
    using PhoneHints::Hint;
    using PhoneHints::Sheet;
    PhoneHints::Frame Result;
    Result.device = Device;
    Result.bound = PhoneHints::DesktopBound(Device);
#if PLATFORM_IOS
    if (Device == PhoneHints::Device::Keyboard) Result.bound &= PhoneHints::IOSKeyboardBits;
#endif
    const auto* Phone = SourcePhone.Get();
    if (!Phone || Device == PhoneHints::Device::None) return Result;
    Result.raised = Phone->IsRaised() && Phone->GetRaiseProgress() >= 1.f;
    const auto& Records = Phone->GetRecords();

    if (IsReaderOpen())
    {
        Result.sheet = Sheet::Reader;
        Result.available = Bit(Hint::Back);
        const auto* Document = Records.FindDocument(ReaderId);
        if (Document && UFrontRoomsPhoneLcdWidget::ReaderLastLine(
            *Document, HasPhoneWarning(), nullptr, ScreenLayout.Type, ScreenLanguage) > 0)
            Result.available |= Bit(Hint::Page);
        return Result;
    }

    Result.available = Bit(Hint::Screens);
    if (Phone->OffersPutAwayHint()) Result.available |= Bit(Hint::Phone);
    if (CurrentPage == EFrontRoomsPhonePage::Map)
    {
        Result.available |= Bit(Hint::Stamp);
        if (Device == PhoneHints::Device::Keyboard) Result.available |= Bit(Hint::Pointer);
        if (WasHintMapDrawn()) Result.available |= Bit(Hint::Zoom);
        if (Records.HasOtherShownFloor(LiveFloor)) Result.available |= Bit(Hint::Floor);
        const auto* Floor = Records.Floor(MapFloor());
        if (ArmedStamp != INDEX_NONE && MapFloor() == LiveFloor && Floor && Floor->CurrentRoom.IsSet())
            Result.available |= Bit(Hint::Place);
        return Result;
    }

    Result.sheet = CurrentPage == EFrontRoomsPhonePage::Notes ? Sheet::Notes : Sheet::Documents;
    if (const auto* Lcd = HeldLcd ? Cast<UFrontRoomsPhoneLcdWidget>(HeldLcd->GetUserWidgetObject()) : nullptr;
        Lcd && LastRaisedLcd && LastRaisedLcd->Page == CurrentPage && LastRaisedLcd->ReaderId.IsEmpty())
    {
        if (Lcd->CanOpenListItem()) Result.available |= Bit(Hint::Open);
        if (Lcd->HasListOverflow()) Result.available |= Bit(Hint::List);
    }
    return Result;
}

void UFrontRoomsPhoneVisualsComponent::NotifyPhoneHintUsed(PhoneHints::Device Device, PhoneHints::Hint Hint)
{
    if (Device != PhoneHints::Device::None) OnPhoneHintUsed.Broadcast(Device, Hint);
}

bool UFrontRoomsPhoneVisualsComponent::WasHintMapDrawn() const
{
    if (!LastRaisedLcd || LastRaisedLcd->Page != EFrontRoomsPhonePage::Map ||
        !LastRaisedLcd->ReaderId.IsEmpty() || LastRaisedLcd->bDead || LastRaisedLcd->bBlank) return false;
    const auto* Phone = SourcePhone.Get();
    const auto* Floor = Phone ? Phone->GetRecords().Floor(LastRaisedLcd->Floor) : nullptr;
    return Floor && !Floor->Cells.IsEmpty();
}

void UFrontRoomsPhoneVisualsComponent::SetPage(EFrontRoomsPhonePage Page, PhoneHints::Device Device)
{
    if (!IsReaderOpen() && Page != CurrentPage)
    {
        CurrentPage = Page;
        if (Page != EFrontRoomsPhonePage::Map) ArmedStamp = INDEX_NONE;
        ReaderRefusedUntil = 0.0;
        if (auto* Phone = SourcePhone.Get()) Phone->OnScreenChanged.Broadcast();
        NotifyPhoneHintUsed(Device, PhoneHints::Hint::Screens);
    }
}

int32 UFrontRoomsPhoneVisualsComponent::FRoomLook::Step(bool bDark, bool bSeen, bool bCrossfade, float Delta)
{
    SinceSwap += Delta;
    const float Desired = bDark ? 1.0f : 0.0f;
    if (!bSeen)
    {
        Mix = Desired;
        Target = Desired;
    }
    else if (Target != Desired && SinceSwap >= 1.0f)
    {
        Target = Desired;
        SinceSwap = 0.0f;
    }
    Mix = bCrossfade ? FMath::FInterpConstantTo(Mix, Target, Delta, 1.0f / 0.4f) : Target;
    return FMath::RoundToInt(255.0f * Mix);
}

bool UFrontRoomsPhoneVisualsComponent::CanUseRecords() const
{
    const UFrontRoomsPlayerPhoneComponent* Phone = SourcePhone.Get();
    return Phone && Phone->IsActive() && Phone->IsRaised() && !Phone->IsDead() && !Phone->IsDocked();
}

bool UFrontRoomsPhoneVisualsComponent::CanUsePhysicalRecords() const
{
    const UFrontRoomsPlayerPhoneComponent* Phone = SourcePhone.Get();
    const APlayerController* Player = InputLayoutPlayer.Get();
    if (!CanUseRecords() || !Phone->IsLiveForPhone() || Phone->GetRaiseProgress() < ReadableLift ||
        !Player || !Player->IsLocalController()) return false;
    const UWorld* World = Player->GetWorld();
    if (!World) return false;
    const auto* Campaign = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
    if (Campaign && Campaign->IsCampaignPaused()) return false;

    int32 Width = 0, Height = 0;
    Player->GetViewportSize(Width, Height);
    return Width > 0 && Height > 0 && InputLayoutViewport == FIntPoint(Width, Height);
}

bool UFrontRoomsPhoneVisualsComponent::HandleRecordUse(bool bMayOpenReader, PhoneHints::Device Device)
{
    if (!CanUseRecords()) return false;
    if (HandleRecordBack(Device == PhoneHints::Device::Keyboard ? Device : PhoneHints::Device::None)) return true;
    if (CurrentPage == EFrontRoomsPhonePage::Map)
    {
        if (ArmedStamp == INDEX_NONE) return false;
        UFrontRoomsPlayerPhoneComponent& Phone = *SourcePhone.Get();
        const FFrontRoomsPhoneFloorRecord* Floor = Phone.GetRecords().Floor(MapFloor());
        const bool bPlaced = MapFloor() == LiveFloor && Floor && Floor->CurrentRoom.IsSet() &&
            Phone.ToggleMapStamp(LiveFloor, *Floor->CurrentRoom, static_cast<EFrontRoomsPhoneMapStamp>(ArmedStamp));
        ArmedStamp = INDEX_NONE;
        if (bPlaced) NotifyPhoneHintUsed(Device, PhoneHints::Hint::Place);
        return true;
    }
    const bool bNotes = CurrentPage == EFrontRoomsPhonePage::Notes;
    UFrontRoomsPlayerPhoneComponent& Phone = *SourcePhone.Get();
    const TArray<const FFrontRoomsPhoneDocument*> Items = Phone.GetRecords().List(bNotes);
    if (Items.IsEmpty()) return false;
    const int32 Selected = bNotes ? SelectedNotes : SelectedDocuments;
    const FFrontRoomsPhoneDocument& Document = *Items[FMath::Clamp(Selected, 0, Items.Num() - 1)];
    if (Document.bPlan)
    {
        Phone.OpenDocument(Document.Id);
        ShowMapFloor(Document.Floor);
        NotifyPhoneHintUsed(Device, PhoneHints::Hint::Open);
        return true;
    }
    if (!bMayOpenReader)
    {
        ReaderRefusedUntil = FPlatformTime::Seconds() + 1.5;
        NotifyPhoneHintUsed(Device, PhoneHints::Hint::Open);
        return true;
    }

    ReaderId = Document.Id;
    ReaderLine = 0;
    ReaderRefusedUntil = 0.0;
    Phone.OpenDocument(ReaderId);
    Phone.OnReaderChanged.Broadcast(true);
    NotifyPhoneHintUsed(Device, PhoneHints::Hint::Open);
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::HandleRecordBack(PhoneHints::Device Device)
{
    if (!IsReaderOpen()) return false;
    ReaderId.Reset();
    ReaderLine = 0;
    if (auto* Phone = SourcePhone.Get()) Phone->OnReaderChanged.Broadcast(false);
    NotifyPhoneHintUsed(Device, PhoneHints::Hint::Back);
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::MoveReader(int32 Direction, bool bPage, PhoneHints::Device Device)
{
    const UFrontRoomsPlayerPhoneComponent& Phone = *SourcePhone.Get();
    if (const auto* Document = Phone.GetRecords().FindDocument(ReaderId))
    {
        int32 VisibleLines = 0;
        const bool bWarning = Phone.IsLowBatteryShown() || Phone.GetCharge01() * Phone.FullSeconds <= 5.0f;
        const int32 LastLine = UFrontRoomsPhoneLcdWidget::ReaderLastLine(*Document, bWarning, &VisibleLines, ScreenLayout.Type, ScreenLanguage);
        const int32 Delta = Direction * (bPage ? FMath::Max(1, VisibleLines - 1) : 3);
        const int32 Previous = ReaderLine;
        ReaderLine = FMath::Clamp(ReaderLine + Delta, 0, LastLine);
        if (ReaderLine != Previous) NotifyPhoneHintUsed(Device, PhoneHints::Hint::Page);
    }
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::HandleRecordStep(int32 Direction, PhoneHints::Device Device)
{
    if (!CanUseRecords() || Direction == 0) return false;
    Direction = FMath::Clamp(Direction, -1, 1);
    if (IsReaderOpen()) return MoveReader(Direction, false, Device);
    if (CurrentPage == EFrontRoomsPhonePage::Map)
    {
        const int32 Previous = MapZoom;
        // A dragged map goes on from where it stood, which in a wide view is nearer the middle than it was dragged to.
        if (const auto View = MapPan ? MapOnGlass() : std::nullopt) MapPan = FVector2D(View->centre.x, View->centre.y);
        MapZoom = FMath::Clamp(MapZoom + Direction, 0, 2);
        if (Device != PhoneHints::Device::None && Previous != MapZoom && WasHintMapDrawn())
            NotifyPhoneHintUsed(Device, PhoneHints::Hint::Zoom);
        return true;
    }

    const bool bNotes = CurrentPage == EFrontRoomsPhonePage::Notes;
    int32& Selected = bNotes ? SelectedNotes : SelectedDocuments;
    const int32 Count = SourcePhone->GetRecords().List(bNotes).Num();
    const int32 Previous = Selected;
    Selected = FMath::Clamp(Selected + Direction, 0, FMath::Max(Count - 1, 0));
    ReaderRefusedUntil = 0.0;
    if (Selected != Previous) NotifyPhoneHintUsed(Device, PhoneHints::Hint::List);
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::TickRecordPad(bool bUp, bool bDown, double Now)
{
    const int32 Direction = bUp ? 1 : bDown ? -1 : 0;
    if (!Direction || !CanUseRecords() || !SourcePhone->ShouldSlowWorldInput()
        || SourcePhone->GetRaiseProgress() < ReadableLift)
    {
        PadDirection = 0;
        return false;
    }

    const bool bFirstStep = Direction != PadDirection;
    if (!bFirstStep && Now < PadRepeatAt) return false;
    PadDirection = Direction;
    PadRepeatAt = Now + (bFirstStep ? .35 : .12);
    // Up zooms in on the map and goes toward the first item or line on other pages.
    return HandleRecordStep(CurrentPage == EFrontRoomsPhonePage::Map && !IsReaderOpen() ? Direction : -Direction,
        PhoneHints::Device::Pad);
}

bool UFrontRoomsPhoneVisualsComponent::HandleRecordPageStep(int32 Direction, PhoneHints::Device Device)
{
    if (!CanUseRecords() || Direction == 0) return false;
    if (IsReaderOpen()) return MoveReader(FMath::Clamp(Direction, -1, 1), true, Device);
    return HandleRecordFloorStep(Direction);
}

bool UFrontRoomsPhoneVisualsComponent::HandleRecordFloorStep(int32 Direction, PhoneHints::Device Device)
{
    if (!CanUseRecords() || IsReaderOpen() || CurrentPage != EFrontRoomsPhonePage::Map || Direction == 0) return false;
    const int32 Floor = ViewedFloor > 0 ? ViewedFloor : LiveFloor;
    const int32 NextFloor = SourcePhone->GetRecords().StepFloor(Floor, Direction, LiveFloor);
    if (NextFloor != Floor)
    {
        ShowMapFloor(NextFloor);
        NotifyPhoneHintUsed(Device, PhoneHints::Hint::Floor);
    }
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::HandleRecordWheel(int32 Notches, PhoneHints::Device Device)
{
    if (!CanUseRecords() || Notches == 0) return false;
    if (IsReaderOpen()) return MoveReader(FMath::Clamp(-Notches, -2, 2), false);
    return HandleRecordStep(CurrentPage == EFrontRoomsPhonePage::Map ? Notches : -Notches, Device);
}

bool UFrontRoomsPhoneVisualsComponent::HandleMapStampCycle(PhoneHints::Device Device)
{
    if (!CanUseRecords() || IsReaderOpen() || CurrentPage != EFrontRoomsPhonePage::Map) return false;
    ArmedStamp = ArmedStamp >= static_cast<int32>(EFrontRoomsPhoneMapStamp::Question) ? INDEX_NONE : ArmedStamp + 1;
    NotifyPhoneHintUsed(Device, PhoneHints::Hint::Stamp);
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::HandleMapStampCancel()
{
    if (ArmedStamp == INDEX_NONE) return false;
    ArmedStamp = INDEX_NONE;
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::CyclePage(PhoneHints::Device Device)
{
    if (!CanUseRecords() || IsReaderOpen()) return false;
    SetPage(static_cast<EFrontRoomsPhonePage>((static_cast<int32>(CurrentPage) + 1) % 3), Device);
    return true;
}

void UFrontRoomsPhoneVisualsComponent::FollowCurrentMap()
{
    MapPan.Reset();
}

void UFrontRoomsPhoneVisualsComponent::ShowMapFloor(int32 Floor)
{
    HandleRecordBack();
    ViewedFloor = Floor == LiveFloor ? 0 : Floor;
    FollowCurrentMap();
    ArmedStamp = INDEX_NONE;
    SetPage(EFrontRoomsPhonePage::Map);
}

bool UFrontRoomsPhoneVisualsComponent::HasPhoneWarning() const
{
    const UFrontRoomsPlayerPhoneComponent* Phone = SourcePhone.Get();
    return Phone && (Phone->IsLowBatteryShown() || Phone->GetCharge01() * Phone->FullSeconds <= 5.0f);
}

FFrontRoomsPhoneLcdFrame UFrontRoomsPhoneVisualsComponent::MapFrame() const
{
    auto Frame = LastRaisedLcd.Get({});
    Frame.Floor = MapFloor();
    Frame.bShowCurrent = Frame.Floor == LiveFloor;
    Frame.MapZoom = MapZoom;
    Frame.MapPan = MapPan;
    Frame.TypeScale = ScreenLayout.Type;
    Frame.Language = ScreenLanguage;
    Frame.bLow = HasPhoneWarning();
    return Frame;
}

std::optional<frontrooms::migration::phone_map::View> UFrontRoomsPhoneVisualsComponent::MapOnGlass() const
{
    const UFrontRoomsPlayerPhoneComponent* Phone = SourcePhone.Get();
    return Phone ? FrontRoomsPhoneHeldLcd::StandMap(MapFrame(), Phone->GetRecords()) : std::nullopt;
}

int32 UFrontRoomsPhoneVisualsComponent::StepMapLegend(APlayerController* Player, bool bShowHeld)
{
    const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
    auto* Hints = Local ? Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>() : nullptr;
    if (!Hints) return INDEX_NONE;
    const UFrontRoomsPlayerPhoneComponent* Phone = SourcePhone.Get();
    const bool bMapUp = bShowHeld && Phone && Phone->IsActive() && Phone->IsRaised() && Phone->IsLiveForPhone() && !Phone->IsDocked() &&
        !Phone->IsDead() && CurrentPage == EFrontRoomsPhonePage::Map && !IsReaderOpen();
    const float Delta = LegendFrame == GFrameCounter ? 0.f : static_cast<float>(FApp::GetDeltaTime());
    LegendFrame = GFrameCounter;
    return Hints->StepMapLegend(bMapUp, bLegendDrawn, Delta, ScreenLayout.Type);
}

bool UFrontRoomsPhoneVisualsComponent::BeginPhonePointer()
{
    if (!CanUsePhysicalRecords()) return false;
    if (bPointerActive && !bScreenTouch) return true;
    CancelPhoneScreenTouch();
    Pointer = FVector2D(72.0, 86.4);
    PointerAt = FPlatformTime::Seconds();
    PointerTravel = 0.0;
    bPointerActive = true;
    bPointerHintUsed = false;
    return true;
}

void UFrontRoomsPhoneVisualsComponent::MarkPointerHintUsed()
{
    if (bPointerHintUsed || !bPointerActive || bScreenTouch) return;
    bPointerHintUsed = true;
    NotifyPhoneHintUsed(PhoneHints::Device::Keyboard, PhoneHints::Hint::Pointer);
}

void UFrontRoomsPhoneVisualsComponent::ClearPhonePointer()
{
    bScreenTouch = false;
    bPointerActive = false;
    bPointerDragging = false;
    PointerPressed = {};
}

bool UFrontRoomsPhoneVisualsComponent::EndPhonePointer()
{
    if (!bPointerActive || bScreenTouch) return false;
    const bool bReady = CanUsePhysicalRecords();
    const bool bQuick = bReady && PointerTravel < 6.0 && FPlatformTime::Seconds() - PointerAt < 0.25;
    if (bReady && !bQuick) MarkPointerHintUsed();
    ClearPhonePointer();
    if (bQuick && !HandleRecordBack()) HandleMapStampCancel();
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::MovePhonePointer(FVector2D MouseDelta)
{
    if (!bPointerActive || bScreenTouch) return false;
    if (!CanUsePhysicalRecords())
    {
        ClearPhonePointer();
        return false;
    }
    MouseDelta *= PointerSpeed;
    PointerTravel += MouseDelta.Size();
    MovePhonePointerTo(FVector2D(FMath::Clamp(Pointer.X + MouseDelta.X / DotPixels, 0.0, 143.0),
        FMath::Clamp(Pointer.Y - MouseDelta.Y / DotPixels, 14.0, 191.0)));
    if (PointerTravel >= 6.0) MarkPointerHintUsed();
    return true;
}

void UFrontRoomsPhoneVisualsComponent::MovePhonePointerTo(FVector2D Position)
{
    const FVector2D Previous = Pointer;
    Pointer = Position;
    if (PointerPressed.Target == EPointerTarget::None) return;

    const double Slop = FMath::Max(8.0, 0.55 * 9.0 * DotPixels);
    if (!bPointerDragging && FVector2D::Distance(Pointer, PointerStart) * DotPixels > Slop) bPointerDragging = true;
    if (!bPointerDragging) return;
    if (PointerPressed.Target == EPointerTarget::Map)
    {
        if (const auto View = MapOnGlass())
        {
            const FVector2D Delta = Pointer - Previous;
            MapPan = FVector2D(View->centre.x, View->centre.y) + FVector2D(-Delta.X, Delta.Y) / View->cell;
        }
    }
    else if (PointerPressed.Target == EPointerTarget::Reader)
    {
        const auto* Document = SourcePhone->GetRecords().FindDocument(ReaderId);
        if (Document)
        {
            const int32 Last = UFrontRoomsPhoneLcdWidget::ReaderLastLine(*Document, HasPhoneWarning(), nullptr, ScreenLayout.Type, ScreenLanguage);
            const double Lines = (Pointer.Y - PointerStart.Y) / ScreenLayout.LinePitch();
            ReaderLine = FMath::Clamp(PointerStartLine - FMath::RoundToInt(Lines), 0, Last);
        }
    }
}

UFrontRoomsPhoneVisualsComponent::FPointerHit UFrontRoomsPhoneVisualsComponent::HitPhonePointer(FVector2D Position) const
{
    const FIntPoint Dot(FMath::FloorToInt(Position.X), FMath::FloorToInt(Position.Y));
    if (Dot.Y >= ScreenLayout.SoftKeyY())
    {
        if (IsReaderOpen()) return {EPointerTarget::Back};
        const int32 Page = UFrontRoomsPhoneLcdWidget::PageKeyAt(Dot.X, ScreenLayout.Type, ScreenLanguage);
        return Page == INDEX_NONE ? FPointerHit{} : FPointerHit{EPointerTarget::Page, Page};
    }
    if (IsReaderOpen()) return { EPointerTarget::Reader };
    if (CurrentPage != EFrontRoomsPhonePage::Map)
    {
        if (HeldLcd)
        {
            if (const auto* Widget = Cast<UFrontRoomsPhoneLcdWidget>(HeldLcd->GetUserWidgetObject()))
            {
                const int32 Row = Widget->DocumentRowAt(Dot);
                if (Row != INDEX_NONE) return { EPointerTarget::List, Row };
            }
        }
        return {};
    }

    const int32 Top = 14 + ScreenLayout.LinePitch() * (HasPhoneWarning() ? 2 : 1);
    if (Dot.Y < Top)
    {
        const FString Level = FrontRoomsPhoneText::FloorLabel(MapFloor(), ScreenLanguage);
        const int32 Width = frontrooms::migration::phone_map::Width;
        const int32 Type = ScreenLayout.Type;
        int32 InkWidth = UFrontRoomsPhoneLcdWidget::TextDots(Level, Type, ScreenLanguage);
        if (InkWidth > Width - 2 * (4 + 6 * Type))
        {
            const FString Short = MapFloor() <= 1 ? FString(TEXT("0")) : FString::Printf(TEXT("B%d"), MapFloor() - 1);
            InkWidth = UFrontRoomsPhoneLcdWidget::TextDots(Short, Type, ScreenLanguage);
        }
        const int32 LabelX = (Width - InkWidth) / 2;
        const int32 Left = FMath::Max(FMath::Min(20, LabelX), 4 + 4 * Type);
        const int32 Right = FMath::Min(FMath::Max(Width - 20, LabelX + InkWidth), Width - 4 - 4 * Type);
        if (Dot.X < Left) return { EPointerTarget::FloorDown };
        if (Dot.X >= Right) return { EPointerTarget::FloorUp };
        return { EPointerTarget::Follow };
    }
    if (Dot.Y >= ScreenLayout.PaletteHitY())
    {
        const int32 Key = ScreenLayout.PaletteIndex(Dot.X);
        if (Key != INDEX_NONE)
            return Key < 4 ? FPointerHit{EPointerTarget::Palette, Key} : FPointerHit{EPointerTarget::Zoom, Key == 4 ? -1 : 1};
    }
    if (const auto View = MapOnGlass(); View && View->area.Contains(Dot.X, Dot.Y)) return { EPointerTarget::Map };
    return {};
}

TOptional<FFrontRoomsPhoneTouchGeometry> UFrontRoomsPhoneVisualsComponent::QueryPhoneTouchGeometry(APlayerController& Player) const
{
    const auto* Centre = HandsetMesh ? HandsetMesh->FindSocket(TEXT("lcd")) : nullptr;
    const auto* Active = HandsetMesh ? HandsetMesh->FindSocket(TEXT("lcd_active_tr")) : nullptr;
    int32 Width = 0, Height = 0;
    Player.GetViewportSize(Width, Height);
    if (!Centre || !Active || Width <= 0 || Height <= 0) return {};
    const auto* Phone = SourcePhone.Get();
    // The language of now, not the one it was last drawn in: the line that names its key is placed by this glass while the phone is down.
    const auto Placement = ReadPhoneGlass(Width, Height, Phone ? Phone->GetTextPercent() : 100,
        FrontRoomsPhoneCjk::Supports(FrontRoomsPhoneText::Language())).glass;
    const double W = Placement.width, H = Placement.height;
    const double Left = Placement.left, Bottom = Placement.bottom;
    const double Dot = W / DotWidth;
    const FBox Mesh = HandsetMesh->GetBoundingBox();
    const double GlassWidth = 2.0 * FMath::Abs(Active->RelativeLocation.Y - Centre->RelativeLocation.Y);
    const double PixelsPerCm = W / FMath::Max(GlassWidth, .0001);
    const double BodyLeft = Left + W * .5 - (Mesh.Max.Y - Centre->RelativeLocation.Y) * PixelsPerCm;
    const double BodyWidth = Mesh.GetSize().Y * PixelsPerCm;
    return FFrontRoomsPhoneTouchGeometry{
        {float(Width), float(Height)},
        {float(Left), float(Bottom), float(Left + W), float(Bottom + H)},
        {float(BodyLeft), 0.f, float(BodyLeft + BodyWidth), float(FMath::CeilToDouble(Bottom + H * (1. + AuthoredShellAboveGlass)))},
        float(frontrooms::migration::phoneMotion::RightTravel(Width, BodyLeft, BodyWidth)),
        float(FMath::Max(8., .55 * 9. * Dot))};
}

frontrooms::migration::phoneTouch::Region UFrontRoomsPhoneVisualsComponent::ClassifyPhoneTouch(
    const FFrontRoomsPhoneTouchGeometry& Geometry, frontrooms::migration::phoneTouch::Point Point, float& OutCone) const
{
    using namespace frontrooms::migration::phoneTouch;
    OutCone = PushCone;
    const auto* Phone = SourcePhone.Get();
    if (!Phone || !Phone->IsRaised() || !Phone->IsLiveForPhone() || !IsShowingHeld() ||
        (Phone->UsesAsideLift() && Phone->GetLift() < 1.f)) return Region::None;
    auto Margin = Geometry.Glass;
    Margin.left -= 8.f;
    Margin.right += 8.f;
    Margin.bottom -= 8.f;
    Margin.top += 8.f;
    if (Margin.Contains(Point))
    {
        if (!Phone->IsDead())
        {
            const auto Target = HitPhonePointer(GlassDots(Geometry, Point)).Target;
            if (Target == EPointerTarget::Map) return Region::Plan;
            if (Target == EPointerTarget::Reader || Target == EPointerTarget::List) OutCone = ListCone;
        }
        return Geometry.Glass.Contains(Point) ? Region::Glass : Region::Margin;
    }
    return Geometry.Body.Contains(Point) ? Region::Plastic : Region::None;
}

bool UFrontRoomsPhoneVisualsComponent::BeginPhoneScreenTouch(const FFrontRoomsPhoneTouchGeometry& Geometry,
    frontrooms::migration::phoneTouch::Point Point)
{
    if (!CanUseRecords() || bScreenTouch) return false;
    ClearPhonePointer();
    bPointerActive = bScreenTouch = true;
    Pointer = GlassDots(Geometry, Point);
    return PressPhonePointer();
}

void UFrontRoomsPhoneVisualsComponent::MovePhoneScreenTouch(const FFrontRoomsPhoneTouchGeometry& Geometry,
    frontrooms::migration::phoneTouch::Point Point)
{
    if (bScreenTouch) MovePhonePointerTo(GlassDots(Geometry, Point));
}

void UFrontRoomsPhoneVisualsComponent::EndPhoneScreenTouch(const FFrontRoomsPhoneTouchGeometry& Geometry,
    frontrooms::migration::phoneTouch::Point Point, bool bTap)
{
    if (!bScreenTouch) return;
    if (bTap)
    {
        MovePhonePointerTo(GlassDots(Geometry, Point));
        ReleasePhonePointer(true);
    }
    ClearPhonePointer();
}

void UFrontRoomsPhoneVisualsComponent::CancelPhoneScreenTouch()
{
    if (bScreenTouch) ClearPhonePointer();
}

bool UFrontRoomsPhoneVisualsComponent::PressPhonePointer()
{
    if (!bPointerActive || !CanUseRecords()) return false;
    PointerPressed = HitPhonePointer();
    PointerStart = Pointer;
    PointerStartLine = ReaderLine;
    bPointerDragging = false;
    MarkPointerHintUsed();
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::ReleasePhonePointer(bool bMayOpenReader)
{
    if (!bPointerActive) return false;
    const FPointerHit Pressed = PointerPressed;
    const bool bInputReady = bScreenTouch ? CanUseRecords() : CanUsePhysicalRecords();
    const bool bTap = !bPointerDragging && bInputReady && Pressed == HitPhonePointer();
    PointerPressed = {};
    bPointerDragging = false;
    if (!bTap) return true;
    switch (Pressed.Target)
    {
    case EPointerTarget::Page: SetPage(static_cast<EFrontRoomsPhonePage>(Pressed.Index)); break;
    case EPointerTarget::Back: HandleRecordBack(); break;
    case EPointerTarget::FloorDown: HandleRecordFloorStep(-1); break;
    case EPointerTarget::FloorUp: HandleRecordFloorStep(1); break;
    case EPointerTarget::Follow: FollowCurrentMap(); break;
    case EPointerTarget::Palette: ArmedStamp = ArmedStamp == Pressed.Index ? INDEX_NONE : Pressed.Index; break;
    case EPointerTarget::Zoom: HandleRecordStep(Pressed.Index); break;
    case EPointerTarget::Map: TapPhoneMap(FIntPoint(FMath::FloorToInt(Pointer.X), FMath::FloorToInt(Pointer.Y))); break;
    case EPointerTarget::List:
        (CurrentPage == EFrontRoomsPhonePage::Notes ? SelectedNotes : SelectedDocuments) = Pressed.Index;
        HandleRecordUse(bMayOpenReader);
        break;
    default: break;
    }
    return true;
}

bool UFrontRoomsPhoneVisualsComponent::TapPhoneMap(FIntPoint Dot)
{
    UFrontRoomsPlayerPhoneComponent& Phone = *SourcePhone.Get();
    frontrooms::migration::phone_map::Dots Dots;
    const auto Map = FrontRoomsPhoneHeldLcd::DrawMap(MapFrame(), Phone.GetRecords(), Dots);
    if (!Map.view || !Map.view->area.Contains(Dot.X, Dot.Y)) return false;
    // A stamp's tile as it was drawn, the topmost first, and a dot round it.
    for (const auto& Tag : Map.tags)
    {
        const frontrooms::migration::CellRect Hit{Tag.box.x - 1, Tag.box.y - 1, Tag.box.w + 2, Tag.box.h + 2};
        if (Hit.Contains(Dot.X, Dot.Y) && (ArmedStamp == INDEX_NONE || ArmedStamp == Tag.stamp))
        {
            Phone.ToggleMapStamp(MapFloor(), FIntPoint(Tag.room.x, Tag.room.y), static_cast<EFrontRoomsPhoneMapStamp>(Tag.stamp));
            ArmedStamp = INDEX_NONE;
            return true;
        }
    }

    const auto At = Map.view->CellAt(Dot.X, Dot.Y);
    const FFrontRoomsPhoneMapCell* Cell = Phone.GetRecords().Floor(MapFloor())->Cells.Find(FIntPoint(At.x, At.y));
    if (!Cell || ArmedStamp == INDEX_NONE) return false;
    Phone.ToggleMapStamp(MapFloor(), Cell->Room, static_cast<EFrontRoomsPhoneMapStamp>(ArmedStamp));
    ArmedStamp = INDEX_NONE;
    return true;
}

void UFrontRoomsPhoneVisualsComponent::RefreshPhone(UFrontRoomsPlayerPhoneComponent* Phone, UCameraComponent* Camera,
    APlayerController* Player, bool bShowHeld, bool bRoomDark, int32 Floor, bool bReduceFlashing)
{
    if (SourcePhone.Get() != Phone)
    {
        if (UFrontRoomsPlayerPhoneComponent* Previous = SourcePhone.Get())
        {
            Previous->OnLowWarning.RemoveAll(this);
            Previous->SetAsideBodyReady(false);
        }
        SourcePhone = Phone;
        if (Phone) Phone->OnLowWarning.AddUObject(this, &UFrontRoomsPhoneVisualsComponent::OnLowBattery);
        CurrentPage = EFrontRoomsPhonePage::Map;
        LastRaisedLcd.Reset();
        HandleRecordBack();
        SelectedNotes = 0;
        SelectedDocuments = 0;
        ViewedFloor = 0;
        MapZoom = 1;
        PadDirection = 0;
        HeldLook = {};
        DockLook = {};
        WarningTime = 1.2f;
        WarningFrames = 0;
        bWasRaised = false;
        SeenMapRequest = 0;
        ArmedStamp = INDEX_NONE;
        MapPan.Reset();
        ClearPhonePointer();
        ReaderRefusedUntil = 0.0;
        ClearHeld();
        ClearDock();
    }
    const int32 NextLiveFloor = FMath::Max(1, Floor);
    const bool bRaisedNow = Phone && Phone->IsRaised() && !bWasRaised;
    const FFrontRoomsPhoneFloorRecord* ViewedRecord = Phone && ViewedFloor > 0 ? Phone->GetRecords().Floor(ViewedFloor) : nullptr;
    const bool bViewedFloorEmpty = ViewedFloor > 0 && ViewedFloor != NextLiveFloor && (!ViewedRecord || ViewedRecord->Cells.IsEmpty());
    // Every raise shows the player where they are: a drag, another floor and a picked stamp last until the phone goes down.
    if (LiveFloor != NextLiveFloor || bRaisedNow || bViewedFloorEmpty)
    {
        ViewedFloor = 0;
        FollowCurrentMap();
        ArmedStamp = INDEX_NONE;
    }
    LiveFloor = NextLiveFloor;
    if (!CanUseRecords())
    {
        HandleRecordBack();
        ClearPhonePointer();
    }
    if (Phone && Phone->GetMapRequestRevision() != SeenMapRequest)
    {
        SeenMapRequest = Phone->GetMapRequestRevision();
        if (Phone->GetRequestedMapFloor() > 0)
        {
            const bool bWasMap = CurrentPage == EFrontRoomsPhonePage::Map;
            ShowMapFloor(Phone->GetRequestedMapFloor());
            if (bWasMap) Phone->OnScreenChanged.Broadcast();
        }
    }
    const bool bReadPad = bShowHeld && Player && CanUsePhysicalRecords();
    if (!bReadPad && bPointerActive && !bScreenTouch) ClearPhonePointer();
    const double Now = FPlatformTime::Seconds();
    if (bReadPad && bPointerActive && !bScreenTouch && Now - PointerAt >= 0.25) MarkPointerHintUsed();
    TickRecordPad(bReadPad && Player->IsInputKeyDown(EKeys::Gamepad_DPad_Up),
        bReadPad && Player->IsInputKeyDown(EKeys::Gamepad_DPad_Down), Now);
    const int32 Legend = StepMapLegend(Player, bShowHeld);
    if (!Phone || !Phone->IsActive())
    {
        ClearHeld();
        ClearDock();
        return;
    }

    const auto Effects = FrontRoomsPhoneLcdOptics::ResolveScreenEffects(
        Phone->WantsReducedScreenEffects(), bReduceFlashing, bSteadyWarning);
    using namespace frontrooms::migration::phoneEvents;
    static_assert(static_cast<uint8>(Page::Map) == static_cast<uint8>(EFrontRoomsPhonePage::Map) &&
        static_cast<uint8>(Page::Notes) == static_cast<uint8>(EFrontRoomsPhonePage::Notes) &&
        static_cast<uint8>(Page::Documents) == static_cast<uint8>(EFrontRoomsPhonePage::Documents));
    const UWorld* World = GetWorld();
    const auto Events = Phone->TickPhoneEvents(FPlatformTime::Seconds(), static_cast<Page>(CurrentPage),
        bShowHeld && World && !World->IsPaused());
    if (Events.resetNotesSelection) SelectedNotes = 0;

    if (Phone->IsDocked()) UpdateDock(*Phone, Player, Phone->IsScreenDark(true, bRoomDark), Effects);
    else ClearDock();
    if (Camera && Player)
        UpdateHeld(*Phone, *Camera, *Player, bShowHeld, Phone->IsScreenDark(false, bRoomDark), Floor, Legend, Effects, Events);
    else
    {
        Phone->SetAsideBodyReady(false);
        InputLayoutPlayer.Reset();
        if (HeldBody) HeldBody->SetVisibility(false, true);
    }
}

void UFrontRoomsPhoneVisualsComponent::UpdateHeld(UFrontRoomsPlayerPhoneComponent& Phone, UCameraComponent& Camera,
    APlayerController& Player, bool bVisible, bool bDark, int32 Floor, int32 Legend, const FrontRoomsPhoneLcdOptics::FScreenEffects& Effects,
    const frontrooms::migration::phoneEvents::Frame& Events)
{
    InputLayoutPlayer.Reset();
    if (DrawingCamera.Get() != &Camera)
    {
        ClearHeld();
        DrawingCamera = &Camera;
    }
    if (!HandMotion) HandMotion = MakeShared<FFrontRoomsPhoneHandMotion>();
    const bool bNewFrame = HandMotion->LastFrame != GFrameCounter;
    const float Delta = bNewFrame ? static_cast<float>(FApp::GetDeltaTime()) : 0.f;
    HandMotion->LastFrame = GFrameCounter;
    const float Motion = FrontRoomsTouchDisplay::PrefersReducedMotion() ? 0.f :
        FMath::Clamp(PhoneCameraMotion.GetValueOnGameThread(), 0.f, 1.f);
    const UStaticMeshSocket* Centre = HandsetMesh ? HandsetMesh->FindSocket(TEXT("lcd")) : nullptr;
    const UStaticMeshSocket* Active = HandsetMesh ? HandsetMesh->FindSocket(TEXT("lcd_active_tr")) : nullptr;
    if (Centre && Active && !HeldBody)
    {
        HeldBody = MakeMesh(HandsetMesh, &Camera, true);
        HeldLcd = MakeScreen(HeldBody, &Player, true);
    }
    Phone.SetAsideBodyReady(HeldBody && Centre && Active);

    const bool bAsideAxis = Phone.UsesAsideLift();
    float Lift = Phone.GetLift();
    if (Motion <= 0.f && !bAsideAxis)
    {
        if (Phone.IsRaised() && Lift > 0.f) Lift = 1.f;
        else if (!Phone.IsRaised() && Phone.GetScreenPower() <= 0.f) Lift = 0.f;
    }
    const bool bDrawn = bVisible && !Phone.IsDocked() && Lift > UE_SMALL_NUMBER;
    const bool bMovingAside = bAsideAxis && Lift > 0.f && Lift < 1.f;
    if (bNewFrame)
        HandMotion->RegisteredWeight = frontrooms::migration::phoneMotion::Registration(HandMotion->RegisteredWeight, bMovingAside);
    if (bMovingAside) ClearPhonePointer();
    const bool bSeen = bWasRaised && Phone.IsRaised() && bDrawn;
    const int32 DarkMix = HeldLook.Step(bDark, bSeen, Effects.bEffectsOff, Delta);
    bWasRaised = Phone.IsRaised();
    const float Level = HandMotion->Light.Step({Delta, Lift, bDrawn, bWasRaised, Phone.IsDead(), bAsideAxis}) *
        WarningLevel(WarningTime, WarningFrames, Effects.bWarningSteady);
    WarningTime += Delta;
    if (bNewFrame && WarningFrames > 0) --WarningFrames;
    if (!bDrawn)
    {
        HandMotion->Sway.Step({});
        HandMotion->RegisteredLayer.Hide();
        ClearPhonePointer();
        if (HeldBody) HeldBody->SetVisibility(false, true);
        return;
    }
    if (!HeldBody || !Centre || !Active) return;

    int32 WindowWidth = 0, WindowHeight = 0;
    Player.GetViewportSize(WindowWidth, WindowHeight);
    if (WindowWidth <= 0 || WindowHeight <= 0) return;

    // The rendered body and the touch input share the authored right-side glass placement.
    const FString Language = FrontRoomsPhoneText::Language();
    const bool bCjk = FrontRoomsPhoneCjk::Supports(Language);

    const auto Metrics = ReadPhoneGlass(WindowWidth, WindowHeight, Phone.GetTextPercent(), bCjk);
    const auto& Placement = Metrics.glass;
    if (ScreenLayout.Type != Metrics.typeScale || ScreenLanguage != Language)
    {
        ReaderLine = 0;
        CancelPhoneScreenTouch();
    }
    ScreenLanguage = Language;
    const auto* Controller = Cast<AFrontRoomsCampaignController>(&Player);
    ScreenLayout = {Metrics.typeScale, Controller && Controller->UsesHandsetTouchLayout()};
    const double ScreenWidth = Placement.width, ScreenHeight = Placement.height;
    if (ScreenWidth > 0.0 && ScreenHeight > 0.0)
    {
        InputLayoutPlayer = &Player;
        InputLayoutViewport = FIntPoint(WindowWidth, WindowHeight);
    }
    const double Bottom = Placement.bottom;
    DotPixels = ScreenWidth / DotWidth;
    PointerSpeed = FMath::Max(0.5, WindowHeight / 1080.0);
    auto* Layer = HandMotion->RegisteredLayer.Bind(Camera);
    const double Slide = bAsideAxis ? 0.0 : (1.0 - Lift) * (Bottom + ScreenHeight * (0.5 + HandsetHeightAboveScreen));
    const auto Swing = frontrooms::migration::phoneMotion::Swing(bMovingAside ? 1.f - Lift : 0.f, Motion <= 0.f);
    const double ScreenCentreFromBottom = Bottom + ScreenHeight * (0.5 - Swing.dropShare) -
        (Layer ? FMath::RoundHalfToEven(Slide) : Slide);
    const double ScreenLeft = Placement.left;
    const double Aspect = static_cast<double>(WindowWidth) / WindowHeight;
    const double ViewFov = Camera.bEnableFirstPersonFieldOfView ? Camera.FirstPersonFieldOfView : Camera.FieldOfView;
    // The player's camera keeps its height of view in a window of any shape, so its width of view is that of its own shape.
    const bool bKeepsHeight = Camera.bOverrideAspectRatioAxisConstraint && Camera.AspectRatioAxisConstraint == AspectRatio_MaintainYFOV;
    const double TanHalfY = FMath::Tan(FMath::DegreesToRadians(ViewFov * 0.5)) / (bKeepsHeight ? Camera.AspectRatio : Aspect);
    const double GlassHeight = FMath::Abs(Active->RelativeLocation.Z - Centre->RelativeLocation.Z) * 2.0;
    const double Distance = GlassHeight * WindowHeight / (2.0 * TanHalfY * ScreenHeight) *
        (1.0 + Swing.retreatMetres / AuthoredHandViewDistanceMetres);
    const double AboveCentre = ScreenCentreFromBottom / WindowHeight * 2.0 - 1.0;
    const FRotator View = Camera.GetComponentRotation();
    frontrooms::migration::phoneHand::SwayInput MotionFrame;
    MotionFrame.eye = ToAuthoredAxes(Camera.GetComponentLocation() * .01);
    MotionFrame.forward = ToAuthoredAxes(Camera.GetForwardVector());
    MotionFrame.up = ToAuthoredAxes(Camera.GetUpVector());
    MotionFrame.yaw = static_cast<float>(View.Yaw);
    MotionFrame.pitch = -static_cast<float>(View.Pitch);
    MotionFrame.seconds = Delta;
    MotionFrame.glassWidth = static_cast<float>(FMath::Abs(Active->RelativeLocation.Y - Centre->RelativeLocation.Y) * .02);
    MotionFrame.glassHeight = static_cast<float>(GlassHeight * .01);
    MotionFrame.pixelsPerMetre = static_cast<float>(ScreenHeight / FMath::Max(GlassHeight * .01, .0001));
    // The reader keeps the phone live while the world is paused. Other inactive poses settle without sway.
    MotionFrame.cameraMotion = Phone.IsLiveForPhone() ? Motion : 0.f;
    MotionFrame.drawn = true;
    // The pinned overlay publishes no raised-mask mirror; the body remains registered.
    MotionFrame.panelReady = !Layer && HeldLcd && HeldLcd->GetWidget();
    const auto Pose = HandMotion->Sway.Step(MotionFrame);
    const auto Drift = Layer ? frontrooms::migration::phoneHand::Vector{} : Pose.Position();
    const FQuat Turn = ToUnrealHandTurn({Swing.pitch, Swing.yaw, Swing.roll}) *
        ToUnrealHandTurn(Layer ? frontrooms::migration::phoneHand::Vector{} : Pose.Euler()) *
        FRotator(0.0, 180.0, 0.0).Quaternion();
    const FBox Shell = HandsetMesh->GetBoundingBox();
    const double GlassWidth = 2.0 * FMath::Abs(Active->RelativeLocation.Y - Centre->RelativeLocation.Y);
    const double PixelsPerCm = ScreenWidth / FMath::Max(GlassWidth, .0001);
    // The handset faces the eye after its base half-turn, so its positive local Y is screen-left.
    const double BodyLeft = ScreenLeft + ScreenWidth * .5 - (Shell.Max.Y - Centre->RelativeLocation.Y) * PixelsPerCm;
    const double Across = bMovingAside ? (1.0 - Lift) * frontrooms::migration::phoneMotion::RightTravel(
        WindowWidth, BodyLeft, Shell.GetSize().Y * PixelsPerCm) : 0.0;
    const double CentreOffset = (2.0 * (ScreenLeft + Across) + ScreenWidth) / WindowWidth - 1.0;
    const FVector GlassAt(Distance, CentreOffset * Distance * TanHalfY * Aspect + Drift.x * 100.,
        AboveCentre * Distance * TanHalfY + Drift.y * 100.);
    // What is nearer to the eye than the near plane is not drawn, and in large type the whole phone is. Farther off, and larger by as
    // much, it looks the same.
    const FVector Stand = GlassAt - Turn.RotateVector(Centre->RelativeLocation);
    const double Nearest = Shell.TransformBy(FTransform(Turn, Stand)).Min.X;
    const double Grow = FMath::Max(1., 1.02 * GNearClippingPlane / FMath::Max(Nearest, 1.));
    HeldBody->SetRelativeTransform(FTransform(Turn, Stand * Grow, FVector(Grow)));
    HeldBody->SetVisibility(true);

    auto Frame = FFrontRoomsPhoneLcdFrame{};
    Frame.Page = CurrentPage;
    Frame.Floor = CurrentPage == EFrontRoomsPhonePage::Map && ViewedFloor > 0 ? ViewedFloor : Floor;
    Frame.bShowCurrent = Frame.Floor == LiveFloor;
    Frame.RecordRevision = Phone.GetRecords().GetRevision();
    Frame.ReaderId = ReaderId;
    Frame.ReaderLine = ReaderLine;
    Frame.TypeScale = ScreenLayout.Type;
    Frame.Language = ScreenLanguage;
    Frame.DotDensity = bCjk ? 2 : 1;
    Frame.bTouchPalette = ScreenLayout.bTouch;
    Frame.SelectedRow = CurrentPage == EFrontRoomsPhonePage::Notes ? SelectedNotes : SelectedDocuments;
    Frame.MapZoom = MapZoom;
    Frame.MapPan = MapPan;
    Frame.MapLegend = Legend;
    Frame.bLegendArrow = Phone.ShowsMapArrow();
    Frame.ArmedStamp = ArmedStamp;
    if (bPointerActive && !bScreenTouch && !bMovingAside) Frame.PointerDot = FIntPoint(FMath::FloorToInt(Pointer.X), FMath::FloorToInt(Pointer.Y));
    if ((Phone.ShowsMapArrow() || bPlayerLost) && Frame.bShowCurrent && CurrentPage == EFrontRoomsPhonePage::Map)
    {
        // A lost player's arrow shows whatever the setting, and blinks once a second.
        Frame.bMapArrowOff = bPlayerLost && !Effects.bMotionOff && (static_cast<int64>(FPlatformTime::Seconds() * 2.) & 1) != 0;
        const FVector Heading = Camera.GetForwardVector();
        const double HeadingRadians = FMath::Atan2(Heading.Y, Heading.X);
        const int32 Bearing = static_cast<int32>(FMath::RoundHalfToEven(HeadingRadians * (4.0 / UE_PI)));
        Frame.MapBearing = (Bearing + 8) % 8;
    }
    Frame.bReaderRefused = FPlatformTime::Seconds() < ReaderRefusedUntil;
    Frame.Date = PhoneDate();
    if (Events.active)
    {
        using frontrooms::migration::phoneEvents::Cue;
        const Cue CueShown = *Events.active;
        if (const auto Date = Phone.GetPhoneEventDate(CueShown))
            Frame.WrongDate = FString::Printf(TEXT("%02d-%02d-%02d"), Date->month, Date->day, Date->year % 100);
        Frame.bGarbleMap = CueShown == Cue::B2Plan;
        if (CueShown == Cue::B3ForeignNote) Frame.ForeignNoteLevel = TEXT("LEVEL B3");
        if (CueShown == Cue::B7ForeignNote) Frame.ForeignNoteLevel = TEXT("LEVEL 0");
    }
    Frame.Segments = Phone.GetSegments();
    Frame.DarkMix = DarkMix;
    Frame.bDead = Phone.IsDead();
    Frame.bLow = Phone.IsLowBatteryShown();
    Frame.bRecharge = !Frame.bDead && Phone.GetCharge01() * Phone.FullSeconds <= 5.0f;
    if (!Phone.IsRaised())
    {
        // The last readable image stays on the panel through the dark beat.
        if (LastRaisedLcd.IsSet()) Frame = LastRaisedLcd.GetValue();
        Frame.PointerDot.Reset();
        Frame.WrongDate.Reset();
        Frame.ForeignNoteLevel.Reset();
        Frame.bGarbleMap = false;
    }
    Frame.bBlank = (bMovingAside || Phone.HasHeldPhoneTouch()) && !Phone.IsRaised();
    Frame.Backlight = Frame.bDead || Phone.IsDead() ? 0 : FMath::RoundToInt(255.f * Level);
    if (Phone.IsRaised()) LastRaisedLcd = Frame;
    const auto& Records = Phone.GetRecords();
    bLegendDrawn = FrontRoomsPhoneHeldLcd::HasMapLegend(Frame, Records);
    const bool bNative = HandMotion->Optics.Present(*HeldBody, Frame, Effects.bEffectsOff,
        [&]() { return FrontRoomsPhoneHeldLcd::DrawMask(Frame, &Records); });
    // Keep the view's physical LCD grade alive through the swing. The moving screen draws its
    // dots on the mesh, so there is no copy at the registered pixel rectangle until it returns.
    auto* Registered = bNative ? Layer : nullptr;
    const float OverlayShare = bMovingAside ? 0.f : HandMotion->RegisteredWeight;
    HandMotion->Optics.ApplyRegisteredLayer(Registered, OverlayShare);
    if (Registered)
    {
        HandMotion->RegisteredLayer.SetPanel(HandMotion->Optics.GetPanel());
        Registered->SetVectorParameterValue(TEXT("PhoneLayerRect"), bMovingAside ? FLinearColor::Transparent :
            FLinearColor(ScreenLeft / WindowWidth, (WindowHeight - ScreenCentreFromBottom - ScreenHeight * .5) / WindowHeight,
                ScreenWidth / WindowWidth, ScreenHeight / WindowHeight));
    }
    else HandMotion->RegisteredLayer.Hide();
    if (HeldLcd)
    {
        HeldLcd->SetVisibility(!bNative);
        if (auto* Widget = HeldLcd->GetUserWidgetObject())
            Widget->SetVisibility(bNative ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        PresentLcd(HeldLcd, Frame, &Records);
    }
}

void UFrontRoomsPhoneVisualsComponent::UpdateDock(const UFrontRoomsPlayerPhoneComponent& Phone, APlayerController* Player,
    bool bDark, const FrontRoomsPhoneLcdOptics::FScreenEffects& Effects)
{
    const FFrontRoomsPhoneDockPose& Dock = Phone.GetDockPose();
    const bool bWasDockDrawn = IsShowingDock();
    if (!Dock.Handset.IsSet() || !HasAuthoredAssets()) return;

    if (DockCradle && !DockCradle->GetComponentTransform().Equals(Dock.Cradle, 0.1f)) ClearDock();
    if (!DockCradle)
    {
        DockTransformer = MakeMesh(TransformerMesh, nullptr, false);
        DockCradle = MakeMesh(CradleMesh, nullptr, false);
        DockBody = MakeMesh(HandsetMesh, nullptr, false);
        if (!DockCradle || !DockTransformer || !DockBody)
        {
            ClearDock();
            return;
        }
        DockTransformer->SetWorldTransform(Dock.Transformer);
        DockCradle->SetWorldTransform(Dock.Cradle);
        DockBody->SetWorldTransform(Dock.Handset.GetValue());
        if (Dock.bStairLighting)
        {
            UseStairLighting(*DockTransformer);
            UseStairLighting(*DockCradle);
            UseStairLighting(*DockBody);
        }
        CreateLead(Dock.bStairLighting);
    }

    const EFrontRoomsPhoneChargeLamp Lamp = Phone.GetChargeLamp();
    if (Lamp != LastLamp)
    {
        LastLamp = Lamp;
        OverrideSlot(*DockCradle, TEXT("Prop_SlideLensRed"), Lamp == EFrontRoomsPhoneChargeLamp::Red ? RedLamp.Get() : nullptr, Dock.bStairLighting);
        OverrideSlot(*DockCradle, TEXT("Prop_SlideLensGreen"), Lamp == EFrontRoomsPhoneChargeLamp::Green ? GreenLamp.Get() : nullptr, Dock.bStairLighting);
    }

    auto Frame = FFrontRoomsPhoneLcdFrame{};
    Frame.bDocked = true;
    Frame.Language = FrontRoomsPhoneText::Language();
    Frame.DarkMix = DockLook.Step(bDark, bWasDockDrawn, Effects.bEffectsOff, static_cast<float>(FApp::GetDeltaTime()));
    Frame.bSteady = Effects.bMotionOff;
    Frame.bFull = !Phone.IsCharging();
    Frame.Date = PhoneDate();
    Frame.Segments = Phone.GetSegments();
    Frame.SolidBars = Frame.bFull ? 8 : FMath::Clamp(FMath::FloorToInt(Phone.GetCharge01() * 8.0f + 0.0001f), 0, 7);
    Frame.ChargePhase = !Frame.bFull && !Frame.bSteady ? FMath::FloorToInt(GetWorld()->GetTimeSeconds() / 0.4) & 3 : 0;
    if (!DockOptics) DockOptics = MakeShared<FrontRoomsPhoneDockedPanel::FState>();
    if (DockOptics->Present(*DockBody, Frame, Effects.bEffectsOff))
    {
        RemovePhonePart(DockLcd);
        DockLcd = nullptr;
    }
    else
    {
        if (!DockLcd && Player) DockLcd = MakeScreen(DockBody, Player, false);
        PresentLcd(DockLcd, Frame);
    }
}

void UFrontRoomsPhoneVisualsComponent::CreateLead(bool bStairLighting)
{
    if (!LeadCrossSection || !LeadMaterial || !DockCradle || !DockTransformer) return;
    const UStaticMeshSocket* From = TransformerMesh->FindSocket(TEXT("cord_out"));
    const UStaticMeshSocket* To = CradleMesh->FindSocket(TEXT("cord_in"));
    if (!From || !To) return;

    const FTransform Transformer = DockTransformer->GetComponentTransform();
    const FTransform Cradle = DockCradle->GetComponentTransform();
    const FVector Exit = -Transformer.GetUnitAxis(EAxis::Z);
    const TArray<FVector> Path = LeadRoute(Transformer.TransformPosition(From->RelativeLocation),
        Cradle.TransformPosition(To->RelativeLocation), Exit, Cradle.GetUnitAxis(EAxis::X),
        Cradle.GetUnitAxis(EAxis::Y), Cradle.GetLocation().Z);
    const FVector Extent = LeadCrossSection->GetBounds().BoxExtent;
    const FVector2D Scale(WireRadius / Extent.X, WireRadius / Extent.Y);
    AActor* Owner = GetOwner();

    for (int32 Index = 1; Index < Path.Num(); ++Index)
    {
        const FVector FromPoint = Path[Index - 1];
        const FVector ToPoint = Path[Index];
        const FVector Tangent = ToPoint - FromPoint;
        if (Tangent.IsNearlyZero()) continue;
        auto* Section = NewObject<USplineMeshComponent>(Owner, NAME_None, RF_Transient);
        Section->SetStaticMesh(LeadCrossSection);
        Section->SetMaterial(0, bStairLighting ? PhoneStairSurface(LeadMaterial) : LeadMaterial.Get());
        if (bStairLighting) Section->SetLightingChannels(false, true, false);
        Section->SetForwardAxis(ESplineMeshAxis::Z, false);
        Section->SetStartScale(Scale, false);
        Section->SetEndScale(Scale, false);
        Section->SetStartAndEnd(FromPoint, Tangent, ToPoint, Tangent, false);
        Section->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Section->SetCanEverAffectNavigation(false);
        Owner->AddInstanceComponent(Section);
        Section->RegisterComponent();
        LeadSections.Add(Section);
    }
}

void UFrontRoomsPhoneVisualsComponent::OnLowBattery()
{
    WarningTime = 0.0f;
    WarningFrames = 2;
}

void UFrontRoomsPhoneVisualsComponent::ClearHeld()
{
    if (HandMotion) HandMotion->RegisteredLayer.Reset();
    RemovePhonePart(HeldLcd);
    RemovePhonePart(HeldBody);
    HeldLcd = nullptr;
    HeldBody = nullptr;
    HandMotion.Reset();
    DrawingCamera.Reset();
    InputLayoutPlayer.Reset();
}

void UFrontRoomsPhoneVisualsComponent::ClearDock()
{
    DockOptics.Reset();
    for (USplineMeshComponent* Section : LeadSections) RemovePhonePart(Section);
    LeadSections.Reset();
    RemovePhonePart(DockLcd);
    RemovePhonePart(DockBody);
    RemovePhonePart(DockCradle);
    RemovePhonePart(DockTransformer);
    DockLcd = nullptr;
    DockBody = nullptr;
    DockCradle = nullptr;
    DockTransformer = nullptr;
    LastLamp = EFrontRoomsPhoneChargeLamp::Off;
}

void UFrontRoomsPhoneVisualsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UFrontRoomsPlayerPhoneComponent* Phone = SourcePhone.Get()) Phone->OnLowWarning.RemoveAll(this);
    ClearHeld();
    ClearDock();
    Super::EndPlay(EndPlayReason);
}
