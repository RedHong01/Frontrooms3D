#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "../../../UnrealCore/FrontRoomsControlsBoard.hpp"

namespace FrontRoomsControlsSlate
{
    namespace Model = frontrooms::migration::controls_board;

    enum class ECapture : uint8 { Idle, Listening, Asking };

    struct FView
    {
        Model::Deck Deck = Model::Deck::KeyboardMouse;
        Model::Pad Pad = Model::Pad::Xbox;
        Model::Keyboard Keyboard = Model::Keyboard::PC;
        FString Language = TEXT("en");
        float MapScale = Model::DesktopScale;
        bool bShowNotes = true;
        bool bOnlyBoundCallouts = false; // Live read-only profile: omit actions with no runtime control.
        bool bTapToBreak = false;
        bool bBodyDoors = false;
        TOptional<Model::Row> Selected; // First source row when absent.
        ECapture Capture = ECapture::Idle;
        int32 CaptureStep = 0;
        FString AskedControl; // Canonical path, used to outline the proposed swap target.
        FString AskedAction; // Localized owner name supplied by the host.
        FString FlashNote; // Already localized if present.
    };

    struct FMotion
    {
        float OpenSeconds = .62f;
        float ListeningSeconds = 0.f;
        float Opacity = 1.f;
        bool bReducedMotion = false;
    };

    struct FSelectedCopy
    {
        FString Title, Note, Explanation, FixedNote;
        FVector2D TitleSize = FVector2D::ZeroVector;
    };

    class SFrontRoomsControlsBoard final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFrontRoomsControlsBoard) {}
        SLATE_END_ARGS()

        SFrontRoomsControlsBoard();
        ~SFrontRoomsControlsBoard() override;
        void Construct(const FArguments&);

        // Call on presentation changes. The input strings, including path and OS keycap views, are only read here.
        void SetBoard(const FView& View, Model::InputView Input);
        // Call from the settings timeline. This updates paint without remeasuring labels or preparing masks.
        void SetMotion(const FMotion& Motion);
        const FSelectedCopy& GetSelectedCopy() const;
        TOptional<Model::Row> GetSelectedRow() const;
        TOptional<Model::Row> StepSelection(int32 Direction) const;
        TOptional<Model::Row> HitTestBoard(FVector2D LocalPosition) const;

        virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
        virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&,
            FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;

    private:
        struct FState;
        TUniquePtr<FState> State;
        FMotion Motion;
    };
}
