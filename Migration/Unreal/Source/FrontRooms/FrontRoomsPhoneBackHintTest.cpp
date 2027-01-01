#include "FrontRoomsPhoneHintOverlaySubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "FrontRoomsViewportAudit.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    /**
     * The line at the right edge that names the phone's key while the phone is down, with the keys a player presses.
     * It comes by itself, goes with a raise, and stays away once the phone was raised twice with the same device.
     */
    class FPhoneBackLine final : public IAutomationLatentCommand
    {
    public:
        explicit FPhoneBackLine(FAutomationTestBase& InTest) : Test(InTest) { Plan(); }

        ~FPhoneBackLine() override
        {
            if (Kept.IsEmpty() || !GConfig) return;
            // PHONE HINTS is switched in here. With nothing left to save, the overlay leaves alone what is put back.
            if (auto* Owner = Hints.Get()) Owner->SetPhoneHintsEnabled(true);
            for (int32 Index = 0; Index < Kept.Num(); ++Index)
            {
                if (Kept[Index]) GConfig->SetString(Taught, Flags[Index], **Kept[Index], GGameUserSettingsIni);
                else GConfig->RemoveKey(Taught, Flags[Index], GGameUserSettingsIni);
            }
            GConfig->Flush(false, GGameUserSettingsIni);
        }

        bool Update() override
        {
            Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            Player = World ? World->GetFirstPlayerController() : nullptr;
            Map = Mode ? Mode->GetRuntimeWorld() : nullptr;
            Phone = Map ? Map->GetPhone() : nullptr;
            if (!Steps.IsValidIndex(At) || Test.HasAnyErrors()) return true;
            const double Now = FPlatformTime::Seconds();
            if (Since <= 0.) Since = Now;
            if (Now - Since > (At ? 20. : 90.))
            {
                Test.AddError(FString::Printf(TEXT("Nothing came of \"%s\". The phone: taken %d, up %d, to hold %d. The line: \"%s\"."), Steps[At].Name,
                    Phone && Phone->IsActive(), Phone && Phone->IsRaised(), Phone && Phone->UsesHoldToRaise(), *Line()));
                return true;
            }
            if (!Mode || !Player || !Viewport->Viewport || !Player->GetLocalPlayer()) return false;
            if (Mode->IsAtTitle())
            {
                Mode->StartFromTitle(*Player);
                return false;
            }
            Hints = Player->GetLocalPlayer()->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>();
            if (!Phone || !Player->GetPawn() || !Hints.IsValid() || !GConfig) return false;
            if (Kept.IsEmpty()) Begin();

            Clock += float(FApp::GetDeltaTime());
            if (!Steps[At].Do(Clock)) return false;
            ++At;
            Since = Now;
            // This frame's time counts for the next step: the overlay has seen in it what this step waited for.
            Clock = float(FApp::GetDeltaTime());
            bSent = bSeen = false;
            return false;
        }

    private:
        struct FStep
        {
            const TCHAR* Name;
            TFunction<bool(float)> Do;
        };

        enum class EFinger : uint8 { Tap, Press, LetGo };

        static constexpr const TCHAR* Taught = TEXT("FrontRooms.Touch.Taught");
        static constexpr const TCHAR* Flags[] = {TEXT("PhoneKeys"), TEXT("PhonePad"), TEXT("PhoneEdge"), TEXT("PhoneAside"),
            TEXT("PhoneBackKeys"), TEXT("PhoneBackPad"), TEXT("PhoneLegend")};

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        TArray<FStep> Steps;
        TArray<TOptional<FString>> Kept;
        TWeakObjectPtr<UFrontRoomsPhoneHintOverlaySubsystem> Hints;
        UGameViewportClient* Viewport = nullptr;
        AFrontRoomsCampaignMode* Mode = nullptr;
        APlayerController* Player = nullptr;
        AFrontRoomsProceduralWorld* Map = nullptr;
        UFrontRoomsPlayerPhoneComponent* Phone = nullptr;
        int32 At = 0;
        double Since = 0.;
        float Clock = 0.f;
        bool bSent = false, bSeen = false;
        FString Before;

        // As a new player: every hint is on, and a press raises the phone.
        void Begin()
        {
            for (const TCHAR* Flag : Flags)
            {
                FString Value;
                Kept.Add(GConfig->GetString(Taught, Flag, Value, GGameUserSettingsIni) ? TOptional<FString>(Value) : TOptional<FString>());
            }
            Hints->SetPhoneHintsEnabled(true);
            Phone->SetHoldToRaise(false);
        }

        static int32 Raises(bool bPad)
        {
            int32 Value = 0;
            GConfig->GetInt(Taught, bPad ? TEXT("PhoneBackPad") : TEXT("PhoneBackKeys"), Value, GGameUserSettingsIni);
            return Value;
        }

        FString Line() const
        {
            float Alpha = 0.f;
            FBox2D Pixels(ForceInit);
            return Hints.IsValid() ? Hints->BackLineForTest(Alpha, Pixels) : FString();
        }

        void Send(FKey Key, EInputEvent Event) const
        {
            Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
        }

        // A thumb on the D-pad does nothing while the phone is down, but it says what is in the hand.
        void Thumb() const
        {
            Send(EKeys::Gamepad_DPad_Up, IE_Pressed);
            Send(EKeys::Gamepad_DPad_Up, IE_Released);
        }

        void MoveMouse(float Across) const
        {
            Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, EKeys::MouseX, Across, float(FApp::GetDeltaTime()), 1,
                FPlatformTime::Cycles64()));
        }

        void Add(const TCHAR* Name, TFunction<bool(float)> Do) { Steps.Add({Name, MoveTemp(Do)}); }

        // Done once the phone has answered it.
        void Finger(const TCHAR* Name, FKey Key, EFinger What, bool bUp)
        {
            Add(Name, [this, Key, What, bUp](float)
            {
                if (!bSent) Send(Key, What == EFinger::LetGo ? IE_Released : IE_Pressed);
                bSent = true;
                if (Phone->IsRaised() != bUp) return false;
                if (What == EFinger::Tap) Send(Key, IE_Released);
                return true;
            });
        }

        // Until it stands in full, with the key of the device in the hand, where the original has it.
        void Comes(const TCHAR* Name, const TCHAR* Picture, bool bPad, bool bHold, bool bFromTheStart)
        {
            Add(Name, [this, Picture, bPad, bHold, bFromTheStart](float Seconds)
            {
                if (bPad) Thumb();
                float Alpha = 0.f;
                FBox2D Pixels(ForceInit);
                const FString Words = Hints->BackLineForTest(Alpha, Pixels);
                if (!Words.IsEmpty() && !bSeen)
                {
                    bSeen = true;
                    if (bFromTheStart) Test.TestTrue(TEXT("The line leaves the phone .4 s to go"), Seconds >= .4f);
                }
                const FString Language = FrontRoomsPhoneText::Language();
                FString Expected = FrontRoomsTitleControlsLegend::GetPhoneKey(FrontRoomsTitleDevice(Player,
                    bPad ? EFrontRoomsTitleInput::Gamepad : EFrontRoomsTitleInput::KeyboardMouse)) + TEXT(" ") +
                    FrontRoomsPhoneText::Translate(TEXT("PHONE"), Language);
                if (bHold) Expected = FrontRoomsPhoneText::Translate(TEXT("HOLD"), Language) + TEXT(" ") + Expected;
                if (Words != Expected || Alpha < 1.f) return false;

                int32 Width = 0, Height = 0;
                Player->GetViewportSize(Width, Height);
                const auto* Handset = Player->GetPawn()->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>();
                const auto Raised = Handset ? Handset->QueryPhoneTouchGeometry(*Player) : TOptional<FFrontRoomsPhoneTouchGeometry>{};
                const double Unit = FMath::Sqrt(Width / 1920. * Height / 1080.);
                Test.TestTrue(TEXT("It ends at the right edge, on the middle height of the raised glass"),
                    Raised && FMath::IsNearlyEqual(Pixels.Max.X, Width - 24. * Unit, 1.) &&
                    FMath::IsNearlyEqual(Pixels.GetCenter().Y, .5 * (Raised->Glass.bottom + Raised->Glass.top), 1.));
                return Audit.Ready(Test, *Viewport, Picture, Map->Seed);
            });
        }

        void Nothing(const TCHAR* Name, bool bPad, float For)
        {
            Add(Name, [this, Name, bPad, For](float Seconds)
            {
                if (bPad) Thumb();
                Test.TestTrue(Name, Line().IsEmpty());
                return Seconds > For;
            });
        }

        void Goes(const TCHAR* Name)
        {
            Add(Name, [this, Name](float Seconds)
            {
                if (Seconds < .4f) return false;
                Test.TestTrue(Name, Line().IsEmpty());
                return true;
            });
        }

        void Count(const TCHAR* Name, bool bPad, int32 Expected)
        {
            Add(Name, [this, Name, bPad, Expected](float)
            {
                Test.TestEqual(Name, Raises(bPad), Expected);
                return true;
            });
        }

        // The names of the map's signs, on a map that is up.
        void Legend(const TCHAR* Name, bool bStands)
        {
            Add(Name, [this, Name, bStands](float Seconds)
            {
                if (Seconds < .3f) return false;
                const auto* Handset = Player->GetPawn()->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>();
                return Test.TestTrue(Name, Handset && Phone->IsRaised() && (Handset->LegendForTest() != INDEX_NONE) == bStands);
            });
        }

        // In the settings, which stop the phone's own frames while it stays up.
        void SwitchHints(const TCHAR* Name, bool bOn)
        {
            Add(Name, [this, bOn](float Seconds)
            {
                if (!bSent) Mode->ToggleCampaignPause(*Player);
                bSent = true;
                if (Seconds < .5f || !Mode->IsCampaignPaused()) return false;
                Hints->SetPhoneHintsEnabled(bOn);
                Mode->ToggleCampaignPause(*Player);
                return true;
            });
        }

        void Plan()
        {
            const FKey Tab = EKeys::Tab, Shoulder = EKeys::Gamepad_RightShoulder;
            Add(TEXT("the phone is taken"), [this](float Seconds)
            {
                if (!Phone->IsLying()) return Phone->IsLiveForPhone();
                Test.TestTrue(TEXT("There is no line for a phone that lies on a desk"), Line().IsEmpty());
                if (Seconds > 1.f) Map->TakeDeskPhone();
                return false;
            });
            Add(TEXT("the game brings it up by itself"), [this](float Seconds)
            {
                // Where it was in the hand from the start, as a plan's close-up does it.
                if (!Phone->IsRaised() && Seconds > .2f) Phone->RaiseOnMap(1);
                return Phone->GetPose() == EFrontRoomsPhonePose::Up;
            });
            Nothing(TEXT("The raised phone has no line at the edge"), false, .5f);
            Legend(TEXT("A new player's first map names its signs"), true);
            Count(TEXT("The game's own raise teaches nobody the key"), false, 0);

            Finger(TEXT("put it away"), Tab, EFinger::Tap, false);
            Comes(TEXT("the line comes"), TEXT("phone-back-key"), false, false, true);
            Finger(TEXT("raise it with the key"), Tab, EFinger::Tap, true);
            Goes(TEXT("The line goes with the raise"));
            Count(TEXT("The first raise with the key counts"), false, 1);
            Finger(TEXT("put it away again"), Tab, EFinger::Tap, false);
            Comes(TEXT("once is not enough"), TEXT("phone-back-key-again"), false, false, true);

            Comes(TEXT("a pad in the hand, and its button is named"), TEXT("phone-back-pad"), true, false, false);
            Add(TEXT("RAISE PHONE to HOLD"), [this](float)
            {
                Phone->SetHoldToRaise(true);
                return true;
            });
            Comes(TEXT("the words say to hold"), TEXT("phone-back-hold"), true, true, false);
            Finger(TEXT("hold the pad's button"), Shoulder, EFinger::Press, true);
            Finger(TEXT("let it go"), Shoulder, EFinger::LetGo, false);
            Count(TEXT("The pad's raise counts for the pad"), true, 1);
            Count(TEXT("The pad's raise does not count for the keyboard"), false, 1);
            Add(TEXT("RAISE PHONE back to TOGGLE"), [this](float)
            {
                Phone->SetHoldToRaise(false);
                return true;
            });

            Comes(TEXT("the pad's button again"), TEXT("phone-back-pad-toggle"), true, false, false);
            Add(TEXT("a nudged mouse leaves the pad in the hand"), [this](float Seconds)
            {
                if (!bSent) Before = Line();
                if (!bSent) MoveMouse(10.f);
                bSent = true;
                Test.TestEqual(TEXT("A nudged mouse does not change the line"), Line(), Before);
                return Seconds > .5f;
            });
            Add(TEXT("a mouse that travels"), [this](float)
            {
                MoveMouse(60.f);
                return true;
            });
            Comes(TEXT("names the key again"), TEXT("phone-back-mouse"), false, false, false);

            Finger(TEXT("raise it with the key once more"), Tab, EFinger::Tap, true);
            Goes(TEXT("The line goes with this raise too"));
            Finger(TEXT("and put it away"), Tab, EFinger::Tap, false);
            Nothing(TEXT("After two raises with the key the line stays away"), false, 1.2f);
            Comes(TEXT("the pad's is still to be learned"), TEXT("phone-back-pad-again"), true, false, false);

            Add(TEXT("open the settings"), [this](float)
            {
                Mode->ToggleCampaignPause(*Player);
                return Mode->IsCampaignPaused();
            });
            Nothing(TEXT("No line stands beside the settings"), false, .8f);
            Add(TEXT("close them"), [this](float)
            {
                Mode->ToggleCampaignPause(*Player);
                return !Mode->IsCampaignPaused();
            });
            Comes(TEXT("it is back after them"), TEXT("phone-back-after-settings"), true, false, true);

            Add(TEXT("PHONE HINTS off"), [this](float)
            {
                Hints->SetPhoneHintsEnabled(false);
                return true;
            });
            Nothing(TEXT("PHONE HINTS off takes the line away"), true, .8f);
            Add(TEXT("PHONE HINTS on"), [this](float)
            {
                Hints->SetPhoneHintsEnabled(true);
                return true;
            });
            Comes(TEXT("PHONE HINTS on gives it back"), TEXT("phone-back-hints-on"), true, false, true);
            Count(TEXT("The raises are counted from 0 again"), false, 0);

            Finger(TEXT("raise it for the map"), Tab, EFinger::Tap, true);
            Legend(TEXT("With PHONE HINTS on the map has its legend"), true);
            SwitchHints(TEXT("PHONE HINTS off in the settings"), false);
            Legend(TEXT("The map that is up has lost it"), false);
            SwitchHints(TEXT("PHONE HINTS on in the settings"), true);
            Legend(TEXT("And has it again"), true);

            // The phone ends down, so the legend's clock stands when the settings are put back.
            Finger(TEXT("put the map away"), Tab, EFinger::Tap, false);
            Add(TEXT("RAISE PHONE to HOLD once more"), [this](float)
            {
                Phone->SetHoldToRaise(true);
                return true;
            });
            Finger(TEXT("hold the key"), Tab, EFinger::Press, true);
            Add(TEXT("let it go in the settings"), [this, Tab](float Seconds)
            {
                if (!bSent) Mode->ToggleCampaignPause(*Player);
                if (Seconds > .3f && !bSeen) Send(Tab, IE_Released);
                bSent = true;
                bSeen = Seconds > .3f;
                if (Seconds < .6f) return false;
                Test.TestTrue(TEXT("Under the settings the phone stays as it was"), Mode->IsCampaignPaused() && Phone->IsRaised());
                Mode->ToggleCampaignPause(*Player);
                return true;
            });
            Add(TEXT("after them it goes down, for nobody holds it"), [this](float Seconds)
            {
                if (Phone->IsRaised() || Phone->GetLift() > 0.f) return false;
                Phone->SetHoldToRaise(false);
                return true;
            });
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneBackHintPlayTest, "FrontRooms.Phone.Play.BackHint",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneBackHintPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPhoneBackLine>(*this));
    return true;
}
#endif
