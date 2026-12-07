#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsTouchDisplay.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"
#include "../../../UnrealCore/FrontRoomsCaughtHandheld.hpp"

class UGameViewportClient;
struct FSoftObjectPath;

DECLARE_DELEGATE_RetVal(bool, FFrontRoomsCaughtRetry);

class SFrontRoomsCaughtHandheld final : public SLeafWidget
{
    using FSummary = frontrooms::migration::caughtHandheld::Summary;
    using EDevice = frontrooms::migration::caughtHandheld::Device;
    using FCard = frontrooms::migration::caughtHandheld::Card;
    using FDisplay = FrontRoomsTouchDisplay::FViewport;

public:
    SLATE_BEGIN_ARGS(SFrontRoomsCaughtHandheld)
        : _Device(EDevice::Touch), _GamepadDevice(EDevice::Xbox), _StartedAt(-1.)
        , _InitialWash(0.f), _OpaqueWarmPass(false)
    {}
        SLATE_ARGUMENT(FSummary, Stats)
        SLATE_ARGUMENT(FString, Language)
        SLATE_ARGUMENT(FString, Location)
        SLATE_ATTRIBUTE(FDisplay, Display)
        SLATE_ATTRIBUTE(EDevice, Device)
        SLATE_ATTRIBUTE(EDevice, GamepadDevice)
        SLATE_ATTRIBUTE(bool, ReduceMotion)
        SLATE_ATTRIBUTE(double, Now)
        SLATE_ARGUMENT(double, StartedAt)
        SLATE_ARGUMENT(float, InitialWash)
        SLATE_ARGUMENT(bool, OpaqueWarmPass)
        SLATE_ARGUMENT(TSharedPtr<const FSlateBrush>, PaperBrush)
        SLATE_ATTRIBUTE(TSharedPtr<const FSlateBrush>, FrozenSceneBrush)
        SLATE_EVENT(FFrontRoomsCaughtRetry, OnRetry)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void LiftCurtain(UGameViewportClient& Client, const FSoftObjectPath& RetryMap);
#if WITH_DEV_AUTOMATION_TESTS
    TOptional<FVector2D> RetryPositionForTest() const;
    UObject* FrozenResourceForTest() const;
    struct FRetryCurtainProof
    {
        UObject* FrozenResource = nullptr;
        TOptional<float> AlphaOnRetryMap;
    };
    static FRetryCurtainProof RetryCurtainForTest(const SWidget& Curtain);
    const FString& LocationForTest() const { return Location; }
#endif

    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override;
    FReply OnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent& Event) override;
    FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply OnTouchMoved(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply OnTouchEnded(const FGeometry& Geometry, const FPointerEvent& Event) override;
    void OnMouseCaptureLost(const FCaptureLostEvent&) override;

    // OS Back belongs to the handed-off modal while Caught. The same fresh-input guard still applies.
    FReply HandlePlatformBack();

protected:
    FVector2D ComputeDesiredSize(float) const override;
    void Tick(const FGeometry& Geometry, const double Time, const float Delta) override;
    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    struct FLayout
    {
        FCard Card;
        FVector2D PointsToSlate;
        FVector2D FramePoints;
        float ChipClearance = 0.f;
        float MenuWidth = 0.f;
    };
    struct FPointer
    {
        uint32 User = 0, Index = 0;
        bool bTouch = false;
        bool bStillOnChip = false;
    };

    FSummary Stats;
    FString Language, Title, Subtitle, Retry, Location;
    std::array<FString, 4> Labels;
    TAttribute<FDisplay> Display;
    TAttribute<EDevice> Device, GamepadDevice;
    TAttribute<bool> ReduceMotion;
    TAttribute<double> Now;
    TSharedPtr<const FSlateBrush> PaperBrush;
    TAttribute<TSharedPtr<const FSlateBrush>> FrozenSceneBrush;
    FFrontRoomsCaughtRetry OnRetry;
    TOptional<EDevice> LocalDevice;
    TOptional<FPointer> Pointer;
    double StartedAt = 0., ConfirmAt = -1.e6;
    float InitialWash = 0.f, EntryLead = 0.f, ChipScale = 1.f;
    bool bOpaqueWarmPass = false, bRetryAccepted = false, bClearanceSet = false, bCurtainForwarded = false;
    frontrooms::migration::caughtHandheld::RetryPress Press;
    frontrooms::migration::touchHud::Tween Clearance{0.f};

    double Clock() const;
    float Age() const;
    bool Reduced() const;
    EDevice ActiveDevice() const;
    EDevice ResolveGamepad() const;
    TOptional<FLayout> LayoutFor(const FGeometry& Geometry) const;
    bool Owns(const FPointerEvent& Event) const;
    FReply Begin(const FGeometry& Geometry, const FPointerEvent& Event);
    FReply Move(const FGeometry& Geometry, const FPointerEvent& Event);
    FReply End(const FGeometry& Geometry, const FPointerEvent& Event);
    FReply RequestRetry();
};
