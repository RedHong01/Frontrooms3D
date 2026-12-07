#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsControlsSlate.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopUseBinding.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsViewportAudit.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/PrimitiveComponent.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/StrongObjectPtr.h"
#include "FrontRoomsTouchDisplay.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Widgets/SWindow.h"

namespace
{
    using FBoardWidget = FrontRoomsControlsSlate::SFrontRoomsControlsBoard;

    TSharedPtr<SWidget> FindUseRebindWidget(const TSharedRef<SWidget>& Root, FName Tag)
    {
        if (!Root->GetVisibility().IsVisible()) return nullptr;
        if (Root->GetTag() == Tag) return Root;
        if (auto* Children = Root->GetChildren())
            for (int32 I = 0; I < Children->Num(); ++I)
                if (auto Found = FindUseRebindWidget(Children->GetChildAt(I), Tag)) return Found;
        return nullptr;
    }

    bool AimAtStationPlan(FAutomationTestBase& Test, AFrontRoomsCampaignMode& Mode, APlayerController& Player)
    {
        const auto* Runtime = Mode.GetRuntimeWorld();
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
        const auto* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
        const auto* Station = Runtime ? Runtime->GetOpeningStation() : nullptr;
        const auto* Target = Station ? Station->PlacardTarget.Get() : nullptr;
        if (!Test.TestTrue(TEXT("The real campaign has its reception placard and player camera"), Camera && Target))
            return false;

        // Use the mounted paper face and proven live reception camera position.
        const FVector Centre = Target->Bounds.Origin;
        const FVector Eye = Centre + Station->PlacardPose.GetRotation().GetForwardVector() * 140.;
        const FVector CameraOffset = Camera->GetComponentLocation() - Pawn->GetActorLocation();
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        if (!Test.TestTrue(TEXT("Place the actual player in front of the mounted evacuation plan"),
            Pawn->SetActorLocation(Eye - CameraOffset, false, nullptr, ETeleportType::TeleportPhysics))) return false;
        Player.SetControlRotation((Centre - Eye).Rotation());
        return true;
    }

    class FDesktopUseRebindRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopUseRebindRun(FAutomationTestBase& InTest, bool bRequireRestored)
            : Test(InTest), bCheckRestored(bRequireRestored), Deadline(FPlatformTime::Seconds() + 120.) {}

        ~FDesktopUseRebindRun() override
        {
            if (auto* Player = ObservedPlayer.Get())
            {
                if (Observer) Player->PopInputComponent(Observer.Get());
                if (Player->PlayerInput && OldKey.IsValid())
                {
                    const FName Interact(TEXT("Interact"));
                    const auto NewKey = FrontRoomsDesktopUseBinding::Current(*Player);
                    if (NewKey.IsValid() && NewKey != OldKey)
                    {
                        Player->PlayerInput->RemoveActionMapping(FInputActionKeyMapping(Interact, NewKey));
                        Player->PlayerInput->AddActionMapping(FInputActionKeyMapping(Interact, OldKey));
                    }
                }
            }
            if (bSnapshot && GConfig)
            {
                if (bHadPreference)
                    GConfig->SetString(TEXT("FrontRooms.Controls"), TEXT("UseKeyboard"), *Preference, GGameUserSettingsIni);
                else GConfig->RemoveKey(TEXT("FrontRooms.Controls"), TEXT("UseKeyboard"), GGameUserSettingsIni);
                GConfig->Flush(false, GGameUserSettingsIni);
            }
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop USE rebind timed out in phase %d."), int32(Phase)));
                return true;
            }
            const auto* Engine = GEngine;
            auto* Viewport = Engine ? Engine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport || !Window) return false;

            if (Phase == EPhase::Start)
            {
                if (Mode->IsAtTitle())
                {
                    const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                    if (Camera && Camera->CanAcceptStart() && Now >= NextStartKey)
                    {
                        Tap(*Player, *Viewport, EKeys::SpaceBar);
                        NextStartKey = Now + .75;
                    }
                    return false;
                }
                if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() || !Mode->GetRuntimeWorld() ||
                    World->IsPaused() || !Player->PlayerInput || Player->IsMoveInputIgnored()) return false;
                if (StartedAt < 0.) StartedAt = Now;
                if (Now - StartedAt < .4) return false;
                if (bCheckRestored)
                {
                    if (!Test.TestEqual(TEXT("A fresh campaign controller restored USE before gameplay"),
                        FrontRoomsDesktopUseBinding::Current(*Player), EKeys::F)) return true;
                    ObservedPlayer = Player;
                    Attach(*Player);
                    Phase = EPhase::Aim;
                    return false;
                }
                Tap(*Player, *Viewport, EKeys::Escape);
                Phase = EPhase::Pause;
                return false;
            }

            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindUseRebindWidget(Window->GetContent(), FName(Tag));
            };
            const auto Keyboard = Find(TEXT("FrontRooms.Pause.Controls.KeyboardRow"));
            const auto Keys = StaticCastSharedPtr<FBoardWidget>(Find(TEXT("FrontRooms.Pause.Controls.KeyboardBoard")));
            const auto Change = Find(TEXT("FrontRooms.Pause.Controls.ChangeUse"));
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();

            switch (Phase)
            {
                case EPhase::Pause:
                    if (!bPaused || !Find(TEXT("FrontRooms.Pause.SettingsScroll"))) return false;
                    Phase = EPhase::Tabs;
                    NextTabKey = Now;
                    return false;
                case EPhase::Tabs:
                    if (Mode->GetPauseTabForTest() == 2)
                    {
                        if (!Arranged(Keyboard)) return false;
                        if (EnteredTabAt < 0.) EnteredTabAt = Now;
                        if (Now - EnteredTabAt < .35) return false;
                        if (!Activate(Keyboard)) return false;
                        Phase = EPhase::Keyboard;
                        return false;
                    }
                    if (Now >= NextTabKey)
                    {
                        Tap(*Player, *Viewport, EKeys::E);
                        NextTabKey = Now + .22;
                    }
                    return false;
                case EPhase::Keyboard:
                    if (!Arranged(Keys)) return false;
                    if (ArrangedBoardAt < 0.) ArrangedBoardAt = Now;
                    if (Now - ArrangedBoardAt < .65) return false;
                    OldKey = FrontRoomsDesktopUseBinding::Current(*Player);
                    if (!Test.TestEqual(TEXT("Fixture has the stock live USE key"), OldKey, EKeys::E)) return true;
                    Test.TestTrue(TEXT("The campaign remains paused on the live keyboard graph"), bPaused);
                    ObservedPlayer = Player;
                    bHadPreference = GConfig && GConfig->GetString(TEXT("FrontRooms.Controls"), TEXT("UseKeyboard"),
                        Preference, GGameUserSettingsIni);
                    bSnapshot = true;
                    Attach(*Player);
                    FSlateApplication::Get().SetKeyboardFocus(Keyboard, EFocusCause::SetDirectly);
                    for (const FKey Direction : {EKeys::Right, EKeys::Left})
                    {
                        for (int32 Step = 0; Step < 10 && Keys->GetSelectedCopy().Title != TEXT("USE"); ++Step)
                        {
                            SlateKey(Direction, true);
                            SlateKey(Direction, false);
                        }
                    }
                    if (!Test.TestEqual(TEXT("Select USE by navigating the mounted graph"), Keys->GetSelectedCopy().Title,
                        FString(TEXT("USE")))) return true;
                    Phase = EPhase::Use;
                    return false;
                case EPhase::Use:
                    if (!Arranged(Change)) return false;
                    Test.TestEqual(TEXT("Selected the actual keyboard USE callout"), Keys->GetSelectedCopy().Title, FString(TEXT("USE")));
                    SlateKey(EKeys::Enter, true);
                    SlateKey(EKeys::Enter, false);
                    Phase = EPhase::Listening;
                    return false;
                case EPhase::Listening:
                {
                    if (!Keys || Keys->GetSelectedCopy().Note != TEXT("PRESS A KEY")) return false;
                    SlateKey(EKeys::Tab, true);
                    SlateKey(EKeys::Tab, false);
                    Test.TestEqual(TEXT("Reserved PHONE key cannot replace USE"), FrontRoomsDesktopUseBinding::Current(*Player), OldKey);
                    Test.TestEqual(TEXT("Reserved capture did not reach the real Interact press"), Presses, 0);
                    SlateKey(EKeys::F, true);
                    Test.TestEqual(TEXT("A candidate down event does not yet modify USE"), FrontRoomsDesktopUseBinding::Current(*Player), OldKey);
                    SlateKey(EKeys::F, false);
                    Test.TestEqual(TEXT("Candidate key release updates live local PlayerInput"), FrontRoomsDesktopUseBinding::Current(*Player), EKeys::F);
                    Test.TestEqual(TEXT("Capture sent no synthetic press or release"), Presses + Releases, 0);
                    Test.TestTrue(TEXT("Fixed PHONE capture did not unpause the game"), bPaused);
                    FString Saved;
                    Test.TestTrue(TEXT("Accepted capture writes the local USE preference"), GConfig &&
                        GConfig->GetString(TEXT("FrontRooms.Controls"), TEXT("UseKeyboard"), Saved, GGameUserSettingsIni) &&
                        Saved == TEXT("F"));
                    Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Fold;
                    return false;
                }
                case EPhase::Fold:
                    if (Keys) return false;
                    if (!Test.TestTrue(TEXT("Escape from accepted capture folds the board first"), bPaused)) return true;
                    Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Resume;
                    return false;
                case EPhase::Resume:
                    if (bPaused || Find(TEXT("FrontRooms.Pause.SettingsScroll")) || Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll")))
                        return false;
                    Phase = EPhase::Aim;
                    return false;
                case EPhase::Aim:
                    if (!AimAtStationPlan(Test, *Mode, *Player)) return true;
                    ProbeAt = Now;
                    Phase = EPhase::Settle;
                    return false;
                case EPhase::Settle:
                {
                    if (Now - ProbeAt < .25) return false;
                    const auto* Runtime = Mode->GetRuntimeWorld();
                    const auto* Gate = Runtime ? Runtime->GetReception() : nullptr;
                    if (!Gate || Gate->GetPrompt().IsEmpty())
                    {
                        if (Now - ProbeAt < 4.) return false;
                        Test.AddError(TEXT("The live reception did not show the evacuation plan interaction."));
                        return true;
                    }
                    Test.TestEqual(TEXT("The visible USE key resolves through the local player binding"),
                        FrontRoomsTitleControlsLegend::GetUseKey(FrontRoomsTitleControlsLegend::EInputDevice::KeyboardMouse, Player),
                        FString(TEXT("F")));
                    Key(*Player, *Viewport, EKeys::E, IE_Pressed);
                    ProbeAt = Now;
                    Phase = EPhase::OldDown;
                    return false;
                }
                case EPhase::OldDown:
                    if (Now - ProbeAt < .08) return false;
                    Key(*Player, *Viewport, EKeys::E, IE_Released);
                    ProbeAt = Now;
                    Phase = EPhase::OldKey;
                    return false;
                case EPhase::OldKey:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestEqual(TEXT("Old key does not resolve the actual native Interact action"), Presses + Releases, 0);
                    Test.TestFalse(TEXT("Old key leaves the mounted evacuation plan closed"), IsPlanOpen(*Mode));
                    Key(*Player, *Viewport, EKeys::F, IE_Pressed);
                    ProbeAt = Now;
                    Phase = EPhase::NewDown;
                    return false;
                case EPhase::NewDown:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestEqual(TEXT("USE gets the new key press before its release"), Presses, 1);
                    Test.TestEqual(TEXT("No release leaks before the new key goes up"), Releases, 0);
                    Test.TestTrue(TEXT("The real press opens the mounted evacuation plan"), IsPlanOpen(*Mode));
                    Key(*Player, *Viewport, EKeys::F, IE_Released);
                    ProbeAt = Now;
                    Phase = EPhase::NewKey;
                    return false;
                case EPhase::NewKey:
                    if (Now - ProbeAt < .25) return false;
                    Test.TestEqual(TEXT("Real replacement key reaches Interact press once"), Presses, 1);
                    Test.TestEqual(TEXT("Real replacement key reaches Interact release once"), Releases, 1);
                    Test.TestTrue(TEXT("Remapped gameplay USE opens the actual reception evacuation plan"), IsPlanOpen(*Mode));
                    return true;
                default: return false;
            }
        }

    private:
        enum class EPhase { Start, Pause, Tabs, Keyboard, Use, Listening, Fold, Resume, Aim, Settle, OldDown, OldKey, NewDown, NewKey };
        FAutomationTestBase& Test;
        bool bCheckRestored;
        EPhase Phase = EPhase::Start;
        double Deadline, StartedAt = -1., NextStartKey = 0., NextTabKey = 0., EnteredTabAt = -1., ArrangedBoardAt = -1., ProbeAt = 0.;
        TWeakObjectPtr<APlayerController> ObservedPlayer;
        TStrongObjectPtr<UInputComponent> Observer;
        FKey OldKey;
        FString Preference;
        bool bSnapshot = false, bHadPreference = false;
        int32 Presses = 0, Releases = 0;

        void Attach(APlayerController& Player)
        {
            Observer.Reset(NewObject<UInputComponent>(&Player));
            const FName Interact(TEXT("Interact"));
            FInputActionBinding Down(Interact, IE_Pressed), Up(Interact, IE_Released);
            Down.bConsumeInput = false;
            Up.bConsumeInput = false;
            Down.bExecuteWhenPaused = true;
            Up.bExecuteWhenPaused = true;
            Down.ActionDelegate.GetDelegateForManualSet().BindLambda([this] { ++Presses; });
            Up.ActionDelegate.GetDelegateForManualSet().BindLambda([this] { ++Releases; });
            Observer->AddActionBinding(MoveTemp(Down));
            Observer->AddActionBinding(MoveTemp(Up));
            Player.PushInputComponent(Observer.Get());
        }

    public:
        static void SlateKey(FKey Key, bool bDown)
        {
            const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
            if (bDown) FSlateApplication::Get().ProcessKeyDownEvent(Event);
            else FSlateApplication::Get().ProcessKeyUpEvent(Event);
        }

        static bool Arranged(const TSharedPtr<SWidget>& Widget)
        {
            return Widget && Widget->GetCachedGeometry().GetLocalSize().GetMin() > 0.;
        }

        static void Key(APlayerController& Player, const UGameViewportClient& Viewport, FKey Key, EInputEvent Event)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, Key, Event, FPlatformTime::Cycles64()));
        }

        static void Tap(APlayerController& Player, const UGameViewportClient& Viewport, FKey Input)
        {
            Key(Player, Viewport, Input, IE_Pressed);
            Key(Player, Viewport, Input, IE_Released);
        }

        static bool Activate(const TSharedPtr<SWidget>& Widget)
        {
            auto& Slate = FSlateApplication::Get();
            if (!Widget->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Widget, EFocusCause::Navigation))
                return false;
            SlateKey(EKeys::Enter, true);
            SlateKey(EKeys::Enter, false);
            return true;
        }

        static bool IsPlanOpen(AFrontRoomsCampaignMode& Mode)
        {
            const auto* Runtime = Mode.GetRuntimeWorld();
            const auto* Gate = Runtime ? Runtime->GetReception() : nullptr;
            return Gate && Gate->IsCloseUpOpen() && Gate->GetCloseUpPlanTexture();
        }



    };

    class FDesktopPadUseBackRun final : public IAutomationLatentCommand
    {
    public:
        FDesktopPadUseBackRun(FAutomationTestBase& InTest, bool bRequireRestored)
            : Test(InTest), bRestored(bRequireRestored), Deadline(FPlatformTime::Seconds() + 120.) {}

        ~FDesktopPadUseBackRun() override
        {
            if (auto* Player = ObservedPlayer.Get())
            {
                if (Observer) Player->PopInputComponent(Observer.Get());
                if (Player->PlayerInput)
                    for (const auto& Saved : InitialMappings)
                    {
                        const auto Current = Player->PlayerInput->GetKeysForAction(Saved.ActionName);
                        for (const auto& Mapping : Current) Player->PlayerInput->RemoveActionMapping(Mapping);
                        Player->PlayerInput->AddActionMapping(Saved);
                    }
            }
            if (!bSnapshot || !GConfig) return;
            if (bHadPreference) GConfig->SetBool(Section, Preference, bSaved, GGameUserSettingsIni);
            else GConfig->RemoveKey(Section, Preference, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }

        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop Pad USE and BACK timed out in phase %d."), int32(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Mode || !Player || !Viewport->Viewport || !Window) return false;

            const auto Find = [&Window](const TCHAR* Tag)
            {
                return FindUseRebindWidget(Window->GetContent(), FName(Tag));
            };
            const auto Row = Find(TEXT("FrontRooms.Pause.Controls.ControllerRow"));
            const auto Board = StaticCastSharedPtr<FBoardWidget>(Find(TEXT("FrontRooms.Pause.Controls.ControllerBoard")));
            const bool bPaused = Mode->IsCampaignPaused() && World->IsPaused() && Player->IsMoveInputIgnored();

            switch (Phase)
            {
                case EPhase::Start:
                    if (Mode->IsAtTitle())
                    {
                        const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        if (Camera && Camera->CanAcceptStart() && Now >= NextTap)
                        {
                            FDesktopUseRebindRun::Tap(*Player, *Viewport, EKeys::Gamepad_FaceButton_Bottom);
                            NextTap = Now + .75;
                        }
                        return false;
                    }
                    if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() || !Mode->GetRuntimeWorld() ||
                        World->IsPaused() || !Player->PlayerInput || Player->IsMoveInputIgnored()) return false;
                    if (Now < NextTap) return false;
                    if (!ExpectMapping(*Player, bRestored)) return true;
                    Attach(*Player);
                    if (bRestored)
                    {
                        Phase = EPhase::Aim;
                        return false;
                    }
                    FDesktopUseRebindRun::Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Tabs;
                    return false;
                case EPhase::Tabs:
                    if (!bPaused || !Find(TEXT("FrontRooms.Pause.SettingsScroll"))) return false;
                    if (Mode->GetPauseTabForTest() != 2)
                    {
                        if (Now >= NextTap)
                        {
                            FDesktopUseRebindRun::Tap(*Player, *Viewport, EKeys::E);
                            NextTap = Now + .22;
                        }
                        return false;
                    }
                    if (!FDesktopUseRebindRun::Arranged(Row)) return false;
                    if (OpenedAt < 0.) OpenedAt = Now;
                    if (Now - OpenedAt < .35) return false;
                    {
                        const bool bNintendo = FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad) ==
                            FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
                        Confirm = bNintendo ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
                        Cancel = bNintendo ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
                        if (!FSlateApplication::Get().SetKeyboardFocus(Row, EFocusCause::Navigation)) return false;
                        SlateTap(Confirm);
                    }
                    OpenedAt = Now;
                    Phase = EPhase::Board;
                    return false;
                case EPhase::Board:
                    if (!FDesktopUseRebindRun::Arranged(Board) || Now - OpenedAt < .65) return false;
                    for (const FKey Direction : {EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Left})
                        for (int32 I = 0; I < 10 && Board->GetSelectedCopy().Title != TEXT("USE"); ++I) SlateTap(Direction);
                    if (!Test.TestEqual(TEXT("The active controller diagram selects USE"), Board->GetSelectedCopy().Title,
                        FString(TEXT("USE")))) return true;
                    if (!Test.TestTrue(TEXT("The initially highlighted USE exposes the actual CHANGE action"),
                        Find(TEXT("FrontRooms.Pause.Controls.ChangeUse")).IsValid())) return true;
                    SlateTap(Confirm);
                    Phase = EPhase::Listen;
                    return false;
                case EPhase::Listen:
                    if (!Board) return false;
                    if (!Test.TestEqual(TEXT("Fixed platform confirm arms the selected action"), Board->GetSelectedCopy().Note,
                        FString(TEXT("PRESS A BUTTON")))) return true;
                    if (!bCancelledMenu)
                    {
                        SlateTap(EKeys::Gamepad_Special_Right);
                        Test.TestTrue(TEXT("Fixed Menu cancels listening without closing Settings"), bPaused &&
                            Board->GetSelectedCopy().Note != TEXT("PRESS A BUTTON"));
                        if (!ExpectMapping(*Player, false)) return true;
                        bCancelledMenu = true;
                        SlateTap(Confirm);
                        return false;
                    }
                    FDesktopUseRebindRun::SlateKey(EKeys::Gamepad_FaceButton_Right, true);
                    if (!ExpectMapping(*Player, false)) return true;
                    FDesktopUseRebindRun::SlateKey(EKeys::Gamepad_FaceButton_Right, false);
                    Phase = EPhase::Ask;
                    return false;
                case EPhase::Ask:
                    if (!Board) return false;
                    if (!Test.TestEqual(TEXT("Releasing the occupied button shows the real swap question"), Board->GetSelectedCopy().Note,
                        FString(TEXT("SWAP WITH BACK?")))) return true;
                    if (!ExpectMapping(*Player, false)) return true;
                    if (!bCancelledAsk)
                    {
                        SlateTap(Cancel);
                        Test.TestTrue(TEXT("Platform Back cancels the swap question and leaves the board open"), bPaused &&
                            Board->GetSelectedCopy().Note != TEXT("SWAP WITH BACK?"));
                        bCancelledAsk = true;
                        SlateTap(Confirm);
                        Phase = EPhase::Listen;
                        return false;
                    }
                    if (bResetOnce && !Capture.Ready(Test, *Viewport, TEXT("settings-controller-swap-question"), Seed(*World))) return false;
                    FDesktopUseRebindRun::SlateKey(Confirm, true);
                    if (!ExpectMapping(*Player, false)) return true;
                    FDesktopUseRebindRun::SlateKey(Confirm, false);
                    if (!ExpectMapping(*Player, true)) return true;
                    Test.TestEqual(TEXT("Settings emitted neither gameplay action"), UseDown + UseUp + BackDown + BackUp, 0);
                    {
                        bool bSavedNow = false;
                        Test.TestTrue(TEXT("The pair saves in the same local preference transaction"), GConfig &&
                            GConfig->GetBool(Section, Preference, bSavedNow, GGameUserSettingsIni) && bSavedNow);
                    }
                    if (!bResetOnce)
                    {
                        SlateTap(EKeys::BackSpace);
                        if (!ExpectMapping(*Player, false)) return true;
                        bool bIgnored = false;
                        Test.TestFalse(TEXT("Reset removes the override"), GConfig &&
                            GConfig->GetBool(Section, Preference, bIgnored, GGameUserSettingsIni));
                        bResetOnce = true;
                        SlateTap(Confirm);
                        Phase = EPhase::Listen;
                        return false;
                    }
                    SlateTap(Cancel);
                    Phase = EPhase::Fold;
                    return false;
                case EPhase::Fold:
                    if (Board) return false;
                    if (!Test.TestTrue(TEXT("Fixed platform Back folds only the board after a game binding swap"), bPaused)) return true;
                    FDesktopUseRebindRun::Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Resume;
                    return false;
                case EPhase::Resume:
                    if (bPaused || Find(TEXT("FrontRooms.Pause.SettingsScroll")) || Find(TEXT("FrontRooms.Pause.ClosingSettingsScroll")))
                        return false;
                    Phase = EPhase::Aim;
                    return false;
                case EPhase::Aim:
                    if (!AimAtStationPlan(Test, *Mode, *Player)) return true;
                    CheckLabels(*Player);
                    ProbeAt = Now;
                    Phase = EPhase::Ready;
                    return false;
                case EPhase::Ready:
                {
                    if (Now - ProbeAt < .25) return false;
                    const auto* Runtime = Mode->GetRuntimeWorld();
                    const auto* Gate = Runtime ? Runtime->GetReception() : nullptr;
                    if (!Gate || Gate->GetPrompt().IsEmpty())
                    {
                        if (Now - ProbeAt < 4.) return false;
                        Test.AddError(TEXT("The live reception did not offer its mounted evacuation plan."));
                        return true;
                    }
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Bottom, IE_Pressed);
                    ProbeAt = Now;
                    Phase = EPhase::OldUse;
                    return false;
                }
                case EPhase::OldUse:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestTrue(TEXT("Old USE now only presses BACK and leaves the plan shut"), BackDown == 1 && UseDown == 0 &&
                        !FDesktopUseRebindRun::IsPlanOpen(*Mode));
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Bottom, IE_Released);
                    ProbeAt = Now;
                    Phase = EPhase::Open;
                    return false;
                case EPhase::Open:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestEqual(TEXT("Old USE release now only releases BACK"), BackUp, 1);
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Right, IE_Pressed);
                    ProbeAt = Now;
                    Phase = EPhase::UseDown;
                    return false;
                case EPhase::UseDown:
                    if (Now - ProbeAt < .08) return false;
                    if (!Capture.Ready(Test, *Viewport, TEXT("settings-controller-remapped-reception-plan"), Seed(*World))) return false;
                    Test.TestTrue(TEXT("New USE presses once and opens the real evacuation-plan overlay"),
                        UseDown == 1 && UseUp == 0 && BackDown == 1 && FDesktopUseRebindRun::IsPlanOpen(*Mode));
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Right, IE_Released);
                    ProbeAt = Now;
                    Phase = EPhase::Close;
                    return false;
                case EPhase::Close:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestTrue(TEXT("New USE releases once and leaves the plan open"),
                        UseUp == 1 && BackUp == 1 && FDesktopUseRebindRun::IsPlanOpen(*Mode));
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Bottom, IE_Pressed);
                    ProbeAt = Now;
                    Phase = EPhase::BackDown;
                    return false;
                case EPhase::BackDown:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestTrue(TEXT("New BACK presses once and closes only the real overlay"),
                        BackDown == 2 && BackUp == 1 && UseDown == 1 && !Mode->IsCampaignPaused() &&
                        !FDesktopUseRebindRun::IsPlanOpen(*Mode));
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Bottom, IE_Released);
                    ProbeAt = Now;
                    Phase = EPhase::Done;
                    return false;
                case EPhase::Done:
                    if (Now - ProbeAt < .08) return false;
                    Test.TestTrue(TEXT("Each paired gameplay release arrived exactly once"),
                        BackDown == 2 && BackUp == 2 && UseDown == 1 && UseUp == 1);
                    return true;
            }
            return false;
        }

    private:
        enum class EPhase { Start, Tabs, Board, Listen, Ask, Fold, Resume, Aim, Ready, OldUse, Open, UseDown, Close, BackDown, Done };
        static constexpr TCHAR Section[] = TEXT("FrontRooms.Controls");
        static constexpr TCHAR Preference[] = TEXT("PadUseBackSwapped");
        FAutomationTestBase& Test;
        const bool bRestored;
        const double Deadline;
        double NextTap = 0., OpenedAt = -1., ProbeAt = 0.;
        TWeakObjectPtr<APlayerController> ObservedPlayer;
        TStrongObjectPtr<UInputComponent> Observer;
        TArray<FInputActionKeyMapping, TInlineAllocator<2>> InitialMappings;
        FKey Confirm, Cancel;
        FrontRoomsViewportAudit::FFrame Capture;
        bool bSnapshot = false, bSaved = false, bHadPreference = false;
        bool bCancelledMenu = false, bCancelledAsk = false, bResetOnce = false;
        int32 UseDown = 0, UseUp = 0, BackDown = 0, BackUp = 0;
        EPhase Phase = EPhase::Start;

        static int32 Seed(const UWorld& World)
        {
            return FCString::Atoi(World.URL.GetOption(TEXT("Seed="), TEXT("0")));
        }

        static void SlateTap(FKey Key)
        {
            FDesktopUseRebindRun::SlateKey(Key, true);
            FDesktopUseRebindRun::SlateKey(Key, false);
        }

        bool ExpectMapping(const APlayerController& Player, bool bSwapped)
        {
            using namespace FrontRoomsDesktopPadBinding;
            return Test.TestTrue(TEXT("The live pawn’s local USE and BACK mappings have the expected physical buttons"),
                CanSwap(Player) && Key(&Player, EAction::Use) == Default(bSwapped ? EAction::Back : EAction::Use) &&
                Key(&Player, EAction::Back) == Default(bSwapped ? EAction::Use : EAction::Back));
        }

        void CheckLabels(const APlayerController& Player)
        {
            using namespace FrontRoomsTitleControlsLegend;
            Test.TestEqual(TEXT("Xbox shows the exchanged USE label"), GetUseKey(EInputDevice::Xbox, &Player), FString(TEXT("B")));
            Test.TestEqual(TEXT("Xbox shows the exchanged BACK label"), GetBackKey(EInputDevice::Xbox, &Player), FString(TEXT("A")));
            Test.TestEqual(TEXT("PlayStation shows the exchanged USE label"), GetUseKey(EInputDevice::PlayStation, &Player), FString(TEXT("CIRCLE")));
            Test.TestEqual(TEXT("PlayStation shows the exchanged BACK label"), GetBackKey(EInputDevice::PlayStation, &Player), FString(TEXT("CROSS")));
            Test.TestEqual(TEXT("Nintendo shows the exchanged USE label"), GetUseKey(EInputDevice::Nintendo, &Player), FString(TEXT("A")));
            Test.TestEqual(TEXT("Nintendo shows the exchanged BACK label"), GetBackKey(EInputDevice::Nintendo, &Player), FString(TEXT("B")));
        }

        void Attach(APlayerController& Player)
        {
            ObservedPlayer = &Player;
            bHadPreference = GConfig && GConfig->GetBool(Section, Preference, bSaved, GGameUserSettingsIni);
            bSnapshot = true;
            Observer.Reset(NewObject<UInputComponent>(&Player));
            const FName Use(TEXT("FrontRoomsPadInteract"));
            const FName Back(TEXT("FrontRoomsPadCloseUpBack"));
            const auto Add = [this](FName Action, EInputEvent Event, int32& Count)
            {
                FInputActionBinding Binding(Action, Event);
                Binding.bConsumeInput = false;
                Binding.bExecuteWhenPaused = true;
                Binding.ActionDelegate.GetDelegateForManualSet().BindLambda([Counter = &Count] { ++*Counter; });
                Observer->AddActionBinding(MoveTemp(Binding));
            };
            for (const FName Action : {Use, Back})
                for (const auto& Mapping : Player.PlayerInput->GetKeysForAction(Action)) InitialMappings.Add(Mapping);
            Add(Use, IE_Pressed, UseDown);
            Add(Use, IE_Released, UseUp);
            Add(Back, IE_Pressed, BackDown);
            Add(Back, IE_Released, BackUp);
            Player.PushInputComponent(Observer.Get());
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopUseRebindPlayTest, "FrontRooms.Settings.Play.DesktopUseRebind",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopUseRebindPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Use desktop Settings for the native board acceptance"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    const bool bRestored = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestDesktopUseRestored"));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopUseRebindRun>(*this, bRestored));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopPadUseBackPlayTest, "FrontRooms.Settings.Play.DesktopPadUseBack",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopPadUseBackPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Use desktop Settings for the native controller binding acceptance"), FrontRoomsTouchDisplay::WantsTouchControls()))
        return false;
    const bool bRestored = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestDesktopPadUseBackRestored"));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopPadUseBackRun>(*this, bRestored));
    return true;
}
#endif
