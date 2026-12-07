#include "FrontRoomsHandheldSettingsFrame.h"

#include "Brushes/SlateNoResource.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsHandheldSettingsPreview.h"
#include "FrontRoomsLanguagePreview.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchHud.h"
#include "Layout/Clipping.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"
#include "../../../UnrealCore/FrontRoomsHandheldSettingsLayout.hpp"

namespace FrontRoomsHandheldSettingsFrame
{
    namespace
    {
        namespace Model = frontrooms::migration::handheld_settings;
        constexpr float TabGlyphLift = 4.f;
        constexpr std::array<const TCHAR*, 4> Tabs = {TEXT("GRAPHICS"), TEXT("COMFORT"), TEXT("CONTROLS"), TEXT("ASSIST")};
        const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
        const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(14, 14, 13));

        class SHandheldListClip final : public SCompoundWidget
        {
        public:
            SLATE_BEGIN_ARGS(SHandheldListClip) {}
                SLATE_ATTRIBUTE(float, Gutter)
                SLATE_DEFAULT_SLOT(FArguments, Content)
            SLATE_END_ARGS()

            void Construct(const FArguments& Args)
            {
                Gutter = Args._Gutter;
                ChildSlot[Args._Content.Widget];
            }

            int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
                FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
            {
                // Keep the list's arrangement and touch area while giving the row decoration room to paint.
                const float Bleed = Gutter.Get(0.f);
                const auto Size = Geometry.GetLocalSize();
                const auto Clip = Geometry.MakeChild(Size + FVector2D(2.f * Bleed, 0.f),
                    FSlateLayoutTransform(FVector2D(-Bleed, 0.f)));
                const FSlateClippingZone Zone(Clip);
                Elements.PushClip(Zone);
                const int32 Painted = SCompoundWidget::OnPaint(Args, Geometry, Cull.IntersectionWith(Zone.GetBoundingBox()),
                    Elements, Layer, Style, bParentEnabled);
                Elements.PopClip();
                return Painted;
            }

        private:
            TAttribute<float> Gutter;
        };

        class SKeyline final : public SLeafWidget
        {
        public:
            SLATE_BEGIN_ARGS(SKeyline) {}
                SLATE_ATTRIBUTE(float, Weight)
            SLATE_END_ARGS()

            void Construct(const FArguments& Args)
            {
                Weight = Args._Weight;
                SetVisibility(EVisibility::HitTestInvisible);
            }

            FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

            int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
                int32 Layer, const FWidgetStyle& Style, bool) const override
            {
                const FVector2D Size = Geometry.GetLocalSize();
                const float Thickness = Weight.Get(1.f);
                const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
                const auto Color = Paper.CopyWithNewOpacity(.5f * Style.GetColorAndOpacityTint().A);
                const auto Line = [&](FVector2D At, FVector2D Extent)
                {
                    FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At)),
                        White, ESlateDrawEffect::None, Color);
                };
                if (Size.GetMin() > Thickness * 2.f)
                {
                    Line({}, {Size.X, Thickness});
                    Line({0.f, Size.Y - Thickness}, {Size.X, Thickness});
                    Line({0.f, Thickness}, {Thickness, Size.Y - Thickness * 2.f});
                    Line({Size.X - Thickness, Thickness}, {Thickness, Size.Y - Thickness * 2.f});
                }
                return Layer + 1;
            }

        private:
            TAttribute<float> Weight;
        };

        FText Local(const TCHAR* English)
        {
            return FText::FromString(FrontRoomsPhoneText::Translate(English, FrontRoomsPhoneText::Language()));
        }

        const FButtonStyle& QuietButton()
        {
            static const FButtonStyle Style = []()
            {
                FSlateNoResource Blank;
                return FButtonStyle().SetNormal(Blank).SetHovered(Blank).SetPressed(Blank).SetDisabled(Blank)
                    .SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
            }();
            return Style;
        }

        FrontRoomsTouchDisplay::FViewport PlayerDisplay(const APlayerController& Player)
        {
            int32 Width = 0, Height = 0;
            Player.GetViewportSize(Width, Height);
            return FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
        }

        bool HasPictureColumn(const FrontRoomsTouchDisplay::FViewport& Display)
        {
            return Display.IsLarge() && Display.Points.X >= 716.;
        }

        struct FFrameState
        {
            TWeakObjectPtr<APlayerController> Player;
            TWeakPtr<SWidget> Canvas;
            mutable uint64 Frame = MAX_uint64;
            mutable FVector2D Scale{1.f, 1.f};
            mutable Model::Layout Layout;
            mutable float PictureHeight = 0.f;

            bool External() const
            {
                const auto* Campaign = Cast<AFrontRoomsCampaignController>(Player.Get());
                return Campaign && !Campaign->UsesHandsetTouchLayout();
            }

            FSlateFontInfo Font(float Points) const
            {
                return FrontRoomsLocalizedControlFont(FrontRoomsPhoneText::Language(), Points * .75f * float(Scale.Y));
            }

            FSlateFontInfo PromptFont() const
            {
                static const auto Plex = []() -> TSharedPtr<const FCompositeFont>
                {
                    const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts/IBMPlexMono-Regular.ttf");
                    if (!FPaths::FileExists(Path)) return nullptr;
                    return MakeShared<FCompositeFont>(NAME_None, FPaths::ConvertRelativePathToFull(Path),
                        EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
                }();
                const float PointSize = 11.f * .75f * float(Scale.Y);
                return Plex ? FSlateFontInfo(Plex, PointSize) : FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), PointSize);
            }

            void Read() const
            {
                if (Frame == GFrameCounter) return;
                Frame = GFrameCounter;
                const auto* PC = Player.Get();
                if (!PC) return;
                const auto Display = PlayerDisplay(*PC);
                if (Display.Points.GetMin() <= 0.) return;
                const auto* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
                const auto* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
                const auto Widget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
                const auto Layer = Canvas.Pin();
                const auto LayerSize = Layer ? Layer->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
                const auto Geometry = LayerSize.GetMin() > 0. ? LayerSize :
                    Widget ? Widget->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
                Scale = (Geometry.GetMin() > 0. ? Geometry : Display.Points * Display.PixelsPerPoint) / Display.Points;
                TArray<Model::Rect, TInlineAllocator<FrontRoomsTouchDisplay::MaxRegions + 1>> Cutouts;
                for (const auto& Cut : Display.Cutouts)
                    Cutouts.Add({Cut.X, float(Display.Points.Y) - Cut.W, Cut.Z - Cut.X, Cut.W - Cut.Y});
                const Model::Display Shape{
                    float(Display.Points.X), float(Display.Points.Y), Display.Insets.Top, Display.Insets.Bottom,
                    {Display.CornerPoints.X, Display.CornerPoints.Y, Display.CornerPoints.Z, Display.CornerPoints.W},
                    std::span(Cutouts.GetData(), static_cast<size_t>(Cutouts.Num()))
                };
                const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
                const auto Letter = [&](const TCHAR* Text)
                {
                    return FMath::CeilToFloat(Measure->Measure(Local(Text), Font(Model::TabSize)).X / Scale.X);
                };
                std::array<float, 4> Widths{};
                for (size_t I = 0; I < Tabs.size(); ++I) Widths[I] = Letter(Tabs[I]);
                const bool bEnglish = FrontRoomsPhoneText::Language() == TEXT("en");
                Layout = Model::Arrange(Shape, Letter(TEXT("SETTINGS")), Widths,
                    bEnglish ? 82.f : FMath::Max(82.f, Letter(TEXT("END RUN")) + 26.f),
                    bEnglish ? 75.f : FMath::Max(75.f, Letter(TEXT("RESUME")) + 26.f), External(), HasPictureColumn(Display));
                auto& Picture = Layout.preview;
                Picture.y += 8.f;
                PictureHeight = FMath::RoundToFloat(Picture.w * Display.Points.Y / Display.Points.X);
                if (Picture.w > 0.f)
                {
                    const auto Clear = Model::ClearHeader(Shape, {Picture.x, Picture.y, Picture.w, PictureHeight + 36.f});
                    Picture.x = Clear.x;
                }
                Picture.h = PictureHeight + 20.f;
            }

            FMargin Bounds(const Model::Rect& R) const
            {
                return {float(Scale.X) * R.x, float(Scale.Y) * R.y, float(Scale.X) * R.w, float(Scale.Y) * R.h};
            }

            Model::Rect Header() const
            {
                const float Left = Layout.showsHeading ? Layout.heading.x : Layout.tabs.front().x;
                const auto& Last = Layout.tabs.back();
                return {Left, Layout.sheet.y + Model::ButtonY, Last.x + Last.w - Left, Model::ButtonHeight};
            }

            Model::Rect Actions() const
            {
                return {Layout.endRun.x, Layout.resume.y, Layout.resume.x + Layout.resume.w - Layout.endRun.x, Layout.resume.h};
            }

            FMargin Relative(Model::Rect R, const Model::Rect& Parent) const
            {
                R.x -= Parent.x;
                R.y -= Parent.y;
                return Bounds(R);
            }

            FText PromptWords() const
            {
                using EDevice = FrontRoomsTitleControlsLegend::EInputDevice;
                const auto* Campaign = Player.Get();
                const auto* LocalPlayer = Campaign ? Campaign->GetLocalPlayer() : nullptr;
                const auto* Devices = UInputDeviceSubsystem::Get();
                const bool bPad = LocalPlayer && Devices &&
                    Devices->GetMostRecentlyUsedHardwareDevice(LocalPlayer->GetPlatformUserId()).PrimaryDeviceType ==
                    EHardwareDevicePrimaryType::Gamepad;
                const auto Device = FrontRoomsTitleDevice(Campaign,
                    bPad ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse);
                const auto Res = Local(TEXT("RESUME")).ToString(), Group = Local(TEXT("TAB")).ToString();
                if (Device == EDevice::KeyboardMouse)
                    return FText::FromString(FString::Printf(TEXT("ESC  %s    Q / E  %s"), *Res, *Group));
                const bool bSony = Device == EDevice::PlayStation;
                const bool bNintendo = Device == EDevice::Nintendo;
                const auto TabButtons = bSony ? TEXT("L1 / R1") : bNintendo ? TEXT("L / R") : TEXT("LB / RB");
                return FText::FromString(FString::Printf(TEXT("%s  %s    %s  %s"),
                    bSony ? TEXT("CIRCLE") : TEXT("B"), *Res, TabButtons, *Group));
            }
        };

        TSharedRef<SWidget> Action(const TSharedRef<FFrameState>& State, const TCHAR* Name, FSimpleDelegate Click)
        {
            return SNew(SButton).ButtonStyle(&QuietButton()).ContentPadding(0)
                .HAlign(HAlign_Fill).VAlign(VAlign_Fill)
                .OnClicked_Lambda([Click] { Click.ExecuteIfBound(); return FReply::Handled(); })
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()[SNew(SKeyline).Weight_Lambda([State] { State->Read(); return float(State->Scale.Y); })]
                    + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [
                        SNew(STextBlock).Text_Lambda([Name] { return Local(Name); })
                            .Font_Lambda([State] { State->Read(); return State->Font(Model::TabSize); })
                            .ColorAndOpacity(Paper)
                    ]
                ];
        }
    }

    bool WantsHandheldPreview(const APlayerController& Player)
    {
        return HasPictureColumn(PlayerDisplay(Player));
    }

    FFrame Make(APlayerController& Player, const TSharedRef<SWidget>& Rows, TFunction<int32()> ReadTab,
        TFunction<void(int32)> SelectTab, FSimpleDelegate EndRun, FSimpleDelegate Resume, FSimpleDelegate OnPreview, FPreviews Previews)
    {
        const auto State = MakeShared<FFrameState>();
        State->Player = &Player;
        auto Root = SNew(SConstraintCanvas).Visibility(EVisibility::SelfHitTestInvisible).Tag(TEXT("FrontRooms.Pause.HandheldCanvas"));
        State->Canvas = Root;
        auto Header = SNew(SConstraintCanvas).Visibility(EVisibility::SelfHitTestInvisible).Tag(TEXT("FrontRooms.Pause.Frame.Tabs"));
        auto Actions = SNew(SConstraintCanvas).Visibility(EVisibility::SelfHitTestInvisible).Tag(TEXT("FrontRooms.Pause.Frame.Footer"));
        auto Sheet = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(Ink.CopyWithNewOpacity(.88f)).Padding(0).Visibility(EVisibility::HitTestInvisible);
        const auto Body = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("NoBrush")))
            .Padding_Lambda([State] { State->Read(); return FMargin(0.f, 0.f, 0.f, float(State->Scale.Y) * State->Layout.listBottomPadding); })
            [
                SNew(SHandheldListClip).Gutter_Lambda([State]
                {
                    State->Read();
                    return float(State->Scale.X) * Model::ListClipGutter;
                })[Rows]
            ];

        Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Bounds(State->Layout.sheet); })[Sheet];
        Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Bounds(State->Layout.list); })[Body];
        const auto* LocalPlayer = Player.GetLocalPlayer();
        auto* Client = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
        auto* World = Player.GetWorld();
        TFunction<void(float)> SetPhoneColumnOpacity;
        if (Client && World)
        {
            const auto PhoneState = TAttribute<TOptional<FrontRoomsSettingsPhonePreview::FState>>::CreateLambda([State, Previews]
            {
                State->Read();
                return State->Layout.preview.w > 0.f ? Previews.Phone.Get({}) : TOptional<FrontRoomsSettingsPhonePreview::FState>();
            });
            const auto Language = TAttribute<FString>::CreateLambda([State, Previews]
            {
                State->Read();
                return State->Layout.preview.w > 0.f ? Previews.Language.Get(FString()) : FString();
            });
            TSharedPtr<SOverlay> PictureColumn;
            Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Bounds(State->Layout.preview); })
            [
                SAssignNew(PictureColumn, SOverlay).Tag(TEXT("FrontRooms.Pause.Frame.HandheldPictureColumn"))
                    .Visibility(EVisibility::SelfHitTestInvisible)
                + SOverlay::Slot()
                [
                    FrontRoomsHandheldSettingsPreview::Create(*Client, *World,
                        TAttribute<bool>::CreateLambda([State, ReadTab, PhoneState]
                        {
                            State->Read();
                            return State->Layout.preview.w > 0.f && (ReadTab() == 0 || PhoneState.Get().IsSet());
                        }),
                        TAttribute<FVector2D>::CreateLambda([State] { State->Read(); return State->Scale; }),
                        TAttribute<float>::CreateLambda([State] { State->Read(); return State->PictureHeight; }),
                        MoveTemp(OnPreview), TAttribute<bool>::CreateLambda([ReadTab] { return ReadTab() == 0; }))
                ]
                + SOverlay::Slot()
                [
                    FrontRoomsSettingsPhonePreview::Create(Player, PhoneState, TAttribute<FVector2D>::CreateLambda([State]
                    {
                        State->Read();
                        return State->Scale * FVector2D(State->Layout.preview.w, State->PictureHeight);
                    }))
                ]
            ];
            SetPhoneColumnOpacity = [PictureColumn, PhoneState, ReadTab](float Opacity)
            {
                const bool bShowsPhone = ReadTab() != 0 && PhoneState.Get().IsSet();
                PictureColumn->SetRenderOpacity(bShowsPhone ? Opacity : 1.f);
                PictureColumn->SetVisibility(bShowsPhone && Opacity <= .001f
                    ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible);
            };
            Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State]
            {
                State->Read();
                auto Reserve = State->Layout.preview;
                Reserve.h = State->Layout.list.h;
                return State->Bounds(Reserve);
            })
            [
                FrontRoomsLanguagePreview::Create(Language,
                    TAttribute<float>::CreateLambda([State] { State->Read(); return State->Layout.preview.w * float(State->Scale.X); }),
                    TAttribute<float>::CreateLambda([State] { State->Read(); return State->Layout.list.h * float(State->Scale.Y); }))
            ];
        }
        Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Bounds(State->Header()); }).ZOrder(1.f)[Header];
        Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Bounds(State->Actions()); }).ZOrder(1.f)[Actions];

        Header->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Relative(State->Layout.heading, State->Header()); })
        [
            SNew(STextBlock).Text_Lambda([] { return Local(TEXT("SETTINGS")); })
                .Font_Lambda([State] { State->Read(); return State->Font(Model::TabSize); })
                .RenderTransform_Lambda([State]
                {
                    State->Read();
                    return FSlateRenderTransform(FVector2D(0.f, -TabGlyphLift * State->Scale.Y));
                })
                .ColorAndOpacity(Paper)
                .Visibility_Lambda([State]
                {
                    State->Read();
                    return State->Layout.showsHeading ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                })
        ];
        for (size_t Index = 0; Index < Tabs.size(); ++Index)
        {
            Header->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State, Index] { State->Read(); return State->Relative(State->Layout.tabs[Index], State->Header()); })
            [
                SNew(SButton).ButtonStyle(&QuietButton()).ContentPadding(0)
                    .HAlign(HAlign_Center).VAlign(VAlign_Center)
                    .OnClicked_Lambda([ReadTab, SelectTab, Index]
                    {
                        if (ReadTab() != int32(Index)) SelectTab(int32(Index));
                        return FReply::Handled();
                    })
                    [
                        SNew(STextBlock).Text_Lambda([Index] { return Local(Tabs[Index]); })
                            .Font_Lambda([State] { State->Read(); return State->Font(Model::TabSize); })
                            .RenderTransform_Lambda([State]
                            {
                                State->Read();
                                return FSlateRenderTransform(FVector2D(0.f, -TabGlyphLift * State->Scale.Y));
                            })
                            .ColorAndOpacity_Lambda([ReadTab, Index]
                            {
                                return FSlateColor(Paper.CopyWithNewOpacity(ReadTab() == int32(Index) ? 1.f : .6f));
                            })
                    ]
            ];
            Header->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State, Index]
            {
                State->Read();
                Model::Rect Rule = State->Layout.tabs[Index];
                Rule.y += Model::TabHeight + 3.f;
                Rule.h = Model::TabRuleHeight;
                return State->Relative(Rule, State->Header());
            })
            [
                SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(Paper)
                    .Visibility_Lambda([ReadTab, Index]
                    {
                        return ReadTab() == int32(Index) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                    })
            ];
        }
        Actions->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Relative(State->Layout.endRun, State->Actions()); })
            [Action(State, TEXT("END RUN"), MoveTemp(EndRun))];
        Actions->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); return State->Relative(State->Layout.resume, State->Actions()); })
            [Action(State, TEXT("RESUME"), MoveTemp(Resume))];
        TSharedPtr<STextBlock> Prompt;
        Root->AddSlot().Alignment(FVector2D::ZeroVector).Offset_Lambda([State] { State->Read(); auto R = State->Layout.prompt; R.y += 12.f; return State->Bounds(R); })
        [
            SAssignNew(Prompt, STextBlock).Tag(TEXT("FrontRooms.Pause.HandheldGuide"))
                .Text_Lambda([State] { return State->PromptWords(); })
                .Font_Lambda([State] { State->Read(); return State->PromptFont(); })
                .ColorAndOpacity(Paper)
                .Visibility_Lambda([State] { return State->External() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
        ];
        return {Root, Sheet, Header, Actions, Prompt, MoveTemp(SetPhoneColumnOpacity)};
    }
}
