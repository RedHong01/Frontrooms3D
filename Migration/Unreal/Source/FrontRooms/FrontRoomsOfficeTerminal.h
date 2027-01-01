#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsOfficeTerminalProgram.h"
#include "Styling/SlateBrush.h"
#include "../../../UnrealCore/FrontRoomsTerminalDeck.hpp"
#include "FrontRoomsOfficeTerminal.generated.h"
struct FConvexVolume;
namespace FrontRoomsTitleControlsLegend { enum class EInputDevice : uint8; }
class ACameraActor;
class APawn;
class APlayerController;
class UFrontRoomsPlayerPhoneComponent;
class UStaticMeshComponent;
class UTexture2D;
class UWidgetComponent;
struct FFrontRoomsTerminalReadContext;
UCLASS()
class UFrontRoomsTerminalFaceWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Present(TConstArrayView<FColor> Pixels);
    void PresentTell();

protected:
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
};

UCLASS()
class FRONTROOMS_API UFrontRoomsOfficeTerminalComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsOfficeTerminalComponent();

    static UFrontRoomsOfficeTerminalComponent* Attach(UStaticMeshComponent& Monitor, int32 ContentKey, FString& Error);
    static UFrontRoomsOfficeTerminalComponent* AttachDeferred(UStaticMeshComponent& Monitor,
        const TSharedRef<frontrooms::migration::terminal::Deck>& ContentDeck, frontrooms::migration::terminal::ZoneKey Zone, FString& Error);

    static constexpr int32 DesktopLiveBudget = 2;
    static constexpr double DesktopCullDistanceCm = 2240.;

    bool WantsActive(FVector Eye, const FConvexVolume& ViewFrustum, double& Distance,
        double LodCullDistanceCm = DesktopCullDistanceCm) const;
    bool SetDisplayActive(bool bActive, FString& Error);
    bool IsDisplayActive() const { return bDisplayActive; }
    bool ActivateContent(FString& Error);
    /** Another set of pages and another word on them, for the terminal of floor 1's reception. Not while it is read. */
    bool ShowContent(int32 ContentKey, FString& Error);
    void SetWord(const TCHAR* Token, const TCHAR* Key);
    void Detach();
    bool CanRead(FVector Eye, FVector Forward, const APawn* Viewer = nullptr,
        const FFrontRoomsTerminalReadContext* ReadContext = nullptr) const;
    bool TryRead(UFrontRoomsPlayerPhoneComponent& Phone, int32 Floor, FVector Eye, FVector Forward,
        APlayerController* Controller = nullptr, const FFrontRoomsTerminalReadContext* ReadContext = nullptr);
    void ApplyReaderInput(const frontrooms::migration::terminal::Input& Input, float RealSeconds);
    /** A finger on the screen that is read, at a share of the view from its top left: a tap, or a swipe to the next (1) or the last (-1) page. */
    void TouchScreen(FVector2D Share, int32 Pages);
    /** Whether that place of the view is on the picture, or on the dark glass under it that still belongs to its last row. */
    bool IsOnPicture(FVector2D Share) const { return CellAt(Share).IsSet(); }
    void CloseReader();

    bool IsReading() const;
    /** The horizontal field of view, in degrees, in which a picture is read: as large as its kind of screen wants it, but never wider than the view. */
    static double ReadingFov(double Aspect, bool bSmallScreen);
    /** The share of a phone's width to cover at each side of the picture that is read, so that only its dark glass is beside it. Nothing elsewhere. */
    float GetSurround() const;
    const FFrontRoomsOfficeTerminalProgram* GetProgram() const { return Program.Get(); }
    const frontrooms::migration::terminal::State* GetState() const { return State; }
    FTransform GetScreenPose() const;

    /** A page was opened, by its place on the menu: before it is laid out and filed, so what it does can already stand on it. */
    TMulticastDelegate<void(int32)> OnMemoOpened;

protected:
    void TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* Function) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
    void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UWidgetComponent> Screen;
    UPROPERTY(Transient)
    TObjectPtr<class UInputComponent> ReaderInput;
    TWeakObjectPtr<UStaticMeshComponent> Monitor;
    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> ReaderPhone;
    TWeakObjectPtr<APlayerController> ReaderController;
    TWeakObjectPtr<AActor> PreviousView;
    TWeakObjectPtr<ACameraActor> ReaderView;
    TSharedPtr<FFrontRoomsOfficeTerminalProgram> Program;
    TUniquePtr<frontrooms::migration::terminal::State> MuseumState;
    TSharedPtr<frontrooms::migration::terminal::Deck> RunDeck;
    frontrooms::migration::terminal::ZoneKey RunZone;
    frontrooms::migration::terminal::State* State = nullptr;
    TArray<FColor> RasterPixels;
    int32 ReaderFloor = 1, LastShownMinute = INDEX_NONE;
    FrontRoomsTitleControlsLegend::EInputDevice InHand{};   // what was pressed last: its keys are named
    bool bDisplayActive = false, bReaderPausedWorld = false, bCameraMovedWhenPaused = false;

    static UFrontRoomsOfficeTerminalComponent* AttachMonitor(UStaticMeshComponent& Monitor, FString& Error);
    bool LoadContent(FString& Error);
    void RebuildDisplay();
    void RemoveDisplay();
    bool ReaderPathClear(FVector Eye, const FTransform& Face, const APawn* Viewer,
        const FFrontRoomsTerminalReadContext& Context) const;
    void RefreshScreen();
    void NameKeys(const APlayerController& Controller, bool bOpening);
    void FitReaderView(const APlayerController& Controller);
    TOptional<FIntPoint> CellAt(FVector2D Share) const;
    void Steer(TFunctionRef<void(frontrooms::migration::terminal::State&)> Do);
    void FileOpenedMemo();
    bool OpenReaderView(APlayerController& Controller);
};

struct FFrontRoomsTerminalReadContext final
{
    double HorizontalFovDegrees = 108.5;
    double AspectRatio = 16. / 9.;
    double NearPlaneCm = 6.;
};
