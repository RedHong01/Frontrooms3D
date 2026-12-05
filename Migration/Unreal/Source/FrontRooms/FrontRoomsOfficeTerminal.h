#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsOfficeTerminalProgram.h"
#include "Styling/SlateBrush.h"
#include "../../../UnrealCore/FrontRoomsTerminalDeck.hpp"
#include "FrontRoomsOfficeTerminal.generated.h"
struct FConvexVolume;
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
    void Detach();
    bool CanRead(FVector Eye, FVector Forward, const APawn* Viewer = nullptr,
        const FFrontRoomsTerminalReadContext* ReadContext = nullptr) const;
    bool TryRead(UFrontRoomsPlayerPhoneComponent& Phone, int32 Floor, FVector Eye, FVector Forward,
        APlayerController* Controller = nullptr, const FFrontRoomsTerminalReadContext* ReadContext = nullptr);
    void ApplyReaderInput(const frontrooms::migration::terminal::Input& Input, float RealSeconds);
    void CloseReader();

    bool IsReading() const;
    const FFrontRoomsOfficeTerminalProgram* GetProgram() const { return Program.Get(); }
    const frontrooms::migration::terminal::State* GetState() const { return State; }
    FTransform GetScreenPose() const;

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
    bool bDisplayActive = false, bReaderPausedWorld = false;

    static UFrontRoomsOfficeTerminalComponent* AttachMonitor(UStaticMeshComponent& Monitor, FString& Error);
    bool LoadContent(FString& Error);
    void RebuildDisplay();
    void RemoveDisplay();
    bool ReaderPathClear(FVector Eye, const FTransform& Face, const APawn* Viewer,
        const FFrontRoomsTerminalReadContext& Context) const;
    void RefreshScreen();
    void FileOpenedMemo();
    bool OpenReaderView(APlayerController& Controller);
};

struct FFrontRoomsTerminalReadContext final
{
    double HorizontalFovDegrees = 108.5;
    double AspectRatio = 16. / 9.;
    double NearPlaneCm = 6.;
};
