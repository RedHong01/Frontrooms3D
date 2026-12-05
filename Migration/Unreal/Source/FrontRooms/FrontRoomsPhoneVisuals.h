#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPhoneMapLayout.h"
#include "Styling/SlateBrush.h"
#include "FrontRoomsPhoneVisuals.generated.h"

class APlayerController;
class UCameraComponent;
class UMaterialInterface;
class USplineMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class UWidgetComponent;
namespace FrontRoomsPhoneDockedPanel { class FState; }
enum class EFrontRoomsPhonePage : uint8 { Map, Notes, Documents };

struct FFrontRoomsPhoneLcdFrame
{
    EFrontRoomsPhonePage Page = EFrontRoomsPhonePage::Map;
    int32 Floor = 1;
    int32 Segments = 0;
    int32 SolidBars = 0;
    int32 ChargePhase = 0;
    int32 Date = 0;
    FString WrongDate;
    FString ForeignNoteLevel;
    bool bGarbleMap = false;
    uint32 RecordRevision = 0;
    FString ReaderId;
    int32 ReaderLine = 0;
    int32 SelectedRow = 0;
    int32 MapZoom = 1;
    int32 MapBearing = 0;
    int32 ArmedStamp = INDEX_NONE;
    TOptional<FVector2D> MapPan;
    TOptional<FIntPoint> PointerDot;
    bool bShowCurrent = true;
    bool bReaderRefused = false;
    int32 Backlight = 255;
    int32 DarkMix = 0;
    bool bDead = false;
    bool bDocked = false;
    bool bFull = false;
    bool bSteady = false;
    bool bLow = false;
    bool bRecharge = false;
    bool bBlank = false;

    bool operator==(const FFrontRoomsPhoneLcdFrame& Other) const = default;
};

struct FFrontRoomsPhoneTouchGeometry
{
    frontrooms::migration::phoneTouch::Point Frame;
    frontrooms::migration::phoneTouch::Rect Glass, Body;
    float Travel = 0.f, Slop = 8.f;
};

/** Renders the authored English handset dot face into a native LCD texture. */
UCLASS()
class UFrontRoomsPhoneLcdWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    bool Present(const FFrontRoomsPhoneLcdFrame& Frame, const FFrontRoomsPhoneRecords* Records = nullptr);
    int32 DocumentRowAt(FIntPoint Dot) const;
    static int32 ReaderLastLine(const FFrontRoomsPhoneDocument& Document, bool bWarning, int32* VisibleLines = nullptr);

protected:
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Texture;

    TOptional<FFrontRoomsPhoneLcdFrame> LastFrame;
    FSlateBrush ScreenBrush;
    TArray<TPair<FIntRect, int32>> DocumentRows;
};

/** Attaches the handset to the local view and places the actual charger art at the resolved outlet. */
UCLASS()
class FRONTROOMS_API UFrontRoomsPhoneVisualsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsPhoneVisualsComponent();

    void RefreshPhone(UFrontRoomsPlayerPhoneComponent* Phone, UCameraComponent* Camera, APlayerController* Player,
        bool bShowHeld, bool bRoomDark = false, int32 Floor = 1, bool bReduceEffects = false);
    void SetPage(EFrontRoomsPhonePage Page);
    bool HandleRecordStep(int32 Direction);
    bool HandleRecordPageStep(int32 Direction);
    bool HandleRecordFloorStep(int32 Direction);
    bool HandleRecordWheel(int32 Notches);
    bool HandleRecordUse(bool bMayOpenReader);
    bool HandleRecordBack();
    bool HandleMapStampCycle();
    bool HandleMapStampCancel();
    void FollowCurrentMap();
    bool CyclePage();
    bool BeginPhonePointer();
    bool MovePhonePointer(FVector2D MouseDelta);
    bool EndPhonePointer();
    bool PressPhonePointer();
    bool ReleasePhonePointer(bool bMayOpenReader = false);
    TOptional<FFrontRoomsPhoneTouchGeometry> QueryPhoneTouchGeometry(APlayerController& Player) const;
    frontrooms::migration::phoneTouch::Region ClassifyPhoneTouch(const FFrontRoomsPhoneTouchGeometry& Geometry,
        frontrooms::migration::phoneTouch::Point Point, float& OutCone) const;
    bool BeginPhoneScreenTouch(const FFrontRoomsPhoneTouchGeometry& Geometry, frontrooms::migration::phoneTouch::Point Point);
    void MovePhoneScreenTouch(const FFrontRoomsPhoneTouchGeometry& Geometry, frontrooms::migration::phoneTouch::Point Point);
    void EndPhoneScreenTouch(const FFrontRoomsPhoneTouchGeometry& Geometry, frontrooms::migration::phoneTouch::Point Point, bool bTap);
    void CancelPhoneScreenTouch();
    bool IsPhonePointerActive() const { return bPointerActive; }
    void SetSteadyLowBatteryWarning(bool bSteady) { bSteadyWarning = bSteady; }
    bool IsReaderOpen() const { return !ReaderId.IsEmpty(); }
    bool HasAuthoredAssets() const;
    bool IsShowingHeld() const;
    bool IsShowingDock() const;
    bool HasLead() const { return !LeadSections.IsEmpty(); }

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class FFrontRoomsPhonePadNavigationTest;
    bool TickRecordPad(bool bUp, bool bDown, double Now);

    UPROPERTY()
    TObjectPtr<UStaticMesh> HandsetMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CradleMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> TransformerMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> LeadCrossSection;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> LeadMaterial;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> RedLamp;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> GreenLamp;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> HeldBody;

    UPROPERTY(Transient)
    TObjectPtr<UWidgetComponent> HeldLcd;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> DockBody;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> DockCradle;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> DockTransformer;

    UPROPERTY(Transient)
    TObjectPtr<UWidgetComponent> DockLcd;

    TSharedPtr<FrontRoomsPhoneDockedPanel::FState> DockOptics;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USplineMeshComponent>> LeadSections;

    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> SourcePhone;
    TWeakObjectPtr<UCameraComponent> DrawingCamera;
    EFrontRoomsPhonePage CurrentPage = EFrontRoomsPhonePage::Map;
    FString ReaderId;
    double ReaderRefusedUntil = 0.0;
    int32 ReaderLine = 0;
    int32 SelectedNotes = 0;
    int32 SelectedDocuments = 0;
    int32 ViewedFloor = 0;
    int32 LiveFloor = 1;
    int32 MapZoom = 1;
    int32 PadDirection = 0;
    double PadRepeatAt = 0.;
    int32 ArmedStamp = INDEX_NONE;
    TOptional<FVector2D> MapPan;
    uint32 SeenMapRequest = 0;

    enum class EPointerTarget : uint8 { None, Page, Back, FloorDown, FloorUp, Follow, Palette, Map, List, Reader };
    struct FPointerHit
    {
        EPointerTarget Target = EPointerTarget::None;
        int32 Index = INDEX_NONE;
        bool operator==(const FPointerHit&) const = default;
    };

    bool bPointerActive = false;
    bool bScreenTouch = false;
    bool bPointerDragging = false;
    FVector2D Pointer = FVector2D::ZeroVector;
    FVector2D PointerStart = FVector2D::ZeroVector;
    FPointerHit PointerPressed;
    double PointerAt = 0.0;
    double PointerTravel = 0.0;
    double DotPixels = 1.0;
    double PointerSpeed = 1.0;
    int32 PointerStartLine = 0;
    EFrontRoomsPhoneChargeLamp LastLamp = EFrontRoomsPhoneChargeLamp::Off;
    struct FRoomLook
    {
        float Mix = 0.0f;
        float Target = 0.0f;
        float SinceSwap = 1.0f;

        int32 Step(bool bDark, bool bSeen, bool bCrossfade, float Delta);
    };

    TOptional<FFrontRoomsPhoneLcdFrame> LastRaisedLcd;
    FRoomLook HeldLook;
    FRoomLook DockLook;
    TSharedPtr<struct FFrontRoomsPhoneHandMotion> HandMotion;
    float WarningTime = 1.2f;
    int32 WarningFrames = 0;
    bool bSteadyWarning = false;
    bool bWasRaised = false;

    UStaticMeshComponent* MakeMesh(UStaticMesh* Mesh, USceneComponent* Parent, bool bFirstPerson) const;
    UWidgetComponent* MakeScreen(UStaticMeshComponent* Body, APlayerController* Player, bool bFirstPerson) const;
    void UpdateHeld(UFrontRoomsPlayerPhoneComponent& Phone, UCameraComponent& Camera, APlayerController& Player,
        bool bVisible, bool bDark, int32 Floor, bool bReduceEffects,
        const frontrooms::migration::phoneEvents::Frame& Events);
    void UpdateDock(const UFrontRoomsPlayerPhoneComponent& Phone, APlayerController* Player, bool bDark, bool bReduceEffects);
    void CreateLead();
    void ClearDock();
    void ClearHeld();
    void OnLowBattery();
    bool MoveReader(int32 Direction, bool bPage);
    bool CanUseRecords() const;
    int32 MapFloor() const { return ViewedFloor > 0 ? ViewedFloor : LiveFloor; }
    bool HasPhoneWarning() const;
    TOptional<FFrontRoomsPhoneMapLayout> MapLayout() const;
    FPointerHit HitPhonePointer() const { return HitPhonePointer(Pointer); }
    FPointerHit HitPhonePointer(FVector2D Position) const;
    void MovePhonePointerTo(FVector2D Position);
    bool TapPhoneMap(FIntPoint Dot);
    void ShowMapFloor(int32 Floor);
    void ClearPhonePointer();
};
