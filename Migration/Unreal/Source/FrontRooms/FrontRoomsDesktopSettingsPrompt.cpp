#include "FrontRoomsDesktopSettingsPrompt.h"

#include "FrontRoomsDesktopSettingsFrame.h"
#include "FrontRoomsDesktopKeyboardProfile.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsTouchDisplay.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/LocalPlayer.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
    FSlateFontInfo PromptFont(FStringView Language = TEXTVIEW("en"))
    {
        const TCHAR* Face = TEXT("IBMPlexMono-Regular.ttf");
        if (Language == TEXTVIEW("zh-Hans")) Face = TEXT("NotoSansSC-Regular.ttf");
        else if (Language == TEXTVIEW("zh-Hant")) Face = TEXT("NotoSansTC-Regular.otf");
        else if (Language == TEXTVIEW("ja")) Face = TEXT("NotoSansJP-Regular.otf");
        else if (Language == TEXTVIEW("ko")) Face = TEXT("NotoSansKR-Regular.otf");
        constexpr float Points = 13.f * 72.f / 96.f;
        static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
        if (const auto* Cached = Fonts.Find(Face)) return FSlateFontInfo(*Cached, Points);
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / Face;
        if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Points);
        const auto Loaded = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
        Fonts.Add(Face, Loaded);
        return FSlateFontInfo(Loaded, Points);
    }

    struct FPromptWords
    {
        FString Before;
        FString After;
    };

    FPromptWords PromptWords(FStringView Role, FStringView Language)
    {
        FString English(TEXT("{0}  "));
        English.AppendChars(Role.GetData(), Role.Len());
        const FString Localized = FrontRoomsPhoneText::Translate(English, Language);
        const int32 Marker = Localized.Find(TEXT("{0}"), ESearchCase::CaseSensitive);
        if (Marker == INDEX_NONE) return {{}, Localized.TrimStartAndEnd()};
        return {Localized.Left(Marker).TrimStartAndEnd(), Localized.Mid(Marker + 3).TrimStartAndEnd()};
    }

    FString CaptureHint(bool bPad, FStringView Language)
    {
        if (bPad) return FrontRoomsPhoneText::Translate(TEXTVIEW("PRESS A BUTTON"), Language).TrimStartAndEnd();
        const FString Localized = FrontRoomsPhoneText::Translate(TEXTVIEW("PRESS A KEY OR A MOUSE BUTTON     ESC  CANCEL"), Language);
        const int32 Gap = Localized.Find(TEXT("     "), ESearchCase::CaseSensitive);
        return (Gap > 0 ? Localized.Left(Gap) : Localized).TrimStartAndEnd();
    }

    struct FPromptKeys
    {
        FString Confirm = TEXT("ENTER");
        FString Back = TEXT("ESC");
        FString Previous = TEXT("Q");
        FString Next = TEXT("E");
        FString Reset = TEXT("BACKSPACE");
        FString Preview = TEXT("SPACE");
        bool bPad = false;
    };

    FPromptKeys PromptKeys(const APlayerController* Player)
    {
        const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
        const auto* Devices = UInputDeviceSubsystem::Get();
        if (!Local || !Devices || Devices->GetMostRecentlyUsedHardwareDevice(Local->GetPlatformUserId()).PrimaryDeviceType !=
            EHardwareDevicePrimaryType::Gamepad) return {};

        using EDevice = FrontRoomsTitleControlsLegend::EInputDevice;
        switch (FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad))
        {
        case EDevice::PlayStation:
            return {TEXT("✕"), TEXT("○"), TEXT("L1"), TEXT("R1"), TEXT("□"), TEXT("△"), true};
        case EDevice::Nintendo:
            return {TEXT("A"), TEXT("B"), TEXT("L"), TEXT("R"), TEXT("Y"), TEXT("X"), true};
        default:
            return {TEXT("A"), TEXT("B"), TEXT("LB"), TEXT("RB"), TEXT("X"), TEXT("Y"), true};
        }
    }

    enum class EPromptGlyph : uint8
    {
        Keycap,
        Face,
        ShoulderPair,
        DPadVertical,
        DPadHorizontal,
        DPadBoth,
        Menu
    };

    class FTabPress final : public IInputProcessor
    {
    public:
        FTabPress(uint32 InUser, FKey InKeyboard, FKey InShoulder)
            : User(InUser), Keyboard(InKeyboard), Shoulder(InShoulder)
        {}

        void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
        void Reset(bool) { KeyboardPress = {}; ShoulderPress = {}; }

        bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            if (auto* Press = Find(Event); Press && !Event.IsRepeat() && !Press->bDown)
            {
                Press->bDown = true;
                Press->At = FPlatformTime::Seconds();
            }
            return false;
        }

        bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            if (auto* Press = Find(Event)) Press->bDown = false;
            return false;
        }

        bool IsPressed(bool bPad) const
        {
            const auto& Press = bPad ? ShoulderPress : KeyboardPress;
            return Press.bDown || FPlatformTime::Seconds() - Press.At < .12;
        }

    private:
        struct FPress
        {
            double At = -100.;
            bool bDown = false;
        };

        FPress* Find(const FKeyEvent& Event)
        {
            if (Event.GetUserIndex() != User) return nullptr;
            if (Event.GetKey() == Keyboard) return &KeyboardPress;
            if (Event.GetKey() == Shoulder) return &ShoulderPress;
            return nullptr;
        }

        const uint32 User;
        const FKey Keyboard, Shoulder;
        FPress KeyboardPress, ShoulderPress;
    };

    class FFooterPress final : public IInputProcessor
    {
    public:
        explicit FFooterPress(uint32 InUser) : User(InUser) {}

        void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

        void Reset(bool)
        {
            Buttons.Reset();
            Stick = FVector2f::ZeroVector;
            Vertical = {};
            Horizontal = {};
            Both = {};
        }

        bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            if (Event.GetUserIndex() == User && !Event.IsRepeat()) SetButton(Event.GetKey(), true);
            return false;
        }

        bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            if (Event.GetUserIndex() == User) SetButton(Event.GetKey(), false);
            return false;
        }

        bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent& Event) override
        {
            if (Event.GetUserIndex() == User) SetButton(Event.GetEffectingButton(), true);
            return false;
        }

        bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent& Event) override
        {
            if (Event.GetUserIndex() == User) SetButton(Event.GetEffectingButton(), false);
            return false;
        }

        bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override
        {
            if (Event.GetUserIndex() != User) return false;
            if (Event.GetKey() == EKeys::Gamepad_LeftX) Stick.X = Event.GetAnalogValue();
            else if (Event.GetKey() == EKeys::Gamepad_LeftY) Stick.Y = Event.GetAnalogValue();
            else return false;
            UpdateDirections(FPlatformTime::Seconds());
            return false;
        }

        bool IsPressed(FKey Key, double Now) const
        {
            const auto* Press = Buttons.Find(Key);
            return Press && Press->IsPressed(Now);
        }

        bool IsDirectionPressed(EPromptGlyph Glyph, double Now) const
        {
            if (Glyph == EPromptGlyph::DPadVertical) return Vertical.IsPressed(Now);
            if (Glyph == EPromptGlyph::DPadHorizontal) return Horizontal.IsPressed(Now);
            if (Glyph == EPromptGlyph::DPadBoth) return Both.IsPressed(Now);
            return false;
        }

    private:
        struct FPress
        {
            void Set(bool bHeld, double Now)
            {
                if (bHeld && !bDown) Started = Now;
                bDown = bHeld;
            }

            bool IsPressed(double Now) const { return bDown || Now - Started < .12; }

            double Started = -100.;
            bool bDown = false;
        };

        void SetButton(FKey Key, bool bDown)
        {
            if (!Key.IsValid()) return;
            if (auto* Press = bDown ? &Buttons.FindOrAdd(Key) : Buttons.Find(Key))
            {
                const double Now = FPlatformTime::Seconds();
                Press->Set(bDown, Now);
                if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down ||
                    Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right)
                    UpdateDirections(Now);
            }
        }

        bool IsDown(FKey Key) const
        {
            const auto* Press = Buttons.Find(Key);
            return Press && Press->bDown;
        }

        void UpdateDirections(double Now)
        {
            const bool bVertical = FMath::Abs(Stick.Y) > .5f || IsDown(EKeys::Gamepad_DPad_Up) || IsDown(EKeys::Gamepad_DPad_Down);
            const bool bHorizontal = FMath::Abs(Stick.X) > .5f || IsDown(EKeys::Gamepad_DPad_Left) || IsDown(EKeys::Gamepad_DPad_Right);
            Vertical.Set(bVertical, Now);
            Horizontal.Set(bHorizontal, Now);
            Both.Set(bVertical || bHorizontal, Now);
        }

        const uint32 User;
        TMap<FKey, FPress> Buttons;
        FVector2f Stick = FVector2f::ZeroVector;
        FPress Vertical, Horizontal, Both;
    };

    class SDesktopSettingsPrompt final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SDesktopSettingsPrompt) : _FullscreenPeek(false), _PictureCaption(false), _TabDirection(0) {}
            SLATE_ARGUMENT(bool, FullscreenPeek)
            SLATE_ARGUMENT(bool, PictureCaption)
            SLATE_ARGUMENT(int32, TabDirection)
            SLATE_ATTRIBUTE(bool, AllowsPeekChange)
            SLATE_ATTRIBUTE(FrontRoomsDesktopSettingsPrompt::FState, State)
            SLATE_ATTRIBUTE(bool, AllowsPreview)
            SLATE_ATTRIBUTE(float, ChromeOpacity)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args, APlayerController& InPlayer)
        {
            Player = &InPlayer;
            State = Args._State;
            AllowsPreview = Args._AllowsPreview;
            ChromeOpacity = Args._ChromeOpacity;
            bFullscreenPeek = Args._FullscreenPeek;
            bPictureCaption = Args._PictureCaption;
            AllowsPeekChange = Args._AllowsPeekChange;
            TabDirection = Args._TabDirection;
            if (FSlateApplication::IsInitialized())
            {
                auto& Slate = FSlateApplication::Get();
                const auto* Local = InPlayer.GetLocalPlayer();
                const uint32 User = Local ? Slate.GetUserIndexForPlatformUser(Local->GetPlatformUserId()).Get(0) : 0;
                if (TabDirection)
                {
                    TabPress = MakeShared<FTabPress>(User, TabDirection < 0 ? EKeys::Q : EKeys::E,
                        TabDirection < 0 ? EKeys::Gamepad_LeftShoulder : EKeys::Gamepad_RightShoulder);
                    Slate.RegisterInputPreProcessor(TabPress);
                    Slate.OnApplicationActivationStateChanged().AddSP(TabPress.ToSharedRef(), &FTabPress::Reset);
                }
                else
                {
                    FooterPress = MakeShared<FFooterPress>(User);
                    Slate.RegisterInputPreProcessor(FooterPress);
                    Slate.OnApplicationActivationStateChanged().AddSP(FooterPress.ToSharedRef(), &FFooterPress::Reset);
                }
                ForceVolatile(true);
            }
            SetVisibility(EVisibility::HitTestInvisible);
            SetTag(TabDirection < 0 ? TEXT("FrontRooms.Pause.Frame.TabPreviousGlyph") :
                TabDirection > 0 ? TEXT("FrontRooms.Pause.Frame.TabNextGlyph") :
                bPictureCaption ? TEXT("FrontRooms.Pause.Frame.PictureGamepadPrompt") :
                bFullscreenPeek ? TEXT("FrontRooms.Pause.GraphicsPeek.Prompts") : TEXT("FrontRooms.Pause.Frame.Prompts"));
        }

        ~SDesktopSettingsPrompt() override
        {
            if (!FSlateApplication::IsInitialized()) return;
            auto& Slate = FSlateApplication::Get();
            if (TabPress)
            {
                Slate.OnApplicationActivationStateChanged().RemoveAll(TabPress.Get());
                Slate.UnregisterInputPreProcessor(TabPress);
            }
            if (FooterPress)
            {
                Slate.OnApplicationActivationStateChanged().RemoveAll(FooterPress.Get());
                Slate.UnregisterInputPreProcessor(FooterPress);
            }
        }

        FVector2D ComputeDesiredSize(float) const override { return {0., 24.}; }

        int32 OnPaint(const FPaintArgs&, const FGeometry& Allotted, const FSlateRect&, FSlateWindowElementList& Out,
            int32 Layer, const FWidgetStyle& Style, bool) const override
        {
            constexpr double Height = 24.;
            const FVector2D Size = Allotted.GetLocalSize();
            const float PeekScale = FMath::Sqrt(FMath::Max(.01, (Size.X / 1920.) * (Size.Y / 1080.)));
            const FGeometry Geometry = bFullscreenPeek ? Allotted.MakeChild(
                FVector2D(FMath::Max(0., Size.X / PeekScale - 144.), Height),
                FSlateLayoutTransform(PeekScale, FVector2D(72. * PeekScale, Size.Y - (75. + Height * .5) * PeekScale))) : Allotted;
            const auto Keys = PromptKeys(Player.Get());
            const FString Language = FrontRoomsPhoneText::Language();
            const auto Font = PromptFont();
            const auto WordsFont = PromptFont(Language);
            const auto Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232));
            const auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
            const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            double X = 0.;
            const float Alpha = Style.GetColorAndOpacityTint().A * ChromeOpacity.Get(1.f);
            const float LegendOpacity = bFullscreenPeek ? .8f : .82f;
            const double Now = FPlatformTime::Seconds();
            const auto PressInk = FLinearColor(FColor(14, 14, 13)).CopyWithNewOpacity(Alpha);
            const bool bReduceMotion = FrontRoomsTouchDisplay::PrefersReducedMotion();
            const auto PressDrop = [bReduceMotion](bool bPressed) { return bPressed && !bReduceMotion ? 1. : 0.; };
            const auto IsPressed = [&](FKey Key) { return FooterPress && FooterPress->IsPressed(Key, Now); };
            const auto PaintWithKeyline = [&](int32 PaintLayer, float Opacity, const auto& Draw)
            {
                if (bFullscreenPeek)
                {
                    static const FVector2D Taps[] = {{-1., -1.}, {1., -1.}, {-1., 1.}, {1., 1.}};
                    const auto Ink = FLinearColor(FColor(20, 20, 20)).CopyWithNewOpacity((1.f - FMath::Sqrt(1.f - .95f)) * Opacity);
                    for (const FVector2D Tap : Taps) Draw(PaintLayer, Tap, Ink);
                    ++PaintLayer;
                }
                Draw(PaintLayer, FVector2D::ZeroVector, Paper.CopyWithNewOpacity(Opacity));
            };
            const auto DrawText = [&](double At, const FString& Text, double Width, float Strength, const FSlateFontInfo& Face, double Drop = 0., bool bPressed = false)
            {
                const FVector2D Size = Measure->Measure(Text, Face);
                const FVector2D Position(At + (Width - Size.X) * .5, (Height - Size.Y) * .5 + Drop);
                if (bPressed)
                {
                    FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)),
                        Text, Face, ESlateDrawEffect::None, PressInk);
                    return;
                }
                PaintWithKeyline(Layer + 1, LegendOpacity * Alpha * Strength,
                    [&](int32 DrawLayer, FVector2D Offset, FLinearColor Color)
                    {
                        FSlateDrawElement::MakeText(Out, DrawLayer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position + Offset)),
                            Text, Face, ESlateDrawEffect::None, Color);
                    });
            };
            const auto CapWidth = [&](const FString& Key)
            {
                const double GlyphWidth = Measure->Measure(Key, Font).X;
                return FMath::Max(24., (bFullscreenPeek ? FMath::RoundToDouble(GlyphWidth) : FMath::CeilToDouble(GlyphWidth)) + 16.);
            };
            const auto DrawCap = [&](const FString& Key, float Strength, double FixedWidth = 0., bool bPressed = false, double Drop = 0.)
            {
                const double Width = FixedWidth > 0. ? FixedWidth : CapWidth(Key);
                if (bPressed)
                    FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(FVector2D(Width, Height),
                        FSlateLayoutTransform(FVector2D(X, Drop))), White, ESlateDrawEffect::None, Paper.CopyWithNewOpacity(Alpha));
                const auto Line = [&](FVector2D From, FVector2D Size)
                {
                    PaintWithKeyline(Layer, (bPressed ? 1.f : bFullscreenPeek ? .5f : .58f) * Alpha * Strength,
                        [&](int32 DrawLayer, FVector2D Offset, FLinearColor Color)
                        {
                            FSlateDrawElement::MakeBox(Out, DrawLayer,
                                Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(From + Offset + FVector2D(0., Drop))),
                                White, ESlateDrawEffect::None, Color);
                        });
                };
                Line({X, 0.}, {Width, 1.});
                Line({X, Height - 1.}, {Width, 1.});
                Line({X, 1.}, {1., Height - 2.});
                Line({X + Width - 1., 1.}, {1., Height - 2.});
                DrawText(X, Key, Width, Strength, Font, Drop, bPressed);
                X += Width;
            };

            const auto Stroke = [&](const TArray<FVector2f>& Points, float Opacity, float Thickness = 1.f,
                double Drop = 0., bool bPressed = false)
            {
                const auto Draw = [&](int32 DrawLayer, FVector2D Offset, FLinearColor Color)
                {
                    FSlateDrawElement::MakeLines(Out, DrawLayer,
                        Geometry.ToPaintGeometry(FSlateLayoutTransform(FVector2D(X, Drop) + Offset)), Points,
                        ESlateDrawEffect::None, Color, true, Thickness);
                };
                if (bPressed) Draw(Layer + 1, FVector2D::ZeroVector, PressInk);
                else PaintWithKeyline(Layer + 1, Alpha * Opacity, Draw);
            };
            const auto Circle = [](float Radius)
            {
                TArray<FVector2f> Points;
                Points.Reserve(33);
                for (int32 Index = 0; Index <= 32; ++Index)
                {
                    const float Angle = Index * UE_TWO_PI / 32.f;
                    Points.Emplace(12.f + Radius * FMath::Cos(Angle), 12.f + Radius * FMath::Sin(Angle));
                }
                return Points;
            };
            const auto DrawFace = [&](const FString& Key, float Strength, bool bPressed)
            {
                const double Drop = PressDrop(bPressed);
                static const auto Edge = Circle(11.5f);
                if (bPressed)
                {
                    static const FSlateRoundedBoxBrush Fill(FLinearColor::White, 12.f);
                    FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(FVector2D(Height, Height),
                        FSlateLayoutTransform(FVector2D(X, Drop))), &Fill, ESlateDrawEffect::None, Paper.CopyWithNewOpacity(Alpha));
                }
                else Stroke(Edge, FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.5f) * Strength);
                const auto Mark = [&](const TArray<FVector2f>& Points) { Stroke(Points, .82f * Strength, 1.1f, Drop, bPressed); };
                if (Key == TEXT("\u2715"))
                {
                    Mark({{7.75f, 7.75f}, {16.25f, 16.25f}});
                    Mark({{16.25f, 7.75f}, {7.75f, 16.25f}});
                }
                else if (Key == TEXT("\u25cb"))
                {
                    static const auto Ring = Circle(4.75f);
                    Mark(Ring);
                }
                else if (Key == TEXT("\u25a1"))
                {
                    Mark({{8.f, 8.f}, {16.f, 8.f}, {16.f, 16.f}, {8.f, 16.f}, {8.f, 8.f}});
                }
                else if (Key == TEXT("\u25b3"))
                {
                    Mark({{12.f, 7.5f}, {16.5f, 16.f}, {7.5f, 16.f}, {12.f, 7.5f}});
                }
                else DrawText(X, Key, Height, Strength, Font, Drop, bPressed);
                X += Height;
            };
            const auto PillContour = [](float Width)
            {
                constexpr float Radius = 8.5f;
                TArray<FVector2f> Arc;
                Arc.Reserve(19);
                for (int32 End = 0; End < 2; ++End)
                {
                    const float Center = End == 0 ? Radius + .5f : Width - Radius - .5f;
                    const float Start = End == 0 ? .5f * PI : -.5f * PI;
                    for (int32 Step = 0; Step <= 8; ++Step)
                    {
                        const float Angle = Start + PI * Step / 8.f;
                        Arc.Emplace(Center + Radius * FMath::Cos(Angle), 12.f + Radius * FMath::Sin(Angle));
                    }
                }
                const FVector2f First = Arc[0];
                Arc.Add(First);
                return Arc;
            };
            constexpr double ShoulderWidth = 38.;
            constexpr double MenuWidth = 30.;
            static const auto ShoulderEdge = PillContour(float(ShoulderWidth));
            static const auto MenuEdge = PillContour(float(MenuWidth));
            const auto DrawPill = [&](const FString& Key, double Width, float Strength, bool bPressed = false, double Drop = 0.)
            {
                if (bPressed)
                {
                    static const FSlateRoundedBoxBrush Fill(FLinearColor::White, 9.f);
                    FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(FVector2D(Width, 18.),
                        FSlateLayoutTransform(FVector2D(X, 3. + Drop))), &Fill, ESlateDrawEffect::None, Paper.CopyWithNewOpacity(Alpha));
                }
                else Stroke(Width == ShoulderWidth ? ShoulderEdge : MenuEdge,
                    FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.5f) * Strength, 1.f, Drop);
                if (Key.IsEmpty())
                {
                    const float Center = float(Width) * .5f;
                    for (const float Y : {9.f, 12.f, 15.f})
                        Stroke({{Center - 4.f, Y}, {Center + 4.f, Y}}, .82f * Strength, 1.f, Drop, bPressed);
                }
                else DrawText(X, Key, Width, Strength, Font, Drop, bPressed);
                X += Width;
            };
            if (TabDirection)
            {
                const auto& Label = TabDirection < 0 ? Keys.Previous : Keys.Next;
                const bool bPressed = TabPress && TabPress->IsPressed(Keys.bPad);
                const double Drop = PressDrop(bPressed);
                if (Keys.bPad) DrawPill(Label, ShoulderWidth, 1.f, bPressed, Drop);
                else DrawCap(Label, 1.f, 24., bPressed, Drop);
                return Layer + 1;
            }
            const auto DrawDPad = [&](EPromptGlyph Glyph, float Strength, bool bEnabled)
            {
                const bool bPressed = bEnabled && FooterPress && FooterPress->IsDirectionPressed(Glyph, Now);
                const double Drop = PressDrop(bPressed);
                const auto Region = [&](FVector2D At, FVector2D Size, FLinearColor Color)
                {
                    FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size,
                        FSlateLayoutTransform(FVector2D(X, Drop) + At)), White, ESlateDrawEffect::None, Color);
                };
                if (bPressed)
                {
                    const auto Fill = Paper.CopyWithNewOpacity(Alpha);
                    Region({8., 0.}, {8., 24.}, Fill);
                    Region({0., 8.}, {8., 8.}, Fill);
                    Region({16., 8.}, {8., 8.}, Fill);
                    X += Height;
                    return;
                }

                static const FVector2D Arms[] = {{8., 0.}, {8., 16.}, {0., 8.}, {16., 8.}};
                const int32 First = Glyph == EPromptGlyph::DPadHorizontal ? 2 : 0;
                const int32 Limit = Glyph == EPromptGlyph::DPadVertical ? 2 : UE_ARRAY_COUNT(Arms);
                const auto Fill = Paper.CopyWithNewOpacity(Alpha * FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.45f) * Strength);
                for (int32 Index = First; Index < Limit; ++Index) Region(Arms[Index], {8., 8.}, Fill);
                static const TArray<FVector2f> Edge = {
                    {8.5f,.5f}, {15.5f,.5f}, {15.5f,8.5f}, {23.5f,8.5f}, {23.5f,15.5f}, {15.5f,15.5f},
                    {15.5f,23.5f}, {8.5f,23.5f}, {8.5f,15.5f}, {.5f,15.5f}, {.5f,8.5f}, {8.5f,8.5f}, {8.5f,.5f}
                };
                Stroke(Edge, FrontRoomsDesktopSettingsFrame::SlatePaperOpacity(.5f) * Strength);
                X += Height;
            };

            const auto PlacePrompt = [&](FStringView Role, double GlyphWidth, float Strength, const auto& DrawGlyphs)
            {
                constexpr double VerbGap = 8.;
                const auto Words = PromptWords(Role, Language);
                const double BeforeWidth = Words.Before.IsEmpty() ? 0. : Measure->Measure(Words.Before, WordsFont).X + VerbGap;
                const double AfterWidth = Words.After.IsEmpty() ? 0. : Measure->Measure(Words.After, WordsFont).X + VerbGap;
                if (X + BeforeWidth + GlyphWidth + AfterWidth > Geometry.GetLocalSize().X) return;
                const float WordStrength = bFullscreenPeek ? Strength * (.75f / .8f) : Strength;
                if (BeforeWidth > 0.)
                {
                    DrawText(X, Words.Before, BeforeWidth - VerbGap, WordStrength, WordsFont);
                    X += BeforeWidth;
                }
                DrawGlyphs();
                if (AfterWidth > 0.) DrawText(X + VerbGap, Words.After, AfterWidth - VerbGap, WordStrength, WordsFont);
                X += AfterWidth + 32.;
            };
            const auto Prompt = [&](const FString& Key, const FString& Other, FStringView Role,
                bool bEnabled = true, EPromptGlyph Glyph = EPromptGlyph::Keycap, FKey Input = {}, FKey OtherInput = {})
            {
                double Caps = Height;
                if (Glyph == EPromptGlyph::Keycap) Caps = CapWidth(Key) + (Other.IsEmpty() ? 0. : 4. + CapWidth(Other));
                if (Glyph == EPromptGlyph::ShoulderPair) Caps = 2. * ShoulderWidth + 4.;
                if (Glyph == EPromptGlyph::Menu) Caps = MenuWidth;
                const float Strength = bEnabled ? 1.f : .68f;
                PlacePrompt(Role, Caps, Strength, [&]
                {
                    const bool bPressed = bEnabled && IsPressed(Input);
                    const bool bOtherPressed = bEnabled && IsPressed(OtherInput);
                    switch (Glyph)
                    {
                    case EPromptGlyph::Keycap:
                        DrawCap(Key, Strength, 0., bPressed, PressDrop(bPressed));
                        if (!Other.IsEmpty())
                        {
                            X += 4.;
                            DrawCap(Other, Strength, 0., bOtherPressed, PressDrop(bOtherPressed));
                        }
                        break;
                    case EPromptGlyph::Face: DrawFace(Key, Strength, bPressed); break;
                    case EPromptGlyph::ShoulderPair:
                        DrawPill(Key, ShoulderWidth, Strength, bPressed, PressDrop(bPressed));
                        X += 4.;
                        DrawPill(Other, ShoulderWidth, Strength, bOtherPressed, PressDrop(bOtherPressed));
                        break;
                    case EPromptGlyph::Menu: DrawPill(Key, MenuWidth, Strength, bPressed, PressDrop(bPressed)); break;
                    default: DrawDPad(Glyph, Strength, bEnabled); break;
                    }
                });
            };

            const auto Face = Keys.bPad ? EPromptGlyph::Face : EPromptGlyph::Keycap;
            const bool bNintendo = Keys.bPad && FrontRoomsTitleDevice(Player.Get(), EFrontRoomsTitleInput::Gamepad) ==
                FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
            const FKey Confirm = !Keys.bPad ? EKeys::Enter : bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
            const FKey Back = !Keys.bPad ? EKeys::Escape : bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
            const FKey Reset = Keys.bPad ? EKeys::Gamepad_FaceButton_Left : EKeys::BackSpace;
            const FKey Preview = Keys.bPad ? EKeys::Gamepad_FaceButton_Top : EKeys::SpaceBar;
            const auto Direction = [&](FStringView Role, bool bHorizontal, bool bEnabled = true)
            {
                const auto Glyph = bHorizontal ? EPromptGlyph::DPadHorizontal : EPromptGlyph::DPadVertical;
                if (Keys.bPad) Prompt({}, {}, Role, bEnabled, Glyph);
                else if (bHorizontal) Prompt(TEXT("←"), TEXT("→"), Role, bEnabled, EPromptGlyph::Keycap, EKeys::Left, EKeys::Right);
                else Prompt(TEXT("↑"), TEXT("↓"), Role, bEnabled, EPromptGlyph::Keycap, EKeys::Up, EKeys::Down);
            };

            if (bFullscreenPeek)
            {
                Prompt(Keys.Back, {}, TEXTVIEW("BACK"), true, Face, Back);
                if (AllowsPeekChange.Get(false)) Direction(TEXTVIEW("CHANGE"), true);
                return Layer + 2;
            }

            if (bPictureCaption)
            {
                if (Keys.bPad) Prompt(Keys.Preview, {}, TEXTVIEW("PREVIEW"), true, Face, Preview);
                return Layer + 1;
            }

            const auto Context = State.Get(FrontRoomsDesktopSettingsPrompt::FState{});
            if (Context.bControlBoard)
            {
                if (Context.bControlListening)
                {
                    const FString PromptText = CaptureHint(Context.bControlPad, Language);
                    const double Width = Measure->Measure(PromptText, WordsFont).X;
                    DrawText(X, PromptText, Width, 1.f, WordsFont);
                    X += Width + 32.;
                    if (!Keys.bPad || !Context.bControlPad)
                    {
                        Prompt(Keys.Back, {}, TEXTVIEW("CANCEL"), true, Face, Back);
                    }
                    else
                    {
                        Prompt(bNintendo ? TEXT("+") : TEXT(""), {}, TEXTVIEW("CANCEL"), true,
                            bNintendo ? EPromptGlyph::Face : EPromptGlyph::Menu, EKeys::Gamepad_Special_Right);
                    }
                    return Layer + 1;
                }
                if (Context.bControlSwap)
                {
                    Prompt(Keys.Confirm, {}, TEXTVIEW("SWAP"), true, Face, Confirm);
                    Prompt(Keys.Back, {}, TEXTVIEW("CANCEL"), true, Face, Back);
                    return Layer + 1;
                }
                Prompt(Keys.Confirm, {}, TEXTVIEW("CHANGE"), true, Face, Confirm);
                Prompt(Keys.Back, {}, TEXTVIEW("BACK"), true, Face, Back);
                Direction(TEXTVIEW("CHOOSE"), true);
                Prompt(Keys.Reset, {}, TEXTVIEW("DEFAULT"), true, Face, Reset);
                Prompt(Keys.bPad ? Keys.Preview : TEXT("DELETE"), {}, TEXTVIEW("ALL DEFAULTS"), Context.bControlDefaultsEnabled,
                    Face, Keys.bPad ? Preview : EKeys::Delete);
                return Layer + 1;
            }

            using FrontRoomsDesktopSettingsPrompt::EQuestion;
            if (Context.Question != EQuestion::None)
            {
                Prompt(Keys.Confirm, {}, FStringView(Context.Confirm), Context.bConfirmEnabled, Face, Confirm);
                Prompt(Keys.Back, {}, Context.bBack ? TEXTVIEW("REVERT") : TEXTVIEW("RESUME"), true, Face, Back);
                if (Context.Question == EQuestion::Open)
                {
                    Direction(TEXTVIEW("CHOOSE"), true);
                    return Layer + 1;
                }
                const FString Changing = FrontRoomsPhoneText::Translate(TEXTVIEW("APPLYING"), Language);
                DrawText(X, Changing, Measure->Measure(Changing, WordsFont).X, 1.f, WordsFont);
                return Layer + 1;
            }

            using FrontRoomsDesktopSettingsPrompt::ECorner;
            if (Context.Corner != ECorner::None)
            {
                Prompt(Keys.Confirm, {}, Context.Corner == ECorner::Resume ? TEXTVIEW("RESUME") : TEXTVIEW("END RUN"), true, Face, Confirm);
                Prompt(Keys.Back, {}, TEXTVIEW("RESUME"), true, Face, Back);
                Direction(TEXTVIEW("CHOOSE"), true);
                return Layer + 1;
            }

            if (Context.bLanguageGrid)
            {
                Prompt(Keys.Confirm, {}, TEXTVIEW("SET"), true, Face, Confirm);
                Prompt(Keys.Back, {}, TEXTVIEW("BACK"), true, Face, Back);
                if (Keys.bPad)
                {
                    Prompt({}, {}, TEXTVIEW("CHOOSE"), true, EPromptGlyph::DPadBoth);
                    return Layer + 1;
                }

                constexpr double Controls = 4. * Height + 12.;
                PlacePrompt(TEXTVIEW("CHOOSE"), Controls, 1.f, [&]
                {
                    const TCHAR* Arrows[] = {TEXT("\u2191"), TEXT("\u2193"), TEXT("\u2190"), TEXT("\u2192")};
                    const FKey Inputs[] = {EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right};
                    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Arrows); ++Index)
                    {
                        if (Index) X += 4.;
                        const bool bPressed = IsPressed(Inputs[Index]);
                        DrawCap(Arrows[Index], 1.f, Height, bPressed, PressDrop(bPressed));
                    }
                });
                return Layer + 1;
            }

            const bool bConfirmPreviews = Keys.bPad && Context.bConfirmPreviews;
            Prompt(Keys.Confirm, {}, bConfirmPreviews ? TEXTVIEW("PREVIEW") : FStringView(Context.Confirm),
                bConfirmPreviews || Context.bConfirmEnabled, Face, Confirm);
            Prompt(Keys.Back, {}, Context.bBack ? TEXTVIEW("BACK") : TEXTVIEW("RESUME"), true, Face, Back);
            Direction(TEXTVIEW("CHOOSE"), false);
            Direction(TEXTVIEW("CHANGE"), true, Context.bCanStep);
            Prompt(Keys.Previous, Keys.Next, TEXTVIEW("GROUP"), true, Keys.bPad ? EPromptGlyph::ShoulderPair : EPromptGlyph::Keycap,
                Keys.bPad ? EKeys::Gamepad_LeftShoulder : EKeys::Q, Keys.bPad ? EKeys::Gamepad_RightShoulder : EKeys::E);
            Prompt(Keys.Reset, {}, TEXTVIEW("DEFAULT"), Context.bCanReset, Face, Reset);
            if (AllowsPreview.Get(false) && !bConfirmPreviews) Prompt(Keys.Preview, {}, TEXTVIEW("PREVIEW"), true, Face, Preview);
            if (!Keys.bPad)
            {
                using namespace FrontRoomsDesktopKeyboardProfile;
                const FKey Restart = Key(Player.Get(), EAction::Restart);
                Prompt(Label(Restart), {}, TEXTVIEW("END RUN"), true, EPromptGlyph::Keycap, Restart);
            }
            return Layer + 1;
        }

    private:
        TWeakObjectPtr<APlayerController> Player;
        TAttribute<FrontRoomsDesktopSettingsPrompt::FState> State;
        TAttribute<bool> AllowsPreview;
        TAttribute<float> ChromeOpacity;
        TAttribute<bool> AllowsPeekChange;
        bool bFullscreenPeek = false, bPictureCaption = false;
        int32 TabDirection = 0;
        TSharedPtr<FTabPress> TabPress;
        TSharedPtr<FFooterPress> FooterPress;
    };
}

TSharedRef<SWidget> FrontRoomsDesktopSettingsPrompt::Create(APlayerController& Player, TAttribute<FState> State,
    TAttribute<bool> AllowsPreview, TAttribute<float> ChromeOpacity)
{
    return SNew(SDesktopSettingsPrompt, Player).State(MoveTemp(State)).AllowsPreview(MoveTemp(AllowsPreview)).ChromeOpacity(MoveTemp(ChromeOpacity));
}

bool FrontRoomsDesktopSettingsPrompt::UsesGamepad(const APlayerController* Player)
{
    return PromptKeys(Player).bPad;
}

TSharedRef<SWidget> FrontRoomsDesktopSettingsPrompt::CreatePictureCaption(APlayerController& Player)
{
    return SNew(SDesktopSettingsPrompt, Player).PictureCaption(true);
}

TSharedRef<SWidget> FrontRoomsDesktopSettingsPrompt::CreatePeek(APlayerController& Player, TAttribute<bool> AllowsChange)
{
    return SNew(SDesktopSettingsPrompt, Player).FullscreenPeek(true).AllowsPeekChange(MoveTemp(AllowsChange));
}

TSharedRef<SWidget> FrontRoomsDesktopSettingsPrompt::CreateTab(APlayerController& Player, bool bPrevious)
{
    return SNew(SDesktopSettingsPrompt, Player).TabDirection(bPrevious ? -1 : 1);
}

float FrontRoomsDesktopSettingsPrompt::TabWidth(const APlayerController* Player)
{
    return PromptKeys(Player).bPad ? 38.f : 24.f;
}
