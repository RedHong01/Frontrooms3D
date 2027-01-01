#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPhoneMapLayout.h"
#include "../../../UnrealCore/FrontRoomsPhoneHints.hpp"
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
namespace FrontRoomsPhoneLcdOptics { struct FScreenEffects; }
enum class EFrontRoomsPhonePage : uint8 { Map, Notes, Documents };

DECLARE_MULTICAST_DELEGATE_TwoParams(FFrontRoomsPhoneHintUsed, frontrooms::migration::phone_hints::Device,
    frontrooms::migration::phone_hints::Hint);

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
    int32 TypeScale = 1;
    int32 DotDensity = 1;
    FString Language;
    bool bTouchPalette = false;
    int32 MapBearing = INDEX_NONE;
    /** The arrow keeps its place among the marks of its room and is not drawn. */
    bool bMapArrowOff = false;
    /** The map's legend: none of it, the one row whose turn it is, or all LegendRows. */
    int32 MapLegend = INDEX_NONE;
    /** PHONE MAP ARROW is on: the legend shows the arrow in its lit room. */
    bool bLegendArrow = true;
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
    bool bPreviewVignette = false;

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
    const FSlateBrush* PresentedBrush() const { return Texture ? &ScreenBrush : nullptr; }
    int32 DocumentRowAt(FIntPoint Dot) const;
    bool CanOpenListItem() const { return bHasListItem; }
    bool HasListOverflow() const { return bListOverflows; }
    static int32 PageKeyAt(int32 X, int32 TypeScale, FStringView Language);
    static int32 TextDots(FStringView Text, int32 TypeScale, FStringView Language);
    static int32 ReaderLastLine(const FFrontRoomsPhoneDocument& Document, bool bWarning,
        int32* VisibleLines = nullptr, int32 TypeScale = 1, FStringView Language = {});

protected:
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Texture;

    TOptional<FFrontRoomsPhoneLcdFrame> LastFrame;
    FSlateBrush ScreenBrush;
    TArray<TPair<FIntRect, int32>> DocumentRows;
    bool bHasListItem = false;
    bool bListOverflows = false;
};

/** Attaches the handset to the local view and places the actual charger art at the resolved outlet. */
UCLASS()
class FRONTROOMS_API UFrontRoomsPhoneVisualsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsPhoneVisualsComponent();

    void RefreshPhone(UFrontRoomsPlayerPhoneComponent* Phone, UCameraComponent* Camera, APlayerController* Player,
        bool bShowHeld, bool bRoomDark = false, int32 Floor = 1, bool bReduceFlashing = false);
    void SetPage(EFrontRoomsPhonePage Page, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    frontrooms::migration::phone_hints::Frame GetPhoneHintFrame(frontrooms::migration::phone_hints::Device Device) const;
    void NotifyPhoneHintUsed(frontrooms::migration::phone_hints::Device Device, frontrooms::migration::phone_hints::Hint Hint);
    FFrontRoomsPhoneHintUsed OnPhoneHintUsed;
    bool CanUsePhysicalRecords() const;
#if WITH_DEV_AUTOMATION_TESTS
    EFrontRoomsPhonePage PageForInputTest() const { return CurrentPage; }
    /** What of the map's legend the last raised picture held, as the frame has it. */
    int32 LegendForTest() const { return LastRaisedLcd ? LastRaisedLcd->MapLegend : INDEX_NONE; }
#endif
    bool HandleRecordStep(int32 Direction, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleRecordPageStep(int32 Direction, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleRecordFloorStep(int32 Direction, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleRecordWheel(int32 Notches, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleRecordUse(bool bMayOpenReader, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleRecordBack(frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleMapStampCycle(frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool HandleMapStampCancel();
    void FollowCurrentMap();
    bool CyclePage(frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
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
    void SetPlayerLost(bool bLost) { bPlayerLost = bLost; }
    bool IsReaderOpen() const { return !ReaderId.IsEmpty(); }
    bool HasAuthoredAssets() const;
    bool IsShowingHeld() const;
    bool IsShowingDock() const;
    bool HasLead() const { return !LeadSections.IsEmpty(); }

protected:
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class FFrontRoomsPhonePadNavigationTest;
    friend class FFrontRoomsPhoneMapFingerTest;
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
    TWeakObjectPtr<APlayerController> InputLayoutPlayer;
    FIntPoint InputLayoutViewport = FIntPoint::ZeroValue;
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

    enum class EPointerTarget : uint8 { None, Page, Back, FloorDown, FloorUp, Follow, Palette, Zoom, Map, List, Reader };
    struct FPointerHit
    {
        EPointerTarget Target = EPointerTarget::None;
        int32 Index = INDEX_NONE;
        bool operator==(const FPointerHit&) const = default;
    };

    bool bPointerActive = false;
    bool bPointerHintUsed = false;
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
    uint64 LegendFrame = 0;
    bool bLegendDrawn = false;
    bool bPlayerLost = false;

    UStaticMeshComponent* MakeMesh(UStaticMesh* Mesh, USceneComponent* Parent, bool bFirstPerson) const;
    UWidgetComponent* MakeScreen(UStaticMeshComponent* Body, APlayerController* Player, bool bFirstPerson) const;
    void UpdateHeld(UFrontRoomsPlayerPhoneComponent& Phone, UCameraComponent& Camera, APlayerController& Player,
        bool bVisible, bool bDark, int32 Floor, int32 Legend, const FrontRoomsPhoneLcdOptics::FScreenEffects& Effects,
        const frontrooms::migration::phoneEvents::Frame& Events);
    void UpdateDock(const UFrontRoomsPlayerPhoneComponent& Phone, APlayerController* Player, bool bDark,
        const FrontRoomsPhoneLcdOptics::FScreenEffects& Effects);
    void CreateLead(bool bStairLighting);
    void ClearDock();
    void ClearHeld();
    void OnLowBattery();
    bool MoveReader(int32 Direction, bool bPage, frontrooms::migration::phone_hints::Device Device = frontrooms::migration::phone_hints::Device::None);
    bool WasHintMapDrawn() const;
    void MarkPointerHintUsed();
    bool CanUseRecords() const;
    int32 MapFloor() const { return ViewedFloor > 0 ? ViewedFloor : LiveFloor; }
    bool HasPhoneWarning() const;
    /** The map as the glass shows it now, for the finger and the pointer: the frame that asks for it, and where it stands. */
    FFrontRoomsPhoneLcdFrame MapFrame() const;
    std::optional<frontrooms::migration::phone_map::View> MapOnGlass() const;
    int32 StepMapLegend(APlayerController* Player, bool bShowHeld);
    FFrontRoomsPhoneScreenLayout ScreenLayout;
    FString ScreenLanguage;
    FPointerHit HitPhonePointer() const { return HitPhonePointer(Pointer); }
    FPointerHit HitPhonePointer(FVector2D Position) const;
    void MovePhonePointerTo(FVector2D Position);
    bool TapPhoneMap(FIntPoint Dot);
    void ShowMapFloor(int32 Floor);
    void ClearPhonePointer();
};
