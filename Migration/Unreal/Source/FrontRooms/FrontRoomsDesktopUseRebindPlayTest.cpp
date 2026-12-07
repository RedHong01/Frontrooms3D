#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsControlsSlate.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopKeyboardActionBinding.h"
#include "FrontRoomsDesktopKeyboardProfile.h"
#include "FrontRoomsDesktopUseBinding.h"
#include "FrontRoomsKeyboardMovementBinding.h"
#include "FrontRoomsPhoneText.h"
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
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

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

    constexpr TCHAR KeyboardSection[] = TEXT("FrontRooms.Controls");
    constexpr TCHAR KeyboardPreference[] = TEXT("KeyboardBindingsV1");

    TOptional<FString> ReadKeyboardProfile()
    {
        FString Value;
        if (GConfig && GConfig->GetString(KeyboardSection, KeyboardPreference, Value, GGameUserSettingsIni))
            return Value;
        return {};
    }

    struct FKeyboardProfileSnapshot
    {
        TOptional<FString> Original;
        bool bCaptured = false;

        void Capture()
        {
            Original = ReadKeyboardProfile();
            bCaptured = true;
        }

        void Apply() const
        {
            if (!bCaptured || !GConfig) return;
            if (Original) GConfig->SetString(KeyboardSection, KeyboardPreference, **Original, GGameUserSettingsIni);
            else GConfig->RemoveKey(KeyboardSection, KeyboardPreference, GGameUserSettingsIni);
        }

        void Restore() const
        {
            if (!bCaptured || !GConfig) return;
            Apply();
            GConfig->Flush(false, GGameUserSettingsIni);
        }
    };

    class FDesktopUseRebindRun final : public IAutomationLatentCommand
    {
    public:
        explicit FDesktopUseRebindRun(FAutomationTestBase& InTest, bool bRequireRestored, bool bFromHandheld)
            : Test(InTest), bCheckRestored(bRequireRestored), bHandheld(bFromHandheld), Deadline(FPlatformTime::Seconds() + 120.) {}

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
            SavedKeyboard.Restore();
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
                        if (bHandheld) Mode->StartFromTitle(*Player);
                        else Tap(*Player, *Viewport, EKeys::SpaceBar);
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
                    if (!Test.TestTrue(TEXT("A fresh campaign controller restores F on the live native Interact action"),
                        FrontRoomsDesktopUseBinding::Current(*Player) == EKeys::F &&
                        Player->PlayerInput->GetKeysForAction(TEXT("Interact")).ContainsByPredicate(
                            [](const FInputActionKeyMapping& Mapping) { return Mapping.Key == EKeys::F; }))) return true;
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
            const auto Change = Find(bHandheld ? TEXT("FrontRooms.Pause.Handheld.Bind.Use")
                : TEXT("FrontRooms.Pause.Controls.ChangeUse"));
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
                        if (bHandheld)
                        {
                            if (!Change) return false;
                            const auto Scroll = StaticCastSharedPtr<SScrollBox>(Find(TEXT("FrontRooms.Pause.SettingsScroll")));
                            if (!Scroll) return false;
                            Scroll->ScrollDescendantIntoView(Change, false, EDescendantScrollDestination::Center);
                            if (!Arranged(Change)) return false;
                            Snapshot(*Player);
                            if (!Test.TestEqual(TEXT("The handheld keyboard starts on its stock USE mapping"), OldKey, EKeys::E))
                                return true;
                            if (!Activate(Change)) return false;
                            Phase = EPhase::Listening;
                            return false;
                        }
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
                    Snapshot(*Player);
                    if (!Test.TestEqual(TEXT("Fixture has the stock live USE key"), OldKey, EKeys::E)) return true;
                    Test.TestTrue(TEXT("The campaign remains paused on the live keyboard graph"), bPaused);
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
                    if (bHandheld)
                    {
                        const auto Value = StaticCastSharedPtr<STextBlock>(Find(TEXT("FrontRooms.Pause.Handheld.Bind.Use.Value")));
                        if (!Value || Value->GetText().ToString() != TEXT("PRESS A KEY")) return false;
                        if (!bCanceled)
                        {
                            SlateKey(EKeys::Escape, true);
                            SlateKey(EKeys::Escape, false);
                            if (!Test.TestTrue(TEXT("Escape cancels only the active handset binding capture"),
                                Mode->IsCampaignPaused() && FrontRoomsDesktopUseBinding::Current(*Player) == OldKey)) return true;
                            bCanceled = true;
                            if (!Activate(Change)) return false;
                            return false;
                        }
                    }
                    else if (!Keys || Keys->GetSelectedCopy().Note != TEXT("PRESS A KEY")) return false;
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
                    const auto Saved = ReadKeyboardProfile();
                    Test.TestTrue(TEXT("Accepted capture writes USE into the shared keyboard profile"),
                        Saved && Saved->Contains(TEXT("Use=<keyboard>/f")));
                    if (bHandheld)
                    {
                        SlateKey(EKeys::Escape, true);
                        SlateKey(EKeys::Escape, false);
                        Phase = EPhase::Resume;
                    }
                    else
                    {
                        Tap(*Player, *Viewport, EKeys::Escape);
                        Phase = EPhase::Fold;
                    }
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
                    if (!Test.TestTrue(TEXT("Remapped gameplay USE opens the actual reception evacuation plan"), IsPlanOpen(*Mode))) return true;
                    if (!bHandheld) return true;
                    {
                        auto* Gate = Mode->GetRuntimeWorld() ? Mode->GetRuntimeWorld()->GetReception() : nullptr;
                        if (!Test.TestTrue(TEXT("The real reception closes between physical and touch probes"), Gate && Gate->HandleBack()))
                            return true;
                        Gate->ReleaseBack();
                        ProbeAt = Now;
                        Phase = EPhase::Touch;
                        return false;
                    }
                case EPhase::Touch:
                {
                    if (Now - ProbeAt < .30) return false;
                    auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
                    if (!Test.TestNotNull(TEXT("The live campaign pawn still accepts its native touch USE route"), Pawn))
                        return true;
                    if (!Pawn->CanPressUseWithTouch()) return false;
                    Pawn->SendUseTouch(true);
                    Pawn->SendUseTouch(false);
                    if (!Test.TestTrue(TEXT("Touch USE opens the plan independently of the new keyboard control"), IsPlanOpen(*Mode)))
                        return true;
                    Test.TestEqual(TEXT("Direct touch USE emits no physical Interact key events"), Presses + Releases, 2);
                    return true;
                }
                default: return false;
            }
        }

    private:
        enum class EPhase { Start, Pause, Tabs, Keyboard, Use, Listening, Fold, Resume, Aim, Settle, OldDown, OldKey, NewDown, NewKey, Touch };
        FAutomationTestBase& Test;
        bool bCheckRestored;
        bool bHandheld;
        bool bCanceled = false;
        EPhase Phase = EPhase::Start;
        double Deadline, StartedAt = -1., NextStartKey = 0., NextTabKey = 0., EnteredTabAt = -1., ArrangedBoardAt = -1., ProbeAt = 0.;
        TWeakObjectPtr<APlayerController> ObservedPlayer;
        TStrongObjectPtr<UInputComponent> Observer;
        FKey OldKey;
        FKeyboardProfileSnapshot SavedKeyboard;
        int32 Presses = 0, Releases = 0;

        void Snapshot(APlayerController& Player)
        {
            if (SavedKeyboard.bCaptured) return;
            OldKey = FrontRoomsDesktopUseBinding::Current(Player);
            ObservedPlayer = &Player;
            SavedKeyboard.Capture();
            Attach(Player);
        }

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

    class FHandheldKeyboardMovementRun final : public IAutomationLatentCommand
    {
        using FInput = FDesktopUseRebindRun;
        using EDirection = FrontRoomsKeyboardMovementBinding::EDirection;
        static constexpr TCHAR Section[] = TEXT("FrontRooms.Controls");
        static constexpr TCHAR ForwardSetting[] = TEXT("ForwardKeyboard");
        static constexpr TCHAR BackSetting[] = TEXT("BackKeyboard");

    public:
        explicit FHandheldKeyboardMovementRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 120.) {}

        ~FHandheldKeyboardMovementRun() override
        {
            if (!SavedKeyboard.bCaptured || !GConfig) return;
            SavedKeyboard.Apply();
            if (auto* Player = ObservedPlayer.Get())
            {
                if (!SavedKeyboard.Original)
                {
                    GConfig->SetString(Section, ForwardSetting, TEXT("W"), GGameUserSettingsIni);
                    GConfig->SetString(Section, BackSetting, TEXT("S"), GGameUserSettingsIni);
                }
                FrontRoomsKeyboardMovementBinding::Restore(*Player);
            }
            RestoreSetting(ForwardSetting, OriginalForward);
            RestoreSetting(BackSetting, OriginalBack);
            SavedKeyboard.Restore();
        }

        bool Update() override
        {
            using FrontRoomsKeyboardMovementBinding::Current;
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Handheld keyboard movement check timed out in phase %d."), int32(Phase)));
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
            const auto Value = [&Find](const TCHAR* Tag)
            {
                const auto Label = StaticCastSharedPtr<STextBlock>(Find(Tag));
                return Label ? Label->GetText().ToString() : FString();
            };
            const auto Press = [&](FKey Key) { FInput::Tap(*Player, *Viewport, Key); };
            const auto OpenRow = [&](const TCHAR* Tag)
            {
                const auto Row = Find(Tag);
                const auto Scroll = StaticCastSharedPtr<SScrollBox>(Find(TEXT("FrontRooms.Pause.SettingsScroll")));
                if (!Row || !Scroll) return false;
                Scroll->ScrollDescendantIntoView(Row, false, EDescendantScrollDestination::Center);
                return FInput::Arranged(Row) && FInput::Activate(Row);
            };

            switch (Phase)
            {
                case EPhase::Start:
                    if (Mode->IsAtTitle())
                    {
                        const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        if (Camera && Camera->CanAcceptStart() && Now >= Next)
                        {
                            Mode->StartFromTitle(*Player);
                            Next = Now + .75;
                        }
                        return false;
                    }
                    if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() ||
                        !Mode->GetRuntimeWorld() || !Player->PlayerInput || Player->IsMoveInputIgnored()) return false;
                    if (!Test.TestTrue(TEXT("Isolated fixture has stock keyboard axes and USE"),
                        Current(*Player, EDirection::Forward) == EKeys::W && Current(*Player, EDirection::Back) == EKeys::S
                        && Current(*Player, EDirection::Left) == EKeys::A && Current(*Player, EDirection::Right) == EKeys::D
                        && FrontRoomsDesktopUseBinding::Current(*Player) == EKeys::E)) return true;
                    ObservedPlayer = Player;
                    SavedKeyboard.Capture();
                    OriginalForward = ReadSetting(ForwardSetting);
                    OriginalBack = ReadSetting(BackSetting);
                    Press(EKeys::Escape);
                    Phase = EPhase::Controls;
                    Next = Now + .4;
                    return false;
                case EPhase::Controls:
                    if (!Mode->IsCampaignPaused() || Now < Next) return false;
                    if (Mode->GetPauseTabForTest() != 2)
                    {
                        Press(EKeys::E);
                        Next = Now + .22;
                        return false;
                    }
                    if (!OpenRow(TEXT("FrontRooms.Pause.Handheld.Bind.Forward"))) return false;
                    Phase = EPhase::Forward;
                    return false;
                case EPhase::Forward:
                    SlateTap(EKeys::E);
                    Test.TestTrue(TEXT("Movement capture cannot claim USE"),
                        Current(*Player, EDirection::Forward) == EKeys::W &&
                        FrontRoomsDesktopUseBinding::Current(*Player) == EKeys::E);
                    FInput::SlateKey(EKeys::J, true);
                    Test.TestEqual(TEXT("A held candidate has no effect"), Current(*Player, EDirection::Forward), EKeys::W);
                    FInput::SlateKey(EKeys::J, false);
                    if (!Test.TestEqual(TEXT("Releasing the candidate immediately updates the actual axis"),
                        Current(*Player, EDirection::Forward), EKeys::J)) return true;
                    Phase = EPhase::Back;
                    return false;
                case EPhase::Back:
                {
                    if (!OpenRow(TEXT("FrontRooms.Pause.Handheld.Bind.Back"))) return false;
                    SlateTap(EKeys::J);
                    if (!Test.TestEqual(TEXT("Occupied movement key asks for a swap"),
                        Value(TEXT("FrontRooms.Pause.Handheld.Bind.Back.Value")), FString(TEXT("SWAP WITH MOVE FORWARD?"))))
                        return true;
                    Test.TestEqual(TEXT("The preview still has the original Back key"), Current(*Player, EDirection::Back), EKeys::S);
                    FInput::SlateKey(EKeys::Enter, true);
                    Test.TestEqual(TEXT("Swap does not apply while Confirm is held"), Current(*Player, EDirection::Back), EKeys::S);
                    FInput::SlateKey(EKeys::Enter, false);
                    const auto Saved = ReadKeyboardProfile();
                    if (!Test.TestTrue(TEXT("Swap updates both movement directions and the one saved keyboard profile"),
                        Current(*Player, EDirection::Forward) == EKeys::S && Current(*Player, EDirection::Back) == EKeys::J
                        && Saved && Saved->Contains(TEXT("Forward=<keyboard>/s")) && Saved->Contains(TEXT("Back=<keyboard>/j"))))
                        return true;
                    FInput::SlateKey(EKeys::Escape, true);
                    FInput::SlateKey(EKeys::Escape, false);
                    Phase = EPhase::Resume;
                    return false;
                }
                case EPhase::Resume:
                    if (Mode->IsCampaignPaused() || Player->IsMoveInputIgnored()) return false;
                    FInput::Key(*Player, *Viewport, EKeys::J, IE_Pressed);
                    Next = Now + .10;
                    Phase = EPhase::Axis;
                    return false;
                case EPhase::Axis:
                {
                    if (Now < Next) return false;
                    const auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
                    Test.TestTrue(TEXT("Remapped J reaches original pawn movement as negative MoveForward"),
                        Pawn && Pawn->GetPlayerMoveIntent().X < -.9);
                    FInput::Key(*Player, *Viewport, EKeys::J, IE_Released);
                    if (!AimAtStationPlan(Test, *Mode, *Player)) return true;
                    Next = Now + .25;
                    Phase = EPhase::Interact;
                    return false;
                }
                case EPhase::Interact:
                {
                    if (Now < Next) return false;
                    const auto* Gate = Mode->GetRuntimeWorld()->GetReception();
                    if (!Gate || Gate->GetPrompt().IsEmpty()) return false;
                    FInput::Key(*Player, *Viewport, EKeys::E, IE_Pressed);
                    Next = Now + .10;
                    Phase = EPhase::Open;
                    return false;
                }
                case EPhase::Open:
                    if (Now < Next) return false;
                    FInput::Key(*Player, *Viewport, EKeys::E, IE_Released);
                    if (!Test.TestTrue(TEXT("Existing USE still opens the actual evacuation plan"), FInput::IsPlanOpen(*Mode))) return true;
                    FInput::Key(*Player, *Viewport, EKeys::J, IE_Pressed);
                    Next = Now + .10;
                    Phase = EPhase::Close;
                    return false;
                case EPhase::Close:
                    if (Now < Next) return false;
                    FInput::Key(*Player, *Viewport, EKeys::J, IE_Released);
                    Test.TestFalse(TEXT("The same remapped key closes the live reception plan"), FInput::IsPlanOpen(*Mode));
                    return true;
            }
            return true;
        }

    private:
        enum class EPhase { Start, Controls, Forward, Back, Resume, Axis, Interact, Open, Close };
        FAutomationTestBase& Test;
        double Deadline;
        double Next = 0.;
        EPhase Phase = EPhase::Start;
        TWeakObjectPtr<APlayerController> ObservedPlayer;
        TOptional<FString> OriginalForward, OriginalBack;
        FKeyboardProfileSnapshot SavedKeyboard;

        static void SlateTap(FKey Key)
        {
            FInput::SlateKey(Key, true);
            FInput::SlateKey(Key, false);
        }

        static TOptional<FString> ReadSetting(const TCHAR* Key)
        {
            FString Value;
            if (GConfig && GConfig->GetString(Section, Key, Value, GGameUserSettingsIni)) return Value;
            return {};
        }

        static void RestoreSetting(const TCHAR* Key, const TOptional<FString>& Original)
        {
            if (Original) GConfig->SetString(Section, Key, **Original, GGameUserSettingsIni);
            else GConfig->RemoveKey(Section, Key, GGameUserSettingsIni);
        }
    };

    class FDesktopKeyboardMovementRun final : public IAutomationLatentCommand
    {
        using FInput = FDesktopUseRebindRun;
        using EDirection = FrontRoomsKeyboardMovementBinding::EDirection;
        using ERow = FrontRoomsControlsSlate::Model::Row;

    public:
        explicit FDesktopKeyboardMovementRun(FAutomationTestBase& InTest, bool bInActions = false, bool bInUnified = false)
            : Test(InTest), bActions(bInActions), bUnified(bInUnified), Deadline(FPlatformTime::Seconds() + 120.) {}

        ~FDesktopKeyboardMovementRun() override
        {
            if (auto* Player = ObservedPlayer.Get())
            {
                if (bUnified) FrontRoomsDesktopKeyboardProfile::ResetAll(*Player);
                else if (bActions) FrontRoomsDesktopKeyboardActionBinding::ResetAll(*Player);
                else FrontRoomsKeyboardMovementBinding::Reset(*Player);
            }
            SavedKeyboard.Restore();
        }

        bool Update() override
        {
            using FrontRoomsKeyboardMovementBinding::Current;
            using FrontRoomsKeyboardMovementBinding::HasChanges;
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Desktop keyboard movement check timed out in phase %d."), int32(Phase)));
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

            switch (Phase)
            {
                case EPhase::Start:
                    if (Mode->IsAtTitle())
                    {
                        const auto* Camera = Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget());
                        if (Camera && Camera->CanAcceptStart() && Now >= Next)
                        {
                            FInput::Tap(*Player, *Viewport, EKeys::SpaceBar);
                            Next = Now + .75;
                        }
                        return false;
                    }
                    if (!Player->GetPawn() || Player->GetViewTarget() != Player->GetPawn() ||
                        !Mode->GetRuntimeWorld() || !Player->PlayerInput || Player->IsMoveInputIgnored()) return false;
                    if (!Test.TestTrue(TEXT("Desktop fixture has stock movement and USE"),
                        FrontRoomsKeyboardMovementBinding::CanEdit(*Player) && !HasChanges(*Player) &&
                        FrontRoomsDesktopUseBinding::Current(*Player) == EKeys::E)) return true;
                    ObservedPlayer = Player;
                    SavedKeyboard.Capture();
                    FInput::Tap(*Player, *Viewport, EKeys::Escape);
                    Phase = EPhase::Controls;
                    Next = Now + .4;
                    return false;
                case EPhase::Controls:
                {
                    if (!Mode->IsCampaignPaused() || Now < Next) return false;
                    if (Mode->GetPauseTabForTest() != 2)
                    {
                        FInput::Tap(*Player, *Viewport, EKeys::E);
                        Next = Now + .22;
                        return false;
                    }
                    const auto Keyboard = Find(TEXT("FrontRooms.Pause.Controls.KeyboardRow"));
                    if (!FInput::Arranged(Keyboard) || !FInput::Activate(Keyboard)) return false;
                    Phase = EPhase::Board;
                    Next = Now + .65;
                    return false;
                }
                case EPhase::Board:
                {
                    const auto Board = StaticCastSharedPtr<FBoardWidget>(Find(TEXT("FrontRooms.Pause.Controls.KeyboardBoard")));
                    if (!FInput::Arranged(Board) || Now < Next) return false;
                    if (bUnified)
                    {
                        VerifyUnifiedRows(*Player, *Board, *Window);
                        return true;
                    }
                    if (bActions)
                    {
                        if (!VerifyActionRows(*Player, *Board, *Window)) return true;
                        // Bypass Slate for this one press to prove END RUN checks the actual open board.
                        FInput::Tap(*Player, *Viewport, EKeys::RightMouseButton);
                        Next = Now + .35;
                        Phase = EPhase::EndRunGuard;
                        return false;
                    }
                    for (FKey Direction : {EKeys::Right, EKeys::Left})
                    {
                        for (int32 Step = 0; Step < 10 && Board->GetSelectedRow().Get(ERow::Use) != ERow::Move; ++Step)
                            SlateTap(Direction);
                    }
                    if (!Test.TestTrue(TEXT("The live desktop keyboard graph has its authored MOVE group"),
                        Board->GetSelectedRow().Get(ERow::Use) == ERow::Move)) return true;
                    SlateTap(EKeys::Enter);
                    Test.TestTrue(TEXT("Desktop prompts for the first of four movement keys"), Board->GetSelectedCopy().Note.EndsWith(TEXT("1/4")));

                    FInput::SlateKey(EKeys::J, true);
                    Test.TestEqual(TEXT("A pressed candidate does not yet change Forward"), Current(*Player, EDirection::Forward), EKeys::W);
                    FInput::SlateKey(EKeys::J, false);
                    Test.TestEqual(TEXT("Release assigns the actual Forward axis"), Current(*Player, EDirection::Forward), EKeys::J);
                    Test.TestTrue(TEXT("Second step is Left"), Board->GetSelectedCopy().Note.EndsWith(TEXT("2/4")));

                    SlateTap(EKeys::J);
                    const FString Language = FrontRoomsPhoneText::Language();
                    const FString ForwardName = FrontRoomsPhoneText::Translate(TEXTVIEW("MOVE FORWARD"), Language);
                    Test.TestEqual(TEXT("The desktop callout asks before swapping with Forward"), Board->GetSelectedCopy().Note,
                        FrontRoomsPhoneText::Format(TEXTVIEW("SWAP WITH {0}?"), ForwardName, Language));
                    FInput::SlateKey(EKeys::SpaceBar, true);
                    Test.TestEqual(TEXT("Holding Confirm still keeps Left"), Current(*Player, EDirection::Left), EKeys::A);
                    FInput::SlateKey(EKeys::SpaceBar, false);
                    Test.TestTrue(TEXT("Confirm release swaps both signed directions"),
                        Current(*Player, EDirection::Left) == EKeys::J && Current(*Player, EDirection::Forward) == EKeys::A);
                    Test.TestTrue(TEXT("Third step is Back"), Board->GetSelectedCopy().Note.EndsWith(TEXT("3/4")));

                    SlateTap(EKeys::Escape);
                    Test.TestTrue(TEXT("Escape keeps already applied movement keys"), HasChanges(*Player));
                    SlateTap(EKeys::BackSpace);
                    Test.TestFalse(TEXT("Backspace restores the whole MOVE group"), HasChanges(*Player));

                    SlateTap(EKeys::Enter);
                    SlateTap(EKeys::NumPadSeven);
                    Test.TestEqual(TEXT("Forward accepts a key without an authored keyboard cap"),
                        Current(*Player, EDirection::Forward), EKeys::NumPadSeven);
                    SlateTap(EKeys::J);
                    Test.TestEqual(TEXT("The second release is assigned to Left"), Current(*Player, EDirection::Left), EKeys::J);
                    SlateTap(EKeys::U);
                    Test.TestEqual(TEXT("The third release is assigned to Back"), Current(*Player, EDirection::Back), EKeys::U);
                    SlateTap(EKeys::K);
                    Test.TestEqual(TEXT("The pickup key cannot replace Right"), Current(*Player, EDirection::Right), EKeys::D);
                    Test.TestTrue(TEXT("K remains assigned to the native PickupKey action"),
                        Player->PlayerInput->GetKeysForAction(TEXT("PickupKey")).ContainsByPredicate(
                            [](const FInputActionKeyMapping& Mapping) { return Mapping.Key == EKeys::K; }));
                    SlateTap(EKeys::G);
                    Test.TestEqual(TEXT("Capture stays on Right until a free key is released"),
                        Current(*Player, EDirection::Right), EKeys::G);
                    Test.TestTrue(TEXT("The completed MOVE group shows the numpad key's native label"),
                        Board->GetSelectedCopy().Note.Contains(EKeys::NumPadSeven.GetDisplayName(false).ToString()));
                    Test.TestEqual(TEXT("USE remains owned by its existing action"), FrontRoomsDesktopUseBinding::Current(*Player), EKeys::E);
                    SlateTap(EKeys::BackSpace);
                    Test.TestFalse(TEXT("Reset leaves all four slots on project defaults"), HasChanges(*Player));
                    return true;
                }
                case EPhase::EndRunGuard:
                    if (Now < Next) return false;
                    Test.TestTrue(TEXT("A remapped native END RUN action leaves the actual control board and pause open"),
                        Mode->IsCampaignPaused() && !Mode->IsAtTitle() && Find(TEXT("FrontRooms.Pause.Controls.KeyboardBoard")));
                {
                    using namespace FrontRoomsDesktopKeyboardActionBinding;
                    SlateTap(EKeys::BackSpace);
                    Test.TestTrue(TEXT("A single default restores END RUN and leaves the independent Zoom binding"),
                        Key(Player, EAction::EndRun) == EKeys::R && Key(Player, EAction::Zoom) == EKeys::Z);
                    const auto Board = StaticCastSharedPtr<FBoardWidget>(Find(TEXT("FrontRooms.Pause.Controls.KeyboardBoard")));
                    if (!Test.TestTrue(TEXT("Zoom can be selected for an independent default"),
                        Board && SelectActionRow(*Board, ERow::Zoom))) return true;
                    SlateTap(EKeys::BackSpace);
                    Test.TestFalse(TEXT("The two independent defaults restore both authored controls"),
                        FrontRoomsDesktopKeyboardActionBinding::HasChanges(*Player));
                    return true;
                }
            }
            return true;
        }

    private:
        enum class EPhase { Start, Controls, Board, EndRunGuard };
        FAutomationTestBase& Test;
        const bool bActions;
        const bool bUnified;
        double Deadline;
        double Next = 0.;
        EPhase Phase = EPhase::Start;
        TWeakObjectPtr<APlayerController> ObservedPlayer;
        FKeyboardProfileSnapshot SavedKeyboard;

        static void SlateTap(FKey Key)
        {
            FInput::SlateKey(Key, true);
            FInput::SlateKey(Key, false);
        }

        static void SlateMouse(SWindow& Window, FKey Key, bool bPressed)
        {
            FSlateApplication& Slate = FSlateApplication::Get();
            const FVector2D Point = FVector2D(Window.GetPositionInScreen()) + FVector2D(8., 8.);
            TSet<FKey> Pressed;
            if (bPressed) Pressed.Add(Key);
            const FPointerEvent Event(0, Point, Point, Pressed, Key, 0.f, FModifierKeysState());
            if (bPressed) Slate.ProcessMouseButtonDownEvent(Window.GetNativeWindow(), Event);
            else Slate.ProcessMouseButtonUpEvent(Event);
        }

        static bool SelectActionRow(FBoardWidget& Board, ERow Row)
        {
            for (const FKey Direction : {EKeys::Right, EKeys::Left})
                for (int32 Step = 0; Step < 14 && Board.GetSelectedRow().Get(ERow::Use) != Row; ++Step)
                    SlateTap(Direction);
            return Board.GetSelectedRow().Get(ERow::Use) == Row;
        }

        bool VerifyUnifiedRows(APlayerController& Player, FBoardWidget& Board, SWindow& Window)
        {
            using namespace FrontRoomsDesktopKeyboardProfile;
            const FString Language = FrontRoomsPhoneText::Language();
            if (!Test.TestTrue(TEXT("The native board starts with the complete stock keyboard profile"),
                CanEdit(Player) && !HasChanges(Player))) return false;
            const auto PadKeys = [&Player]
            {
                namespace Pad = FrontRoomsDesktopPadBinding;
                return std::array{Pad::Key(&Player, Pad::EAction::Use), Pad::Key(&Player, Pad::EAction::Sprint),
                    Pad::Key(&Player, Pad::EAction::Back), Pad::Key(&Player, Pad::EAction::Zoom)};
            };
            const auto PadBefore = PadKeys();

            if (!Test.TestTrue(TEXT("The fixed arrow keys have a selectable MOVE callout"), SelectActionRow(Board, ERow::Arrows)) ||
                !Test.TestEqual(TEXT("The arrow key note follows the source language"), Board.GetSelectedCopy().Note,
                    FrontRoomsPhoneText::Translate(TEXTVIEW("ARROW KEYS"), Language))) return false;
            if (!Test.TestTrue(TEXT("The fixed mouse wheel has a selectable ZOOM STEP callout"), SelectActionRow(Board, ERow::ZoomStep)) ||
                !Test.TestEqual(TEXT("The mouse wheel note follows the source language"), Board.GetSelectedCopy().Note,
                    FrontRoomsPhoneText::Translate(TEXTVIEW("WHEEL \u00b7 CLOSE-UPS"), Language))) return false;
            SlateTap(EKeys::Enter);
            if (!Test.TestTrue(TEXT("A fixed callout keeps the real keyboard profile unchanged"),
                !HasChanges(Player) && Board.GetSelectedRow().Get(ERow::Use) == ERow::ZoomStep)) return false;

            if (!Test.TestTrue(TEXT("The original SPRINT callout accepts selection"), SelectActionRow(Board, ERow::Sprint))) return false;
            SlateTap(EKeys::Enter);
            SlateTap(EKeys::W);
            const FString Forward = FrontRoomsPhoneText::Translate(TEXTVIEW("MOVE FORWARD"), Language);
            const FString Question = FrontRoomsPhoneText::Format(TEXTVIEW("SWAP WITH {0}?"), Forward, Language);
            if (!Test.TestEqual(TEXT("The keyboard graph names the real owner of W"), Board.GetSelectedCopy().Note, Question))
                return false;
            if (!Test.TestTrue(TEXT("Both native slots retain their keys until the user accepts the cross-group swap"),
                Key(&Player, EAction::Sprint) == Default(EAction::Sprint) && Key(&Player, EAction::Forward) == EKeys::W))
                return false;
            SlateTap(EKeys::Enter);
            if (!Test.TestTrue(TEXT("Accepting updates both a held action and a signed movement axis"),
                Key(&Player, EAction::Sprint) == EKeys::W && Key(&Player, EAction::Forward) == Default(EAction::Sprint))) return false;
            const auto Pairs = FrontRoomsTitleControlsLegend::MakePairs(Language,
                FrontRoomsTitleControlsLegend::EInputDevice::KeyboardMouse, &Player);
            const FString SprintTitle = FrontRoomsPhoneText::Format(TEXTVIEW("{0}  SPRINT"), Label(EKeys::W), Language);
            if (!Test.TestEqual(TEXT("The normal startup legend reads the same remapped Sprint key"), Pairs[2], SprintTitle))
                return false;

            if (!Test.TestTrue(TEXT("The original SLOW callout accepts selection"), SelectActionRow(Board, ERow::Slow))) return false;
            SlateTap(EKeys::Enter);
            const FModifierKeysState ShiftDown(false, true, false, false, false, false, false, false, false);
            FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::RightShift, ShiftDown, 0, false, 0, 0));
            FInput::SlateKey(EKeys::RightShift, false);
            if (!Test.TestEqual(TEXT("A real modifier event can choose SLOW's own locked second key"),
                Key(&Player, EAction::Slow), EKeys::RightShift)) return false;
            SlateTap(EKeys::Enter);
            SlateTap(EKeys::D);
            FString Locked = FrontRoomsPhoneText::Format(TEXTVIEW("{0} IS {1}'S"), Label(EKeys::RightShift), Language);
            Locked.ReplaceInline(TEXT("{1}"), *FrontRoomsPhoneText::Translate(TEXTVIEW("SLOW"), Language));
            if (!Test.TestEqual(TEXT("The blocked cross-group swap names the old locked key and its owner"),
                Board.GetSelectedCopy().Note, Locked)) return false;
            if (!Test.TestTrue(TEXT("A locked key is never transferred to MOVE RIGHT"),
                Key(&Player, EAction::Slow) == EKeys::RightShift && Key(&Player, EAction::Right) == EKeys::D)) return false;
            SlateTap(EKeys::Escape);

            if (!Test.TestTrue(TEXT("The USE callout supports the mouse through the same keyboard profile"),
                SelectActionRow(Board, ERow::Use))) return false;
            SlateTap(EKeys::Enter);
            SlateMouse(Window, EKeys::MiddleMouseButton, true);
            SlateMouse(Window, EKeys::MiddleMouseButton, false);
            if (!Test.TestEqual(TEXT("A free mouse button can become the native USE binding"),
                Key(&Player, EAction::Use), EKeys::MiddleMouseButton)) return false;

            SlateTap(EKeys::Delete);
            if (!Test.TestTrue(TEXT("The first ALL DEFAULTS key only starts its confirmation"), HasChanges(Player))) return false;
            SlateTap(EKeys::Delete);
            return Test.TestTrue(TEXT("The second press restores the whole keyboard device and leaves the pad configuration alone"),
                !HasChanges(Player) && Key(&Player, EAction::Use) == EKeys::E && Key(&Player, EAction::Forward) == EKeys::W &&
                Key(&Player, EAction::Sprint) == Default(EAction::Sprint) && Key(&Player, EAction::Slow) == Default(EAction::Slow) &&
                PadKeys() == PadBefore);
        }

        bool VerifyActionRows(APlayerController& Player, FBoardWidget& Board, SWindow& Window)
        {
            using namespace FrontRoomsDesktopKeyboardActionBinding;
            if (!Test.TestTrue(TEXT("The two authored keyboard actions begin registered and at project defaults"),
                CanEdit(Player) && !HasChanges(Player))) return false;
            if (!Test.TestTrue(TEXT("The native board selects END RUN"), SelectActionRow(Board, ERow::EndRun))) return false;
            SlateTap(EKeys::Enter);
            FInput::SlateKey(EKeys::Z, true);
            if (!Test.TestEqual(TEXT("End Run still owns R while the new key is held"), Key(&Player, EAction::EndRun), EKeys::R))
                return false;
            FInput::SlateKey(EKeys::Z, false);
            if (!Test.TestEqual(TEXT("Release maps Z to the native END RUN action"), Key(&Player, EAction::EndRun), EKeys::Z))
                return false;

            if (!Test.TestTrue(TEXT("The native board selects ZOOM"), SelectActionRow(Board, ERow::Zoom))) return false;
            SlateTap(EKeys::Enter);
            SlateMouse(Window, EKeys::LeftMouseButton, true);
            if (!Test.TestEqual(TEXT("Zoom still owns right click during a real left pointer press"),
                Key(&Player, EAction::Zoom), EKeys::RightMouseButton)) return false;
            SlateMouse(Window, EKeys::LeftMouseButton, false);
            if (!Test.TestEqual(TEXT("The fixed left click also qualifies as Zoom's primary binding"),
                Key(&Player, EAction::Zoom), EKeys::LeftMouseButton)) return false;
            SlateTap(EKeys::Enter);
            SlateTap(EKeys::Z);
            if (!Test.TestTrue(TEXT("The source lock prevents swapping left click away from Zoom"),
                Key(&Player, EAction::Zoom) == EKeys::LeftMouseButton && Key(&Player, EAction::EndRun) == EKeys::Z))
                return false;
            SlateTap(EKeys::Escape);
            SlateTap(EKeys::BackSpace);

            if (!Test.TestTrue(TEXT("Return to End Run for a real mouse swap"), SelectActionRow(Board, ERow::EndRun))) return false;
            SlateTap(EKeys::Enter);
            SlateMouse(Window, EKeys::RightMouseButton, true);
            SlateMouse(Window, EKeys::RightMouseButton, false);
            if (!Test.TestTrue(TEXT("The occupied mouse button waits for confirmation while both actions keep their bindings"),
                Key(&Player, EAction::EndRun) == EKeys::Z && Key(&Player, EAction::Zoom) == EKeys::RightMouseButton))
                return false;
            SlateTap(EKeys::Enter);
            return Test.TestTrue(TEXT("Confirm changes both live action mappings and keeps the keyboard Move and Use bindings"),
                Key(&Player, EAction::EndRun) == EKeys::RightMouseButton && Key(&Player, EAction::Zoom) == EKeys::Z &&
                FrontRoomsDesktopUseBinding::Current(Player) == EKeys::E &&
                FrontRoomsKeyboardMovementBinding::Current(Player, EDirection::Forward) == EKeys::W);
        }
    };

    class FDesktopPadUseBackRun final : public IAutomationLatentCommand
    {
    public:
        FDesktopPadUseBackRun(FAutomationTestBase& InTest, bool bRequireRestored, bool bFromHandheld, bool bInFourSlots = false)
            : Test(InTest), bRestored(bRequireRestored), bHandheld(bFromHandheld), bFourSlots(bInFourSlots),
                Deadline(FPlatformTime::Seconds() + 120.) {}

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
            if (bHadProfile) GConfig->SetString(Section, ProfilePreference, *SavedProfile, GGameUserSettingsIni);
            else GConfig->RemoveKey(Section, ProfilePreference, GGameUserSettingsIni);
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
                            if (bHandheld) Mode->StartFromTitle(*Player);
                            else FDesktopUseRebindRun::Tap(*Player, *Viewport, EKeys::Gamepad_FaceButton_Bottom);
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
                    if (bHandheld && !Row)
                    {
                        if (!Test.TestTrue(TEXT("The real local pad swap transaction accepts a handheld controller"),
                            FrontRoomsDesktopPadBinding::SetSwapped(*Player, true)) || !ExpectMapping(*Player, true))
                            return true;
                        Test.AddInfo(TEXT("Physical controller unavailable. Used the live pad transaction and verified its gameplay input path."));
                        FDesktopUseRebindRun::SlateKey(EKeys::Escape, true);
                        FDesktopUseRebindRun::SlateKey(EKeys::Escape, false);
                        Phase = EPhase::Resume;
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
                    if (bFourSlots && !VerifyFourSlots(*Player, *Board)) return true;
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
                        FString SavedNow;
                        Test.TestTrue(TEXT("The pair saves in the same local preference transaction"), GConfig &&
                            GConfig->GetString(Section, ProfilePreference, SavedNow, GGameUserSettingsIni) &&
                            SavedNow.Contains(TEXT("PadUse=<gamepad>/buttoneast")) &&
                            SavedNow.Contains(TEXT("PadBack=<gamepad>/buttonsouth")));
                    }
                    if (!bResetOnce)
                    {
                        SlateTap(EKeys::BackSpace);
                        if (!ExpectMapping(*Player, false)) return true;
                        FString Ignored;
                        Test.TestFalse(TEXT("Reset removes the profile when all four slots are at their defaults"), GConfig &&
                            GConfig->GetString(Section, ProfilePreference, Ignored, GGameUserSettingsIni));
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
                    if (!Test.TestTrue(TEXT("The Settings Back press and release remain out of gameplay after the swap"),
                        UseDown == 0 && UseUp == 0 && BackDown == 0 && BackUp == 0)) return true;
                    SlateTap(Cancel);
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
                    Test.TestTrue(FString::Printf(TEXT("New USE opens the evacuation plan while held (USE %d down/%d up, BACK %d down)"),
                        UseDown, UseUp, BackDown),
                        UseDown == 1 && UseUp == 0 && BackDown == 1 && FDesktopUseRebindRun::IsPlanOpen(*Mode));
                    FDesktopUseRebindRun::Key(*Player, *Viewport, EKeys::Gamepad_FaceButton_Right, IE_Released);
                    ProbeAt = Now;
                    Phase = EPhase::Close;
                    return false;
                case EPhase::Close:
                    if (Now - ProbeAt < .08) return false;
                    if (!Capture.Ready(Test, *Viewport, TEXT("settings-controller-remapped-reception-plan"), Seed(*World))) return false;
                    Test.TestTrue(FString::Printf(TEXT("New USE releases once and leaves the plan open (USE %d up, BACK %d up)"), UseUp, BackUp),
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
        static constexpr TCHAR ProfilePreference[] = TEXT("PadBindings");
        FAutomationTestBase& Test;
        const bool bRestored;
        bool bHandheld;
        const bool bFourSlots;
        const double Deadline;
        double NextTap = 0., OpenedAt = -1., ProbeAt = 0.;
        TWeakObjectPtr<APlayerController> ObservedPlayer;
        TStrongObjectPtr<UInputComponent> Observer;
        TArray<FInputActionKeyMapping, TInlineAllocator<4>> InitialMappings;
        FKey Confirm, Cancel;
        FrontRoomsViewportAudit::FFrame Capture;
        FString SavedProfile;
        bool bSnapshot = false, bSaved = false, bHadPreference = false, bHadProfile = false;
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

        bool VerifyFourSlots(APlayerController& Player, FBoardWidget& Board)
        {
            using namespace FrontRoomsDesktopPadBinding;
            using BoardRow = FrontRoomsControlsSlate::Model::Row;
            const auto Select = [&Board](BoardRow Row)
            {
                for (const FKey Direction : {EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Left})
                    for (int32 Step = 0; Step < 10 && Board.GetSelectedRow().Get(BoardRow::Use) != Row; ++Step)
                        SlateTap(Direction);
                return Board.GetSelectedRow().Get(BoardRow::Use) == Row;
            };
            if (!Test.TestTrue(TEXT("All four slots start on the authored controller defaults"), AllDefault(Player))) return false;
            const FString Language = FrontRoomsPhoneText::Language();
            const auto FixedNote = [&](BoardRow Row, FStringView Note)
            {
                return Select(Row) && Board.GetSelectedCopy().Note == FrontRoomsPhoneText::Translate(Note, Language);
            };
            if (!Test.TestTrue(TEXT("The fixed right stick, D-pad and Menu callouts have the source notes"),
                FixedNote(BoardRow::Look, TEXTVIEW("THE RIGHT STICK")) &&
                FixedNote(BoardRow::ZoomStep, TEXTVIEW("D-PAD \u00b7 CLOSE-UPS")) &&
                FixedNote(BoardRow::Settings, TEXTVIEW("PAUSE \u00b7 BACK")))) return false;
            SlateTap(Confirm);
            if (!Test.TestTrue(TEXT("A fixed callout keeps the real controller profile unchanged"),
                AllDefault(Player) && Board.GetSelectedRow().Get(BoardRow::Use) == BoardRow::Settings)) return false;
            if (!Test.TestTrue(TEXT("Phone buttons, menu navigation and the second Sprint key follow the source ownership"),
                Assess(Player, EAction::Use, EKeys::Gamepad_RightShoulder).Decision == EDecision::PhoneLocked &&
                Assess(Player, EAction::Back, EKeys::Gamepad_Special_Left).Decision == EDecision::PhoneLocked &&
                Assess(Player, EAction::Zoom, EKeys::Gamepad_DPad_Up).Decision == EDecision::Fixed &&
                Assess(Player, EAction::Zoom, EKeys::Gamepad_LeftThumbstick).Decision == EDecision::SprintLocked))
                return false;
            if (!Test.TestTrue(TEXT("The actual controller map has a selectable Sprint callout"), Select(BoardRow::Sprint))) return false;
            SlateTap(Confirm);
            SlateTap(EKeys::Gamepad_LeftThumbstick);
            if (!Test.TestEqual(TEXT("Sprint can use its own locked stick press as its primary binding"),
                Key(&Player, EAction::Sprint), EKeys::Gamepad_LeftThumbstick)) return false;
            SlateTap(Confirm);
            SlateTap(EKeys::Gamepad_RightTrigger);
            if (!Test.TestTrue(TEXT("Taking Zoom's trigger would hand the locked stick press to Zoom and is rejected"),
                Assess(Player, EAction::Sprint, EKeys::Gamepad_RightTrigger).Decision == EDecision::SprintLocked &&
                Key(&Player, EAction::Sprint) == EKeys::Gamepad_LeftThumbstick &&
                Key(&Player, EAction::Zoom) == EKeys::Gamepad_RightTrigger)) return false;
            SlateTap(EKeys::Escape);
            SlateTap(EKeys::BackSpace);
            if (!Test.TestEqual(TEXT("Backspace restores Sprint without touching the other three"),
                Key(&Player, EAction::Sprint), EKeys::Gamepad_LeftShoulder)) return false;
            if (!Test.TestTrue(TEXT("The actual controller map has a selectable Zoom callout"), Select(BoardRow::Zoom))) return false;
            SlateTap(Confirm);
            SlateTap(EKeys::Gamepad_LeftTrigger);
            if (!Test.TestEqual(TEXT("A free physical trigger binds Zoom directly"), Key(&Player, EAction::Zoom), EKeys::Gamepad_LeftTrigger))
                return false;
            if (!Test.TestTrue(TEXT("Return to Sprint for a physical two-way swap"), Select(BoardRow::Sprint))) return false;
            SlateTap(Confirm);
            SlateTap(EKeys::Gamepad_LeftTrigger);
            if (!Test.TestTrue(TEXT("The occupied trigger remains owned by Zoom while the board waits for Swap confirmation"),
                Key(&Player, EAction::Sprint) == EKeys::Gamepad_LeftShoulder && Key(&Player, EAction::Zoom) == EKeys::Gamepad_LeftTrigger))
                return false;
            SlateTap(Confirm);
            if (!Test.TestTrue(TEXT("Confirm transactionally exchanges the local Sprint and Zoom mappings"),
                Key(&Player, EAction::Sprint) == EKeys::Gamepad_LeftTrigger && Key(&Player, EAction::Zoom) == EKeys::Gamepad_LeftShoulder))
                return false;
            const auto VerifyLegend = [&Player](FrontRoomsTitleControlsLegend::EInputDevice Device, const TCHAR* Prefix)
            {
                return FrontRoomsTitleControlsLegend::MakePairs(TEXTVIEW("en"), Device, &Player)[2].StartsWith(Prefix);
            };
            const auto Xbox = FrontRoomsTitleControlsLegend::EInputDevice::Xbox;
            const auto PlayStation = FrontRoomsTitleControlsLegend::EInputDevice::PlayStation;
            const auto Nintendo = FrontRoomsTitleControlsLegend::EInputDevice::Nintendo;
            if (!Test.TestTrue(TEXT("Startup's pad Sprint label follows the actual trigger for all three controller families"),
                VerifyLegend(Xbox, TEXT("LT")) && VerifyLegend(PlayStation, TEXT("L2")) && VerifyLegend(Nintendo, TEXT("ZL"))))
                return false;
            SlateTap(EKeys::Delete);
            if (!Test.TestFalse(TEXT("All Defaults takes a confirming second press"), AllDefault(Player))) return false;
            SlateTap(EKeys::Delete);
            return Test.TestTrue(TEXT("The second press resets all four controller slots only"), AllDefault(Player));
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
            bHadProfile = GConfig && GConfig->GetString(Section, ProfilePreference, SavedProfile, GGameUserSettingsIni);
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
            const FName Sprint(TEXT("FrontRoomsPadSprint"));
            const FName Zoom(TEXT("FrontRoomsPadZoom"));
            for (const FName Action : {Use, Sprint, Back, Zoom})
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
    const bool bHandheld = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestHandheldBindings"));
    if (!TestEqual(TEXT("The fixture runs the requested native Settings input path"),
        FrontRoomsTouchDisplay::WantsTouchControls(), bHandheld)) return false;
    const bool bRestored = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestDesktopUseRestored"));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopUseRebindRun>(*this, bRestored, bHandheld));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopPadUseBackPlayTest, "FrontRooms.Settings.Play.DesktopPadUseBack",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopPadUseBackPlayTest::RunTest(const FString&)
{
    const bool bHandheld = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestHandheldBindings"));
    if (!TestEqual(TEXT("The fixture runs the requested native controller input path"),
        FrontRoomsTouchDisplay::WantsTouchControls(), bHandheld)) return false;
    const bool bRestored = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestDesktopPadUseBackRestored"));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopPadUseBackRun>(*this, bRestored, bHandheld));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopPadFourSlotsPlayTest, "FrontRooms.Settings.Play.DesktopPadFourSlots",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopPadFourSlotsPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Exercise the real desktop controller map"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopPadUseBackRun>(*this, false, false, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsHandheldKeyboardMovementPlayTest, "FrontRooms.Settings.Play.HandheldKeyboardMovement",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsHandheldKeyboardMovementPlayTest::RunTest(const FString&)
{
    if (!TestTrue(TEXT("The movement keyboard fixture runs native handheld Settings"),
        FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FHandheldKeyboardMovementRun>(*this));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopKeyboardUnifiedBoardPlayTest, "FrontRooms.Settings.Play.DesktopKeyboardUnifiedBoard",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopKeyboardUnifiedBoardPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Exercise the real desktop keyboard board"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopKeyboardMovementRun>(*this, false, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopKeyboardEndRunZoomPlayTest, "FrontRooms.Settings.Play.DesktopKeyboardEndRunZoom",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopKeyboardEndRunZoomPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("Test the actual Windows desktop keyboard control map"), FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopKeyboardMovementRun>(*this, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDesktopKeyboardMovementPlayTest, "FrontRooms.Settings.Play.DesktopKeyboardMovement",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsDesktopKeyboardMovementPlayTest::RunTest(const FString&)
{
    if (!TestFalse(TEXT("The movement keyboard fixture runs the desktop keyboard graph"),
        FrontRoomsTouchDisplay::WantsTouchControls())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDesktopKeyboardMovementRun>(*this));
    return true;
}

#endif
