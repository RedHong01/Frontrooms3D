#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsViewportAudit.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    TSharedPtr<SWidget> FindDesktopSettingsPart(const TSharedRef<SWidget>& Widget, FName Tag)
    {
        if (Widget->GetTag() == Tag) return Widget;
        auto* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
            if (auto Found = FindDesktopSettingsPart(Children->GetChildAt(Index), Tag)) return Found;
        return nullptr;
    }

    class FDesktopSettingsFrames final : public IAutomationLatentCommand
    {
    public:
        enum class ECase { Frames, PhonePad, BoardExit };

        explicit FDesktopSettingsFrames(FAutomationTestBase& InTest, ECase InCase = ECase::Frames)
            : Test(InTest), RunCase(InCase) {}

        ~FDesktopSettingsFrames() override
        {
            if (TestGamepad.IsValid())
            {
                FInputDeviceRegistry::RemoveDevice(TestGamepad);
                IPlatformInputDeviceMapper::Get().Internal_SetInputDeviceConnectionState(TestGamepad, EInputDeviceConnectionState::Disconnected);
            }
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop Settings audit timed out at tab %d (phone stage %d)."), Tab, static_cast<int32>(PhonePadStage)));
                return true;
            }

            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Player || !Mode || !Viewport->Viewport || !Window) return false;

            if (Mode->IsAtTitle())
            {
                const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                if (Camera && Camera->CanAcceptStart() && Now > NextStart)
                {
                    Tap(*Player, *Viewport, EKeys::SpaceBar);
                    NextStart = Now + .75;
                }
                return false;
            }
            if (!Mode->GetRuntimeWorld() || Player->GetViewTarget() != Player->GetPawn()) return false;

            if (!bOpened)
            {
                if (CameraHandoffAt < 0.) CameraHandoffAt = Now;
                if (Now - CameraHandoffAt < 2.0) return false;
                Tap(*Player, *Viewport, EKeys::Escape);
                OpenedAt = Now;
                bOpened = true;
                return false;
            }

            if (bTestGamepadGlyphs && !TestGamepad.IsValid())
            {
                const auto* Local = Player->GetLocalPlayer();
                const auto* Devices = UInputDeviceSubsystem::Get();
                if (!Test.TestTrue(TEXT("The game window has a local input-device subsystem"), Local && Devices)) return true;
                auto& Mapper = IPlatformInputDeviceMapper::Get();
                const FPlatformUserId User = Local->GetPlatformUserId();
                TestGamepad = Mapper.AllocateNewInputDeviceId();
                Mapper.Internal_MapInputDeviceToUser(TestGamepad, User, EInputDeviceConnectionState::Connected);
                const FHardwareDeviceIdentifier WindowsPad(TEXT("XInputInterface"), TEXT("XInputController"),
                    EHardwareDevicePrimaryType::Gamepad, EHardwareDeviceSupportedFeatures::Gamepad);
                auto* PlatformSettings = UInputPlatformSettings::Get();
                if (!PlatformSettings->GetHardwareDeviceForClassName(WindowsPad.HardwareDeviceIdentifier))
                    PlatformSettings->AddHardwareDeviceIdentifier(WindowsPad);
                FInputDeviceRegistry::RegisterDevice({TestGamepad, WindowsPad.InputClassName, WindowsPad.HardwareDeviceIdentifier});
                const int32 SlateUser = FSlateApplication::Get().GetUserIndexForPlatformUser(User).Get(0);
                FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(
                    EKeys::Gamepad_RightX, FModifierKeysState(), TestGamepad, false, 0, 0, .25f, SlateUser));
                const auto Hardware = Devices->GetMostRecentlyUsedHardwareDevice(User);
                if (!Test.TestTrue(FString::Printf(TEXT("The local player selects native Gamepad prompt drawing (%s)"),
                    *Hardware.ToString()), Hardware.PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad)) return true;
            }

            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindDesktopSettingsPart(Window->GetContent(), FName(Tag));
            };
            if (RunCase == ECase::PhonePad) return UpdatePhonePad(Now, *Mode, *World, *Player, *Viewport, *Window);
            if (RunCase == ECase::BoardExit) return UpdateBoardExit(Now, *Mode, *World, *Player, *Viewport, *Window);
            const auto Frame = Find(TEXT("FrontRooms.Pause.DesktopSheet"));
            if (bPreviewExpected)
            {
                const auto Peek = Find(TEXT("FrontRooms.Pause.GraphicsPeek"));
                if (!Peek || !Peek->GetVisibility().IsVisible()) return false;
                if (!Test.TestTrue(TEXT("Fullscreen preview hides the sheet and preserves the actual paused world"),
                    Frame && Frame->GetCachedGeometry().GetLocalSize().GetMin() > 0. &&
                    Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored())) return true;
                if (!Capture.Ready(Test, *Viewport, TEXT("settings-graphics-peek"), 20656951, 2)) return false;
                Tap(*Player, *Viewport, EKeys::Escape);
                bPreviewExpected = false;
                bRestoredFromPeek = true;
                return false;
            }
            if (Tab == UE_ARRAY_COUNT(FrameNames))
            {
                if (Mode->IsCampaignPaused() || World->IsPaused()) return false;
                return Test.TestFalse(TEXT("Return to the world restores movement"), Player->IsMoveInputIgnored());
            }
            if (!Frame || !Mode->IsCampaignPaused() || !World->IsPaused() || Mode->GetPauseTabForTest() != Tab) return false;
            if (bRedealRailPending)
            {
                if (!Capture.Ready(Test, *Viewport, ComfortPressFrame, 20656951, 0)) return false;
                bRedealRailPending = false;
                if (!VerifyComfortPressRail()) return true;
            }
            if (Now - OpenedAt < .45) return false;

            if (!bMeasured)
            {
                const FGeometry Root = Frame->GetCachedGeometry();
                if (Root.GetLocalSize().GetMin() <= 0.) return false;
                const auto Check = [&](const TCHAR* Tag, FVector2D Expected)
                {
                    const auto Item = Find(Tag);
                    if (!Test.TestTrue(Tag, Item.IsValid())) return;
                    const auto& Layout = Item->GetCachedGeometry();
                    const FVector2D Actual = Root.AbsoluteToLocal(Layout.LocalToAbsolute(FVector2D::ZeroVector));
                    Test.TestTrue(FString::Printf(TEXT("%s source anchor %s, observed %s"), Tag, *Expected.ToString(), *Actual.ToString()),
                        Actual.Equals(Expected, 2.));
                };
                if (!Test.TestTrue(TEXT("Capture uses the original 1920 by 1080 reference canvas"),
                    Root.GetLocalSize().Equals(FVector2D(1920., 1080.), 2.))) return true;
                Check(TEXT("FrontRooms.Pause.Frame.Title"), {72., 56.});
                Check(TEXT("FrontRooms.Pause.Frame.Tabs"), {72., 184.});
                Check(TEXT("FrontRooms.Pause.Frame.Rule"), {72., 232.});
                Check(TEXT("FrontRooms.Pause.SettingsScroll"), {72., 256.});
                Check(TEXT("FrontRooms.Pause.Frame.Prompts"), {72., 993.});
                if (const auto Footer = Find(TEXT("FrontRooms.Pause.Frame.Footer")))
                {
                    const auto& Layout = Footer->GetCachedGeometry();
                    const auto Corner = Root.AbsoluteToLocal(Layout.LocalToAbsolute(Layout.GetLocalSize()));
                    Test.TestTrue(TEXT("The 38-pixel footer has the source right and bottom margins"),
                        Corner.Equals(FVector2D(1848., 1024.), 2.) && FMath::IsNearlyEqual(Layout.GetLocalSize().Y, 38., 2.));
                }
                else return false;
                if (Tab == 0)
                {
                    Check(TEXT("FrontRooms.Pause.Frame.Picture"), {1272., 256.});
                    if (bTestGamepadGlyphs)
                        Check(TEXT("FrontRooms.Pause.Frame.PictureGamepadPrompt"), {1272., 590.});
                }
                bMeasured = true;
            }

            if (!(Tab == 0 && bRestoredFromPeek))
            {
                if (!Capture.Ready(Test, *Viewport, FrameNames[Tab], 20656951, 2)) return false;
                if (Tab == 0)
                {
                    Tap(*Player, *Viewport, EKeys::SpaceBar);
                    bPreviewExpected = true;
                    return false;
                }
            }
            else if (!Test.TestTrue(TEXT("Escape from the preview returns to the same Settings tab"),
                Frame && Mode->IsCampaignPaused() && World->IsPaused())) return true;
            ++Tab;
            bMeasured = false;
            OpenedAt = Now;
            if (Tab < UE_ARRAY_COUNT(FrameNames))
            {
                if (Tab == 1 && bTestGamepadGlyphs)
                {
                    const auto Glyph = Find(TEXT("FrontRooms.Pause.Frame.TabNextGlyph"));
                    if (!Test.TestTrue(TEXT("The second tab uses the source 38-pixel shoulder glyph"),
                        Glyph && FMath::IsNearlyEqual(Glyph->GetCachedGeometry().GetLocalSize().X, 38.))) return true;
                    const auto& Sheet = Frame->GetCachedGeometry();
                    PressedGlyphAt = Sheet.AbsoluteToLocal(Glyph->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector));
                    auto& Slate = FSlateApplication::Get();
                    const int32 SlateUser = Slate.GetUserIndexForPlatformUser(Player->GetLocalPlayer()->GetPlatformUserId()).Get(0);
                    const FKeyEvent Event(EKeys::Gamepad_RightShoulder, FModifierKeysState(), TestGamepad, false, 0, 0, SlateUser);
                    Slate.ProcessKeyDownEvent(Event);
                    Slate.ProcessKeyUpEvent(Event);
                }
                else Tap(*Player, *Viewport, Tab == 1 ? EKeys::Tab : EKeys::E);
                if (Tab == 1 && Capture.IsEnabled())
                {
                    bRedealRailPending = true;
                    Capture.Ready(Test, *Viewport, ComfortPressFrame, 20656951, 0);
                }
            }
            else
                Tap(*Player, *Viewport, EKeys::Escape);
            return false;
        }

    private:
        enum class EPhonePadStage { Comfort, Open, FirstStep, Repeat, Reopen, Held, Stick, Finish, Resume };

        bool UpdateBoardExit(double Now, AFrontRoomsCampaignMode& Mode, UWorld& World,
            APlayerController& Player, const UGameViewportClient& Viewport, SWindow& Window)
        {
            if (bBoardExitResuming)
                return Test.TestTrue(TEXT("Resuming after the Controls departure restores movement"),
                    !Mode.IsCampaignPaused() && !World.IsPaused() && !Player.IsMoveInputIgnored());
            if (!Mode.IsCampaignPaused() || !World.IsPaused() || Mode.GetPauseTabForTest() != Tab) return false;

            if (Tab == 3)
            {
                if (!bDepartureCaptured)
                {
                    if (!Capture.Ready(Test, Viewport, TEXT("settings-assist-from-controller-board-press"), 20656951, 0))
                        return false;
                    bDepartureCaptured = true;
                }
                if (!bMeasuredDeparture && GFrameCounter > BoardExitFrame)
                {
                    bMeasuredDeparture = true;
                    const auto& Bounds = DepartingBoardList->GetCachedGeometry();
                    const FVector2D Extent = Bounds.GetLocalSize();
                    const FVector2D Motion = Bounds.LocalToAbsolute(FVector2D::ZeroVector) - BoardExitOrigin;
                    if (!Test.TestTrue(FString::Printf(TEXT("The outgoing graph keeps its Controls viewport size (%s, before %s)"),
                        *Extent.ToString(), *BoardExitExtent.ToString()), Extent.Equals(BoardExitExtent, .5))) return true;
                    if (!Test.TestTrue(FString::Printf(TEXT("The outgoing graph stays on its authored path (%s)"), *Motion.ToString()),
                        Motion.X <= .5 && Motion.X >= -19. && FMath::Abs(Motion.Y) <= .5)) return true;
                }
                if (Now - OpenedAt < .40) return false;
                const auto Clip = DepartingBoardList->GetParentWidget();
                if (!Test.TestTrue(TEXT("The whole outgoing Controls list has been removed from Slate"),
                    !Clip || !Clip->GetParentWidget())) return true;
                const auto Corner = FindDesktopSettingsPart(Window.GetContent(), TEXT("FrontRooms.Pause.Frame.BoardFooter"));
                if (!Test.TestTrue(TEXT("The old Back and Defaults buttons disappear when the corner swap ends"),
                    Corner && Corner->GetVisibility() == EVisibility::Collapsed)) return true;
                if (!Capture.Ready(Test, Viewport, TEXT("settings-assist-from-controller-board-settled"), 20656951))
                    return false;
                DepartingBoardList.Reset();
                Tap(Player, Viewport, EKeys::Escape);
                bBoardExitResuming = true;
                return false;
            }

            if (Now - OpenedAt < .45) return false;
            if (Tab < 2)
            {
                Tap(Player, Viewport, EKeys::Tab);
                ++Tab;
                OpenedAt = Now;
                return false;
            }

            const auto Root = Window.GetContent();
            if (!bControllerBoardOpened)
            {
                const auto Controller = FindDesktopSettingsPart(Root, TEXT("FrontRooms.Pause.Controls.ControllerRow"));
                if (!Controller || Controller->GetCachedGeometry().GetLocalSize().GetMin() <= 0.) return false;
                auto& Slate = FSlateApplication::Get();
                if (!Controller->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Controller, EFocusCause::Navigation)) return false;
                const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
                Slate.ProcessKeyDownEvent(Enter);
                Slate.ProcessKeyUpEvent(Enter);
                bControllerBoardOpened = true;
                OpenedAt = Now;
                return false;
            }

            if (Now - OpenedAt < .65) return false;
            const auto List = FindDesktopSettingsPart(Root, TEXT("FrontRooms.Pause.SettingsScroll"));
            const auto Board = List ? FindDesktopSettingsPart(List.ToSharedRef(), TEXT("FrontRooms.Pause.Controls.ControllerBoard")) : nullptr;
            if (!Test.TestTrue(TEXT("The Controller graph is visibly open in the Controls list before the tab input"),
                Board && Board->GetVisibility().IsVisible() && Board->GetCachedGeometry().GetLocalSize().GetMin() > 0.)) return true;
            DepartingBoardList = List;
            BoardExitExtent = List->GetCachedGeometry().GetLocalSize();
            BoardExitOrigin = List->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector);
            BoardExitFrame = GFrameCounter;
            // Read the first pose at the campaign input callback, before another Slate tick advances it.
            Mode.StepSettingsTab(Player, 1);
            if (!Test.TestEqual(TEXT("Advancing from the open Controller graph selects Assist"), Mode.GetPauseTabForTest(), 3)) return true;

            const auto Corner = FindDesktopSettingsPart(Root, TEXT("FrontRooms.Pause.Frame.BoardFooter"));
            const auto Footer = FindDesktopSettingsPart(Root, TEXT("FrontRooms.Pause.Frame.FooterContents"));
            if (!Test.TestTrue(TEXT("The old corner words are visible but cannot take input on the switch press"),
                Corner && Corner->GetVisibility() == EVisibility::HitTestInvisible && Footer && Footer->GetRenderOpacity() == 1.f))
                return true;

            const float Alpha = List->GetRenderOpacity();
            const auto& Transform = List->GetRenderTransform();
            const double X = Transform.IsSet() ? Transform->GetTranslation().X : 0.;
            const bool bReduced = FrontRoomsTouchDisplay::PrefersReducedMotion();
            if (!Test.TestTrue(FString::Printf(TEXT("The whole Controls list fades on the same press frame (alpha %.3f, x %.2f)"),
                Alpha, X), Alpha > 0.f && Alpha < .999f && (bReduced ? FMath::Abs(X) <= .001 : X < -.001))) return true;
            if (!Test.TestTrue(TEXT("The outgoing graph keeps its place in the moving list"),
                List->GetVisibility() == EVisibility::HitTestInvisible &&
                FindDesktopSettingsPart(List.ToSharedRef(), TEXT("FrontRooms.Pause.Controls.ControllerBoard")) == Board))
                return true;

            ++Tab;
            OpenedAt = Now;
            Capture.Ready(Test, Viewport, TEXT("settings-assist-from-controller-board-press"), 20656951, 0);
            return false;
        }

        static TSharedPtr<SWidget> FindPhoneScreenRow(const TSharedRef<SWidget>& Widget)
        {
            if (Widget->GetType() == FName(TEXT("STextBlock")) &&
                StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() == TEXT("PHONE SCREEN")) return Widget;
            auto* Children = Widget->GetChildren();
            for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
            {
                if (const auto Match = FindPhoneScreenRow(Children->GetChildAt(Index)))
                    return Widget->GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")) ? TSharedPtr<SWidget>(Widget) : Match;
            }
            return nullptr;
        }

        static void SlateRight(bool bPressed)
        {
            const FKeyEvent Event(EKeys::Gamepad_DPad_Right, FModifierKeysState(), 0, false, 0, 0);
            if (bPressed) FSlateApplication::Get().ProcessKeyDownEvent(Event);
            else FSlateApplication::Get().ProcessKeyUpEvent(Event);
        }

        bool UpdatePhonePad(double Now, AFrontRoomsCampaignMode& Mode, UWorld& World, APlayerController& Player,
            UGameViewportClient& Viewport, SWindow& Window)
        {
            auto& Slate = FSlateApplication::Get();
            const auto Phone = FindDesktopSettingsPart(Window.GetContent(), TEXT("FrontRooms.Pause.Settings.PhonePreview"));
            const auto HasPhone = [&Slate, &Phone]
            {
                const auto Focus = Slate.GetKeyboardFocusedWidget();
                return Phone && Focus && Focus->GetType() == FName(TEXT("SFrontRoomsPauseOverlay"));
            };
            int32 Tone = 0;
            GConfig->GetInt(TEXT("FrontRooms.Phone"), TEXT("Screen"), Tone, GGameUserSettingsIni);
            switch (PhonePadStage)
            {
            case EPhonePadStage::Comfort:
                if (Now - OpenedAt < .55) return false;
                Mode.StepSettingsTab(Player, 1);
                PhonePadStage = EPhonePadStage::Open;
                OpenedAt = Now;
                return false;
            case EPhonePadStage::Open:
            case EPhonePadStage::Reopen:
                if (Now - OpenedAt < .55 || Mode.GetPauseTabForTest() != 1) return false;
                if (const auto Row = FindPhoneScreenRow(Window.GetContent()); Row &&
                    Row->GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting")) &&
                    (Row->HasKeyboardFocus() || Slate.SetKeyboardFocus(Row, EFocusCause::Navigation)))
                {
                    if (!Mode.HandleDesktopSettingsPreviewKey(EKeys::SpaceBar)) return false;
                    if (PhonePadStage == EPhonePadStage::Open)
                    {
                        if (!Test.TestTrue(TEXT("The actual paused phone preview is open from the Comfort phone screen row"),
                            HasPhone() && World.IsPaused() && Tone == 0)) return true;
                        SlateRight(true);
                        PhonePadStage = EPhonePadStage::FirstStep;
                    }
                    else PhonePadStage = EPhonePadStage::Held;
                    OpenedAt = Now;
                }
                return false;
            case EPhonePadStage::FirstStep:
                if (!Tone && Now - OpenedAt < .24) return false;
                if (!Test.TestEqual(TEXT("Actual fullscreen D-pad input advances immediately to LIGHT"), Tone, 1)) return true;
                PhonePadStage = EPhonePadStage::Repeat;
                return false;
            case EPhonePadStage::Repeat:
                if (Tone != 2 && Now - OpenedAt < .8) return false;
                if (!Test.TestEqual(TEXT("Hold advances to DARK without a second press"), Tone, 2)) return true;
                if (!Capture.Ready(Test, Viewport, TEXT("settings-phone-pad-dark"), 20656951, 2)) return false;
                if (!Mode.HandleDesktopSettingsPreviewKey(EKeys::Escape)) return false;
                if (!Test.TestTrue(TEXT("The phone row regains focus and Settings stays paused"), !HasPhone() && World.IsPaused())) return true;
                // Use keyboard on the focused Comfort row to return to LIGHT while the D-pad remains held.
                Slate.ProcessKeyDownEvent(FKeyEvent(EKeys::Left, FModifierKeysState(), 0, false, 0, 0));
                Slate.ProcessKeyUpEvent(FKeyEvent(EKeys::Left, FModifierKeysState(), 0, false, 0, 0));
                PhonePadStage = EPhonePadStage::Reopen;
                OpenedAt = Now;
                return false;
            case EPhonePadStage::Held:
                if (Now - OpenedAt < .55) return false;
                if (!Test.TestTrue(TEXT("Fullscreen reopening ignores an inherited D-pad hold"), HasPhone() && Tone == 1)) return true;
                SlateRight(false);
                Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftY, FModifierKeysState(), 0, false, 0, 0, .8f));
                PhonePadStage = EPhonePadStage::Stick;
                OpenedAt = Now;
                return false;
            case EPhonePadStage::Stick:
                if (Tone != 0 && Now - OpenedAt < .24) return false;
                if (!Test.TestEqual(TEXT("Fullscreen upper-stick input returns the real option to AUTO"), Tone, 0)) return true;
                Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_LeftY, FModifierKeysState(), 0, false, 0, 0, 0.f));
                PhonePadStage = EPhonePadStage::Finish;
                return false;
            case EPhonePadStage::Finish:
                if (!Capture.Ready(Test, Viewport, TEXT("settings-phone-pad-auto"), 20656951, 2)) return false;
                Mode.HandleDesktopSettingsPreviewKey(EKeys::Escape);
                Tap(Player, Viewport, EKeys::Escape);
                PhonePadStage = EPhonePadStage::Resume;
                return false;
            case EPhonePadStage::Resume:
                return Test.TestTrue(TEXT("Leaving the actual Settings screen restores movement"),
                    !Mode.IsCampaignPaused() && !World.IsPaused() && !Player.IsMoveInputIgnored());
            }
            return false;
        }

        bool VerifyComfortPressRail()
        {
            FString Directory;
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), Directory);
            FImage Screenshot;
            const FString Path = FPaths::ConvertRelativePathToFull(Directory) / (FString(ComfortPressFrame) + TEXT(".png"));
            if (!Test.TestTrue(TEXT("Tab redeal press frame contains the live Settings viewport"),
                FImageUtils::LoadImage(*Path, Screenshot) && Screenshot.SizeX == 1920 && Screenshot.SizeY == 1080)) return false;
            Screenshot.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
            const auto Pixels = Screenshot.AsBGRA8();
            if (bTestGamepadGlyphs)
            {
                const int32 X = FMath::RoundToInt(PressedGlyphAt.X);
                const int32 Y = FMath::RoundToInt(PressedGlyphAt.Y);
                const FColor Fill = Pixels[(Y + 12) * Screenshot.SizeX + X + 6];
                const FColor Downstroke = Pixels[(Y + 4) * Screenshot.SizeX + X + 17];
                if (!Test.TestTrue(TEXT("Real shoulder tap keeps the raised paper fill and one-pixel press offset on the first redeal frame"),
                    Fill.R > 210 && Fill.G > 205 && Downstroke.R > 180)) return false;
            }
            FIntPoint Min(1920, 1080), Max(-1, -1);
            int32 PaintedPixels = 0;
            for (int32 Y = 256; Y < 318; ++Y)
            {
                for (int32 X = 64; X < 108; ++X)
                {
                    const FColor Pixel = Pixels[Y * Screenshot.SizeX + X];
                    if (Pixel.R <= 170 || Pixel.G <= 150 || Pixel.B >= 108 || Pixel.G - Pixel.B <= 60) continue;
                    Min = FIntPoint(FMath::Min(Min.X, X), FMath::Min(Min.Y, Y));
                    Max = FIntPoint(FMath::Max(Max.X, X), FMath::Max(Max.Y, Y));
                    ++PaintedPixels;
                }
            }
            // The pinned Unity normal_04_comfort_deal_f00.png has a 4x48 rail at x=72, y=264.
            return Test.TestTrue(FString::Printf(TEXT("The Comfort redeal already paints the fixed focus rail at (72,264); observed %s to %s, %d pixels"),
                *Min.ToString(), *Max.ToString(), PaintedPixels),
                FMath::Abs(Min.X - 72) <= 1 && FMath::Abs(Max.X - 75) <= 1 &&
                FMath::Abs(Min.Y - 264) <= 1 && FMath::Abs(Max.Y - 311) <= 1 && PaintedPixels >= 184);
        }

        static void Tap(APlayerController& Player, const UGameViewportClient& Viewport, FKey Key)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            for (const auto Event : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        inline static constexpr const TCHAR* ComfortPressFrame = TEXT("settings-comfort-redeal-press");
        inline static constexpr const TCHAR* FrameNames[] = { TEXT("settings-graphics"), TEXT("settings-comfort"),
            TEXT("settings-controls"), TEXT("settings-assist") };
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Capture;
        const double Deadline = FPlatformTime::Seconds() + 70.;
        double NextStart = 0., OpenedAt = 0., CameraHandoffAt = -1.;
        int32 Tab = 0;
        bool bOpened = false, bMeasured = false, bPreviewExpected = false, bRestoredFromPeek = false;
        bool bRedealRailPending = false;
        const ECase RunCase;
        bool bControllerBoardOpened = false, bBoardExitResuming = false;
        TSharedPtr<SWidget> DepartingBoardList;
        FVector2D BoardExitExtent = FVector2D::ZeroVector, BoardExitOrigin = FVector2D::ZeroVector;
        uint64 BoardExitFrame = 0;
        bool bMeasuredDeparture = false, bDepartureCaptured = false;
        const bool bTestGamepadGlyphs = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsSettingsTestGamepadGlyphs"));
        FInputDeviceId TestGamepad = INPUTDEVICEID_NONE;
        FVector2D PressedGlyphAt = FVector2D::ZeroVector;
        EPhonePadStage PhonePadStage = EPhonePadStage::Comfort;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopSettingsFramesTest, "FrontRooms.Settings.Play.DesktopParityFrames",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDesktopSettingsFramesTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopSettingsFrames>(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopPhonePreviewPlayTest, "FrontRooms.Settings.Play.DesktopPhonePreview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDesktopPhonePreviewPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopSettingsFrames>(*this, FDesktopSettingsFrames::ECase::PhonePad));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopControlsBoardExitPlayTest, "FrontRooms.Settings.Play.DesktopControlsBoardExit",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDesktopControlsBoardExitPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopSettingsFrames>(*this, FDesktopSettingsFrames::ECase::BoardExit));
    return true;
}

#endif
