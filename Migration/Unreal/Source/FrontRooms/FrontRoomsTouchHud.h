#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsPhoneCueSlate.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"
#include "../../../UnrealCore/FrontRoomsTouchHud.hpp"
#include "../../../UnrealCore/FrontRoomsStickHints.hpp"

class UFrontRoomsOfficeTerminalComponent;
class UFrontRoomsPhoneHintOverlaySubsystem;

FSlateFontInfo FrontRoomsTouchControlFont();
FSlateFontInfo FrontRoomsLocalizedControlFont(FStringView Language, float Points = 17.f);
FSlateFontInfo FrontRoomsLocalizedControlFontWithMiddleDot(FStringView Language, float Points = 17.f);
UTexture2D* FrontRoomsTouchMaskTexture(const frontrooms::migration::touchHud::Sprite& Raster);

struct FFrontRoomsTouchUsePresentation
{
    FText Verb;
    float Progress = 0.f;
    bool bHold = false, bRefused = false, bInspect = false, bPhoneBack = false;
    bool bLocalizedVerb = false;

    bool IsVisible() const { return !Verb.IsEmpty(); }
};

struct FFrontRoomsTouchHudFrame
{
    frontrooms::migration::touchHud::StateInput Controls;
    frontrooms::migration::stick_hints::Input StickHintInput;
    UFrontRoomsPhoneHintOverlaySubsystem* StickHintOwner = nullptr;
    bool bStickBodyDoors = false, bStickCaptions = false;
    FText UseVerb;
    FrontRoomsPhoneCueSlate::FFrame PhoneCues;
    TOptional<FVector2D> PhoneGroove;
    TOptional<FVector2D> LandingTextCentre;
    FText LandingTextLabel;
    TWeakObjectPtr<const UFrontRoomsOfficeTerminalComponent> ReadTerminal;
    bool bLandingTextOn = false;
    float PointScale = 1.f;
    float HudAlpha = 1.f;
    float OutsideInspect = 1.f;
    bool bInspect = false;
    bool bLocalizedVerb = false;
};

/** The owner's gameplay supplies the same layout and state it uses for hit testing. */
class SFrontRoomsTouchHud final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFrontRoomsTouchHud) {}
        SLATE_ARGUMENT(TSharedPtr<FrontRoomsPhoneCueSlate::FPainter>, PhoneCuePainter)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    void Present(const frontrooms::migration::touchGameplay::Layout& Layout, const FFrontRoomsTouchHudFrame& Frame);
    bool IsShowingActionPrompt() const { return HudAlpha > 0.f && PaintState.useAlpha > 0.f; }
    /** The share of the width at each side that is dark now, beside the picture of a terminal that is read on a phone. */
    float GetSurround() const;

#if WITH_DEV_AUTOMATION_TESTS
    float GetHudAlpha() const { return HudAlpha; }
    uint32 GetPaintCount() const { return PaintCount; }
    FVector2D FrameSizeForTest() const { return FramePoints; }
    TOptional<FVector2D> PhoneGrooveForTest() const { return PhoneGroove; }
    const FrontRoomsPhoneCueSlate::Cue::Chrome& PhoneCueChromeForTest() const { return PhoneCues.Chrome; }
    const frontrooms::migration::touchHud::Frame& GetPaintState() const { return PaintState; }
    const FText& GetUseVerb() const { return UseLabel; }
    const frontrooms::migration::stick_hints::Output& StickHintForTest() const { return StickHint; }
    const frontrooms::migration::stick_hints::Input& StickHintInputForTest() const { return StickHintInputSample; }
    const frontrooms::migration::stick_hints::Places& StickHintPlacesForTest() const { return StickHintPlacementSample; }
#endif

protected:
    FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
    int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    enum class EArt : uint8
    {
        BaseDisc, BaseRim, SlowDashed, SlowLit, RunDashed, RunLit, Thumb,
        UseDisc, UseRim, HoldTrack, HoldArc, RunButtonDisc, RunButtonRim, Count
    };

    struct FSprite
    {
        TStrongObjectPtr<UTexture2D> Texture;
        FSlateBrush Brush;
        FVector2D Origin = FVector2D::ZeroVector;
        FVector2D Size = FVector2D::ZeroVector;
    };

    std::array<FSprite, static_cast<std::size_t>(EArt::Count)> Sprites;
    frontrooms::migration::touchHud::Motion Motion;
    frontrooms::migration::touchHud::Frame PaintState;
    frontrooms::migration::stick_hints::State StickHintState;
    frontrooms::migration::stick_hints::Output StickHint;
#if WITH_DEV_AUTOMATION_TESTS
    frontrooms::migration::stick_hints::Input StickHintInputSample{};
    frontrooms::migration::stick_hints::Places StickHintPlacementSample{};
#endif
    std::array<FString, 5> StickHintWords;
    FSlateFontInfo StickHintFont;
    FString StickHintLanguage;
    bool bStickHintBodyDoors = false;
    void PresentStickHint(const frontrooms::migration::touchGameplay::Layout& Layout, const FFrontRoomsTouchHudFrame& Frame);
    frontrooms::migration::touchHud::Tween UseTextSwap{1.f};
    FText UseLabel, PreviousUseLabel;
    FrontRoomsPhoneCueSlate::FFrame PhoneCues;
    TSharedPtr<FrontRoomsPhoneCueSlate::FPainter> PhoneCuePainter;
    TOptional<FVector2D> PhoneGroove;
    TOptional<FVector2D> LandingTextCentre;
    FText LandingTextLabel;
    TWeakObjectPtr<const UFrontRoomsOfficeTerminalComponent> ReadTerminal;
    bool bLandingTextOn = false;
    FText RunLabel;
    FSlateFontInfo LabelFont, UseLabelFont, PreviousUseLabelFont, RunLabelFont;
    FString UseLabelLanguage, RunLabelLanguage;
    FVector2D FramePoints = FVector2D::ZeroVector;
    FVector2D Rest = FVector2D::ZeroVector, Run = FVector2D::ZeroVector, Use = FVector2D::ZeroVector;
    float ArtScale = 0.f, ArtDensity = 0.f, HudAlpha = 0.f, OutsideInspect = 0.f, LabelProgress = 1.f;
    bool bShowRunButton = false, bReduceMotion = false;
#if WITH_DEV_AUTOMATION_TESTS
    mutable uint32 PaintCount = 0;
#endif

    void BuildArt(float Scale, float Density);
    void SetArt(EArt Id, frontrooms::migration::touchHud::Sprite Raster, FVector2D Size);
};
