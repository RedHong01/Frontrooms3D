#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsDesktopSettingsPrompt.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/UserInterfaceSettings.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchHud.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontRoomsDesktopSettingsFrame
{
    namespace
    {
        const FVector2D Reference(1920., 1080.);
        constexpr float Margin = 72.f;
        constexpr float ListTop = 256.f;
        constexpr float ControlsBottom = 96.f;
        constexpr float DetailWidth = 576.f;
        constexpr float DetailHeight = 324.f;
        const FLinearColor Paper(FColor(244, 241, 232));


        FVector2D ViewportSize(const APlayerController* Player)
        {
            const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
            const auto* Client = Local ? Local->ViewportClient.Get() : nullptr;
            if (const auto View = Client ? Client->GetGameViewportWidget() : nullptr)
            {
                const auto Size = View->GetCachedGeometry().GetLocalSize();
                if (Size.X > 0. && Size.Y > 0.) return Size;
            }
            return Reference;
        }

        float UnityScale(FVector2D Size)
        {
            return float(FMath::Sqrt((Size.X / Reference.X) * (Size.Y / Reference.Y)));
        }

        /**
         * The engine has scaled its whole interface for the picture's shorter side already. The rest of the original's scale comes
         * on top: nothing at 16 to 9, a little on wider and on taller pictures.
         */
        float PageScale(const APlayerController* Player)
        {
            const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
            const auto* Client = Local ? Local->ViewportClient.Get() : nullptr;
            const FIntPoint Pixels = Client && Client->Viewport ? Client->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
            if (Pixels.GetMin() <= 0) return 1.f;
            return UnityScale(FVector2D(Pixels)) / GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(Pixels);
        }

        FSlateFontInfo DisplayFont(float Pixels)
        {
            return FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), Pixels * .75f);
        }

        FText Localize(const FText& Text)
        {
            return FText::FromString(FrontRoomsPhoneText::Translate(Text.ToString(), FrontRoomsPhoneText::Language()));
        }

        float WordWidth(const FText& Text, float Pixels)
        {
            const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            return FMath::CeilToFloat(Measure->Measure(Text, DisplayFont(Pixels)).X);
        }

        const FButtonStyle& PlainButton()
        {
            return FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("NoBorder"));
        }

        TSharedRef<SWidget> TabChip(APlayerController& Player, bool bPrevious, FOnClicked OnClick)
        {
            const auto Weak = TWeakObjectPtr<const APlayerController>(&Player);
            return SNew(SBox).WidthOverride_Lambda([Weak]
                { return FrontRoomsDesktopSettingsPrompt::TabWidth(Weak.Get()); }).HeightOverride(24.f)
            [
                SNew(SButton).ButtonStyle(&PlainButton()).ContentPadding(0.f).OnClicked(MoveTemp(OnClick))
                    .HAlign(HAlign_Fill).VAlign(VAlign_Fill)
                [
                    FrontRoomsDesktopSettingsPrompt::CreateTab(Player, bPrevious)
                ]
            ];
        }
    }

    FVector2D LogicalSize(const APlayerController* Player)
    {
        const auto Size = ViewportSize(Player);
        return Size / UnityScale(Size);
    }

    FVector2D ControlBoardArea(const APlayerController* Player)
    {
        const auto Size = LogicalSize(Player);
        return {FMath::Max(1., Size.X - 2. * Margin), FMath::Max(200., Size.Y - ListTop - ControlsBottom)};
    }

    float ListWidth(const APlayerController* Player)
    {
        return float(FMath::Clamp(LogicalSize(Player).X - 2. * Margin - DetailWidth - 96., 640., 1026.));
    }

    float SlatePaperOpacity(float LinearOpacity)
    {
        // The Unity canvas blends in linear space. Slate composites these lines over the SDR glass image.
        constexpr float Glass = .11f;
        constexpr float White = 244.f / 255.f;
        const float LinearGlass = FMath::Pow((Glass + .055f) / 1.055f, 2.4f);
        const float LinearWhite = FMath::Pow((White + .055f) / 1.055f, 2.4f);
        const float Source = FMath::Lerp(LinearGlass, LinearWhite, FMath::Clamp(LinearOpacity, 0.f, 1.f));
        const float Encoded = 1.055f * FMath::Pow(Source, 1.f / 2.4f) - .055f;
        return FMath::Clamp((Encoded - Glass) / (White - Glass), 0.f, 1.f);
    }

    TSharedRef<SWidget> MakeTabs(APlayerController& Player, TConstArrayView<FText> Names,
        TAttribute<int32> Selection, TFunction<void(int32)> Pick)
    {
        const auto Bar = SNew(SHorizontalBox).Tag(TEXT("FrontRooms.Pause.Frame.Tabs"));
        if (Names.IsEmpty()) return Bar;
        const int32 Count = Names.Num();
        const auto Change = [Selection, Count, Pick](int32 Side)
        {
            Pick((Selection.Get() + Side + Count) % Count);
            return FReply::Handled();
        };
        Bar->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 5.f, 24.f, 0.f)
        [
            TabChip(Player, true, FOnClicked::CreateLambda([Change] { return Change(-1); }))
        ];
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const auto Word = [Name = Names[Index]] { return Localize(Name); };
            const auto Active = [Selection, Index] { return Selection.Get() == Index; };
            Bar->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 0.f, 40.f, 0.f)
            [
                SNew(SBox).WidthOverride_Lambda([Word] { return WordWidth(Word(), 20.f) + 2.f; }).HeightOverride(30.f)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot().VAlign(VAlign_Top)
                    [
                        SNew(SButton).ButtonStyle(&PlainButton()).ContentPadding(0.f)
                            .HAlign(HAlign_Left).VAlign(VAlign_Top)
                            .OnClicked_Lambda([Pick, Index, Active]
                            {
                                if (!Active()) Pick(Index);
                                return FReply::Handled();
                            })
                        [
                            SNew(STextBlock).Text_Lambda(Word).Font_Lambda([] { return DisplayFont(20.f); })
                                .ColorAndOpacity_Lambda([Active] { return Paper.CopyWithNewOpacity(Active() ? 1.f : .6f); })
                        ]
                    ]
                    + SOverlay::Slot().VAlign(VAlign_Bottom)
                    [
                        SNew(SBox).HeightOverride(2.f).Visibility(EVisibility::HitTestInvisible)
                        [
                            SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                                .ColorAndOpacity_Lambda([Active] { return Paper.CopyWithNewOpacity(Active() ? 1.f : 0.f); })
                        ]
                    ]
                ]
            ];
        }
        Bar->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 5.f, 0.f, 0.f)
        [
            TabChip(Player, false, FOnClicked::CreateLambda([Change] { return Change(1); }))
        ];
        return Bar;
    }

    float KeylineWidth(const FText& WidthText)
    {
        return FMath::Max(64.f, WordWidth(WidthText, 20.f) + 26.f);
    }

    TSharedRef<SWidget> KeylineButton(TAttribute<FText> Text, FOnClicked Click,
        TAttribute<FText> WidthText, TAttribute<float> WordOpacity, bool bFocusable,
        TSharedPtr<SButton>* CornerButton, FName ButtonTag, TAttribute<float> EdgeOpacity)
    {
        const auto Button = SNew(SButton).Tag(ButtonTag).ButtonStyle(&PlainButton()).ContentPadding(0.f)
            .IsFocusable(bFocusable).OnClicked(MoveTemp(Click)).HAlign(HAlign_Fill).VAlign(VAlign_Fill);
        if (CornerButton) *CornerButton = Button;
        const auto IsCornerFocused = [Target = CornerButton ? TWeakPtr<SButton>(Button) : TWeakPtr<SButton>()]
        {
            const auto Current = Target.Pin();
            return Current && Current->HasAnyUserFocus().IsSet();
        };
        const auto Edge = [EdgeOpacity]()
        {
            return SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).Visibility(EVisibility::HitTestInvisible)
                .ColorAndOpacity_Lambda([EdgeOpacity]
                {
                    return Paper.CopyWithNewOpacity(SlatePaperOpacity(.5f * EdgeOpacity.Get()));
                });
        };
        Button->SetContent(
            SNew(SOverlay)
            + SOverlay::Slot()
            [
                SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                    .ColorAndOpacity(FLinearColor(FColor(244, 223, 59)))
                    .Visibility_Lambda([IsCornerFocused] { return IsCornerFocused() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            ]
            + SOverlay::Slot().VAlign(VAlign_Top)[SNew(SBox).HeightOverride(1.f)[Edge()]]
            + SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(1.f)[Edge()]]
            + SOverlay::Slot().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(1.f)[Edge()]]
            + SOverlay::Slot().HAlign(HAlign_Right)[SNew(SBox).WidthOverride(1.f)[Edge()]]
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                SNew(STextBlock).Text(Text).Font_Lambda([] { return DisplayFont(20.f); })
                    .ColorAndOpacity_Lambda([WordOpacity, IsCornerFocused]
                    {
                        return IsCornerFocused() ? FLinearColor(FColor(17, 17, 17)) :
                            Paper.CopyWithNewOpacity(SlatePaperOpacity(WordOpacity.Get()));
                    })
            ]);
        return SNew(SBox).WidthOverride_Lambda([Text, WidthText]
        {
            return KeylineWidth(WidthText.Get(Text.Get()));
        }).HeightOverride(38.f)[Button];
    }

    TSharedRef<SWidget> Make(APlayerController& Player, TAttribute<bool> Controls,
        TSharedRef<SWidget> Tabs, TSharedRef<SWidget> Rows, TSharedRef<SWidget> Footer,
        TSharedPtr<SWidget> RightColumn, TSharedPtr<SWidget> PromptStrip, TAttribute<bool> TallRightColumn)
    {
        const auto Weak = TWeakObjectPtr<const APlayerController>(&Player);
        auto Canvas = SNew(SConstraintCanvas).Tag(TEXT("FrontRooms.Pause.DesktopSheet"))
            + SConstraintCanvas::Slot().Anchors(FAnchors(0.f, 0.f)).Alignment(FVector2D::ZeroVector)
                // Bayon ink extends below Unity's unclipped 96px title rect.
                .Offset(FMargin(Margin, 56.f, 900.f, 116.f))
            [
                SNew(STextBlock).Tag(TEXT("FrontRooms.Pause.Frame.Title")).Visibility(EVisibility::HitTestInvisible)
                    .Text_Lambda([] { return Localize(FText::FromString(TEXT("SETTINGS"))); })
                    .Font_Lambda([] { return DisplayFont(88.f); })
                    .ColorAndOpacity_Lambda([Tabs] { return Paper.CopyWithNewOpacity(Tabs->GetRenderOpacity()); })
            ]
            + SConstraintCanvas::Slot().Anchors(FAnchors(0.f, 0.f)).Alignment(FVector2D::ZeroVector)
                .Offset(FMargin(Margin, 184.f, 1200.f, 40.f))
            [
                Tabs
            ]
            + SConstraintCanvas::Slot().Anchors(FAnchors(0.f, 0.f, 1.f, 0.f)).Alignment(FVector2D::ZeroVector)
                .Offset(FMargin(Margin, 232.f, Margin, 1.f))
            [
                SNew(SImage).Tag(TEXT("FrontRooms.Pause.Frame.Rule")).Visibility(EVisibility::HitTestInvisible)
                    .Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
                    .ColorAndOpacity_Lambda([Tabs] { return Paper.CopyWithNewOpacity(SlatePaperOpacity(.16f * Tabs->GetRenderOpacity())); })
            ]
            + SConstraintCanvas::Slot().Anchors(FAnchors(0.f, 0.f)).Alignment(FVector2D::ZeroVector)
                .Offset_Lambda([Weak, Controls]
                {
                    const float Width = ListWidth(Weak.Get());
                    const bool bControls = Controls.Get();
                    const auto Area = bControls ? ControlBoardArea(Weak.Get()) : FVector2D(Width,
                        FMath::Max(200., LogicalSize(Weak.Get()).Y - ListTop - 120.f));
                    return FMargin(Margin, ListTop, FMath::Max(Width, float(Area.X)) + 24.f, float(Area.Y));
                })
            [
                Rows
            ]
            + SConstraintCanvas::Slot().Anchors(FAnchors(1.f, 1.f)).Alignment(FVector2D(1.f, 1.f))
                .Offset(FMargin(-Margin, -56.f, 0.f, 0.f)).AutoSize(true)
            [
                Footer
            ];
        if (PromptStrip)
        {
            Canvas->AddSlot().Anchors(FAnchors(0.f, 1.f)).Alignment(FVector2D(0., 1.))
                .Offset_Lambda([Weak, Footer]
                {
                    const float Width = float(LogicalSize(Weak.Get()).X) - 2.f * Margin -
                        float(Footer->GetDesiredSize().X) - 48.f;
                    return FMargin(Margin, -63.f, FMath::Max(0.f, Width), 24.f);
                })
            [
                PromptStrip.ToSharedRef()
            ];
        }
        if (RightColumn)
        {
            Canvas->AddSlot().Anchors(FAnchors(1.f, 0.f)).Alignment(FVector2D::ZeroVector)
                .Offset_Lambda([Weak, TallRightColumn]
                {
                    const float Available = float(LogicalSize(Weak.Get()).Y) - ListTop - 94.f;
                    const float Height = TallRightColumn.Get(false) ? FMath::Max(120.f, Available - 12.f) :
                        FMath::Clamp(Available - 36.f, 120.f, DetailHeight) + 32.f;
                    return FMargin(-Margin - DetailWidth, ListTop, DetailWidth, Height);
                })
            [
                RightColumn.ToSharedRef()
            ];
        }
        return SNew(SDPIScaler).DPIScale_Lambda([Weak] { return PageScale(Weak.Get()); })[Canvas];
    }
}
