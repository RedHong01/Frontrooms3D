#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "../../../UnrealCore/FrontRoomsFirstRoom.hpp"
#include "../../../UnrealCore/FrontRoomsHallScene.hpp"
#include "../../../UnrealCore/FrontRoomsTouchGameplay.hpp"

namespace
{
    namespace Desk = frontrooms::migration::first_room;
    namespace Touch = frontrooms::migration::touchGameplay;
    using EPanel = frontrooms::migration::terminal::Panel;

    /**
     * From the entrance to the other side of the first door with the keys a player presses, one step after the other.
     * On a map without the glass hall there is no scene to wait for, and the door opens as soon as it is asked for.
     * With a finger it goes as far as the door's page on the terminal, which is the only way to that door.
     * -FirstRoomShots=<folder> keeps a picture of each step, with the interface on it.
     */
    class FWayOut final : public IAutomationLatentCommand
    {
    public:
        FWayOut(FAutomationTestBase& InTest, bool bInTouch) : Test(InTest), bTouch(bInTouch)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FirstRoomShots="), Shots);
            Plan();
        }

        bool Update() override
        {
            auto* Engine = GEngine;
            Viewport = Engine ? Engine->GameViewport.Get() : nullptr;
            World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            Player = World ? World->GetFirstPlayerController() : nullptr;
            const double Now = FPlatformTime::Seconds();
            if (Since <= 0.) Since = Now;
            const FStep* Step = Steps.IsValidIndex(At) ? &Steps[At] : nullptr;
            if (Now - Since > (Step ? Step->Most : 60.))
            {
                Test.AddError(FString::Printf(TEXT("Nothing came of \"%s\" in %.0f s. %s"), Step ? Step->Name : TEXT("the start"), Now - Since, *Describe()));
                return true;
            }
            if (!Mode || !Player || !Viewport->Viewport) return false;
            if (Mode->IsAtTitle())
            {
                Mode->StartFromTitle(*Player);
                return false;
            }
            Map = Mode->GetRuntimeWorld();
            Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Map || !Pawn || !Map->GetOpeningStation() || !Map->GetDeskTerminal()) return false;
            if (!Step || Test.HasAnyErrors())
            {
                Test.AddInfo(FString::Printf(TEXT("%d of %d steps. %s"), At, Steps.Num(), *Describe()));
                return true;
            }
            if (!Step->Do(Now - Since)) return false;
            ++At;
            Since = Now;
            Down = FKey();
            return false;
        }

    private:
        struct FStep
        {
            const TCHAR* Name;
            TFunction<bool(double)> Do;
            double Most = 12.;
        };

        FAutomationTestBase& Test;
        bool bTouch;
        FString Shots;
        TArray<FStep> Steps;
        int32 At = 0;
        double Since = 0.;
        FKey Down;
        double DownAt = 0.;
        int32 StepsIn = 0;
        bool bDoorsOpened = false;
        bool bCharged = false;
        bool bWaited = false;
        bool bFlashed = false;
        UGameViewportClient* Viewport = nullptr;
        UWorld* World = nullptr;
        APlayerController* Player = nullptr;
        AFrontRoomsProceduralWorld* Map = nullptr;
        AFrontRoomsProceduralPreviewCharacter* Pawn = nullptr;

        const Desk::Desk& Room() const { return *Map->GetDesk(); }
        UFrontRoomsOfficeTerminalComponent& Terminal() const { return *Map->GetDeskTerminal(); }
        FString Prompt() const { return Map->GetReception()->GetPrompt().ToString(); }

        FString Describe() const
        {
            if (!Map || !Map->GetDesk() || !Map->GetDeskTerminal()) return {};
            const auto* Hall = Map->GetHallScene();
            const auto* Exit = Map->GetExitInteraction();
            return FString::Printf(TEXT("Prompt \"%s\", pages %s, signed in %d, door %d, scene %d, its body %d, stair key %d shown %d, phone %d up %d, paused %d, player at %s."),
                *Prompt(), *Terminal().GetProgram()->GetSource(), Room().SignedIn(), int32(Room().Door()), Hall ? int32(Hall->Now()) : -1,
                Map->GetStagedRelay() != nullptr, Exit->IsStairKeyTaken(), Exit->IsStairKeyReadyForHud(), Map->GetPhone()->IsActive(),
                Map->GetPhone()->IsRaised(), World && World->IsPaused(), *Pawn->GetActorLocation().ToCompactString());
        }

        void Send(FKey Key, EInputEvent Event) const
        {
            Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event, FPlatformTime::Cycles64()));
        }

        // Pressed and let go in one frame, as the engine sends a notch of the wheel, and Android a Back by a swipe.
        bool Flick(FKey Key) const
        {
            Send(Key, IE_Pressed);
            Send(Key, IE_Released);
            return true;
        }

        // Down for a moment, then up again; true once it is up. A keyboard repeats what is held for long.
        bool Tap(FKey Key, double Held = .12)
        {
            const double Now = FPlatformTime::Seconds();
            if (!Down.IsValid())
            {
                Send(Key, IE_Pressed);
                Down = Key;
                DownAt = Now;
                return false;
            }
            if (Now - DownAt < Held)
            {
                if (Now - DownAt > .3) Send(Key, IE_Repeat);
                return false;
            }
            Send(Key, IE_Released);
            return true;
        }

        FVector InRoom(Desk::Place Spot) const
        {
            const FTransform& Floor = Map->GetActorTransform();
            const FVector Monitor = Floor.InverseTransformPosition(Map->GetOpeningStation()->DeskMonitor->GetComponentLocation());
            return Floor.TransformPosition(Monitor +
                FVector(Spot.z - Desk::TerminalAt.z, Spot.x - Desk::TerminalAt.x, Spot.y - Desk::TerminalAt.y) * 100.);
        }

        // On the line of the hall, metres beyond its glass.
        FVector InHall(float Metres) const
        {
            const auto Spot = Map->GetHallScene()->Where().On(Metres);
            return Map->GetActorTransform().TransformPosition(FVector(Spot.z, Spot.x, 0.) * 100.);
        }

        void Stand(FVector Floor, FVector Look) const
        {
            const FVector Body = Floor + FVector::UpVector * (Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.15);
            const FVector Eye = Body + FVector::UpVector * Pawn->FindComponentByClass<UCameraComponent>()->GetRelativeLocation().Z;
            const FRotator View = (Look - Eye).Rotation();
            Pawn->GetCharacterMovement()->StopMovementImmediately();
            Pawn->SetActorLocationAndRotation(Body, FRotator(0., View.Yaw, 0.), false, nullptr, ETeleportType::TeleportPhysics);
            Player->SetControlRotation(View);
        }

        void Add(const TCHAR* Name, TFunction<bool(double)> Do, double Most = 12.) { Steps.Add({Name, MoveTemp(Do), Most}); }

        // A step of the scene behind the glass.
        void Watch(const TCHAR* Name, TFunction<bool(double)> Do, double Most = 12.)
        {
            Add(Name, [this, Do = MoveTemp(Do)](double Seconds) { return !Map->GetHallScene() || Do(Seconds); }, Most);
        }

        // A picture once the light has settled.
        void Shoot(const TCHAR* Name, double Settle = 1.2, bool bOfScene = false)
        {
            if (Shots.IsEmpty()) return;
            const FString File = Shots / FString::Printf(TEXT("%02d-%s.png"), Steps.Num(), Name);
            auto bAsked = MakeShared<bool>(false);
            Add(Name, [this, File, bAsked, Settle, bOfScene](double Seconds)
            {
                if (bOfScene && !Map->GetHallScene()) return true;
                if (Seconds < Settle) return false;
                if (!*bAsked)
                {
                    FScreenshotRequest::RequestScreenshot(File, true, false);
                    *bAsked = true;
                }
                return IFileManager::Get().FileExists(*File);
            }, 20.);
        }

        void Use(const TCHAR* Name, const TCHAR* Expected, FKey Key = EKeys::E)
        {
            Add(Name, [this, Expected, Key](double)
            {
                if (Prompt() != Expected && !Down.IsValid()) return false;
                return bTouch ? Press(Controls().UseCentre()) : Tap(Key);
            });
        }

        // Up if it is down, and down if it is up.
        void MovePhone(const TCHAR* Name)
        {
            Add(Name, [this](double)
            {
                if (!bTouch) return Tap(EKeys::Tab);
                Pawn->SendPhoneTouchButton(true);
                Pawn->SendPhoneTouchButton(false);
                return true;
            });
        }

        // With a key, or with the button that a finger has for it. Half a second later it is still shut, and the press did nothing else.
        void LeaveTerminal(const TCHAR* Name, FKey Key, double Held = .12)
        {
            Add(Name, [this, Key, Held](double Seconds) { return !bTouch ? Tap(Key, Held) : Seconds > .3 && Press(Controls().InspectBackCentre()); });
            Add(TEXT("it stays shut"), [this](double Seconds)
            {
                if (Seconds < .5) return false;
                Test.TestFalse(TEXT("The terminal that was left stays shut"), Terminal().IsReading());
                Test.TestFalse(TEXT("The game runs again"), World->IsPaused());
                Test.TestFalse(TEXT("No settings came up"), World->GetAuthGameMode<AFrontRoomsCampaignMode>()->IsCampaignPaused());
                return true;
            });
        }

        EFrontRoomsTerminalKeys Named() const { return Terminal().GetProgram()->GetKeys(); }
        const SFrontRoomsTouchHud* TouchHud() const { return CastChecked<AFrontRoomsCampaignController>(Player)->GetTouchHudForTest(); }

        void TiltStick(float Share) const
        {
            Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), EKeys::Gamepad_LeftX,
                Share, 1.f / 60.f, 1, FPlatformTime::Cycles64()));
        }

        FrontRoomsTouchDisplay::FViewport Display() const
        {
            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            return FrontRoomsTouchDisplay::Query({double(Width), double(Height)});
        }

        Touch::Layout Controls() const
        {
            const auto View = Display();
            const float Across = float(View.Points.X), Up = float(View.Points.Y);
            return Touch::Layout({{Across, Up}, {View.Insets.Left, View.Insets.Bottom, Across - View.Insets.Right, Up - View.Insets.Top}},
                Touch::LayoutScale(100.f, View.IsLarge()));
        }

        bool SendFinger(ETouchType::Type Type, FVector2D Pixel) const
        {
            const FTouchId Finger(FInputDeviceId::CreateFromInternalId(0), ETouchIndex::Touch1);
            return Viewport->InputTouch(Viewport->Viewport, Finger, Type, Pixel, Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
        }

        bool PressPixel(FVector2D Pixel) const
        {
            const bool bTaken = SendFinger(ETouchType::Began, Pixel);
            SendFinger(ETouchType::Ended, Pixel);
            return bTaken;
        }

        bool Press(Touch::Point Spot) const { return PressPixel(Display().ToPixels({Spot.x, Spot.y})); }

        bool PressWorld(FVector Spot) const
        {
            FVector2D Pixel;
            return Player->ProjectWorldLocationToScreen(Spot, Pixel) && PressPixel(Pixel);
        }

        // A letter of the picture that is read, by its column and row.
        bool PressLetter(int32 Column, int32 Row) const
        {
            using FProgram = FFrontRoomsOfficeTerminalProgram;
            const double Across = .5 - (Column + .5) / FProgram::Columns, Up = .5 - (Row + .5) / FProgram::Rows;
            return PressWorld(Terminal().GetScreenPose().TransformPosition(FVector(0., 27.6 * Across, 20.7 * Up)));
        }

        // The line of the menu that opens the lobby door.
        bool PressDoorLine() const
        {
            for (int32 Row = 3; Row < FFrontRoomsOfficeTerminalProgram::Rows - 2; ++Row)
                if (Terminal().GetProgram()->At(*Terminal().GetState(), 30, Row).line == Desk::UnlockMemo) return PressLetter(30, Row);
            return false;
        }

        void Plan()
        {
            constexpr Desk::Place Reader{10.44f, 0.f, 9.02f};
            Add(TEXT("through the entrance"), [this](double)
            {
                // Up to the doors, and in once they have swung open, however long the first frames take.
                bDoorsOpened |= Map->IsEntrancePassable();
                const double Along = bDoorsOpened ? 420. : FMath::Min(-130. + 3. * StepsIn++, -45.);
                const FVector Door = Map->GetEntranceWorldLocation(), North = Map->GetActorForwardVector();
                Stand(Door + North * Along, Door + North * (Along + 300.) + FVector(0., 0., 150.));
                return Map->IsEntranceSealed();
            }, 40.);
            Add(TEXT("before the counter"), [this](double)
            {
                Stand(InRoom({8.6f, 0.f, 3.6f}), InRoom({10.1f, .95f, 7.5f}));
                Test.TestTrue(TEXT("The phone lies on the desk, and there is none in the hand"), Room().PhoneOnDesk() && !Map->GetPhone()->IsActive());
                return true;
            });
            Shoot(TEXT("counter"), 2.5);
            if (bTouch)
            {
                // Later a swipe from there brings the phone. Without one it turns the view, as a swipe from anywhere beside it does.
                Add(TEXT("look round from the right edge"), [this](double Seconds)
                {
                    if (Seconds < .3 || !Map->GetPhone()->IsLiveForTouch()) return false;
                    const auto View = Display();
                    const FVector2D Edge(View.Points.X - 10., View.Points.Y * .62);
                    const double Before = Player->GetControlRotation().Yaw;
                    SendFinger(ETouchType::Began, View.ToPixels(Edge));
                    for (const double Way : {30., 75., 120.}) SendFinger(ETouchType::Moved, View.ToPixels(Edge - FVector2D(Way, 0.)));
                    SendFinger(ETouchType::Ended, View.ToPixels(Edge - FVector2D(120., 0.)));
                    Test.TestTrue(TEXT("The view turns with the finger"), FMath::Abs(FRotator::NormalizeAxis(Player->GetControlRotation().Yaw - Before)) > 5.);
                    return true;
                });
            }
            Add(TEXT("to the phone"), [this, Reader](double)
            {
                Stand(InRoom(Reader), Map->GetOpeningStation()->DeskPhone->Bounds.Origin);
                return true;
            });
            Add(TEXT("the phone is offered"), [this](double) { return Prompt() == TEXT("E  ·  TAKE PHONE"); });
            Shoot(TEXT("take-phone"));
            if (bTouch)
            {
                // A finger takes it wherever it is on the screen.
                Add(TEXT("look past the phone"), [this](double)
                {
                    FRotator View = Player->GetControlRotation();
                    View.Yaw -= 17.;
                    Player->SetControlRotation(View);
                    return true;
                });
                Add(TEXT("touch the phone"), [this](double Seconds)
                {
                    return Seconds > .5 && PressWorld(Map->GetOpeningStation()->DeskPhone->Bounds.Origin) && Map->GetPhone()->IsActive();
                });
            }
            else Use(TEXT("take the phone"), TEXT("E  ·  TAKE PHONE"));
            Add(TEXT("it comes up on its map"), [this](double) { return Map->GetPhone()->IsActive() && Map->GetPhone()->GetRaiseProgress() >= 1.f; });
            Shoot(TEXT("phone-up"));
            Add(TEXT("the phone stands round its picture"), [this](double)
            {
                // The picture of the screen is laid over the model's glass, in a window of any shape and with any size of type.
                const APawn* Pawn = Player->GetPawn();
                const auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
                const auto Place = Pawn->FindComponentByClass<UFrontRoomsPhoneVisualsComponent>()->QueryPhoneTouchGeometry(*Player);
                TInlineComponentArray<UStaticMeshComponent*> Parts(Pawn);
                const FName Corner(TEXT("lcd_active_tr"));
                auto* const* Body = Parts.FindByPredicate([Corner](const UStaticMeshComponent* Part) { return Part->IsVisible() && Part->DoesSocketExist(Corner); });
                FVector2D At;
                if (!Test.TestTrue(TEXT("The phone in the hand has a body"), Body && Place && Player->ProjectWorldLocationToScreen((*Body)->GetSocketLocation(Corner), At)))
                    return true;
                const FVector2D Drawn(Place->Glass.right, Place->Frame.y - Place->Glass.top);
                Test.TestTrue(FString::Printf(TEXT("The top right corner of its glass is that of the picture: %s and %s"), *At.ToString(), *Drawn.ToString()), At.Equals(Drawn, 2.));
                const FBox Shell = (*Body)->GetStaticMesh()->GetBoundingBox().TransformBy((*Body)->GetComponentTransform() * Camera->GetComponentTransform().Inverse());
                Test.TestTrue(FString::Printf(TEXT("No part of it is too near to be drawn: %.1f cm"), Shell.Min.X), Shell.Min.X > GNearClippingPlane);
                return true;
            });
            Add(TEXT("the take's raise signs nobody in"), [this](double Seconds)
            {
                Test.TestFalse(TEXT("The take's own raise signs nobody in"), Room().SignedIn());
                return Seconds > .8;
            });
            MovePhone(TEXT("put the phone away"));
            Add(TEXT("look at the terminal"), [this, Reader](double)
            {
                if (Map->GetPhone()->IsRaised()) return false;
                Stand(InRoom(Reader), Terminal().GetScreenPose().GetLocation());
                return true;
            });
            Add(TEXT("the sign-in is offered"), [this](double) { return Prompt() == TEXT("E  ·  SIGN IN"); });
            Shoot(TEXT("sign-in"));
            Use(TEXT("use the terminal"), TEXT("E  ·  SIGN IN"));
            Add(TEXT("it asks for the phone"), [this](double) { return Prompt() == TEXT("PHONE  ·  HOLD UP THE VISITOR PHONE"); });
            Shoot(TEXT("hold-up"));
            MovePhone(TEXT("hold the phone up"));
            Add(TEXT("it signs in"), [this](double)
            {
                if (!Room().SignedInByRaise()) return false;
                const auto* Filed = Map->GetPhone()->GetRecords().Floor(1);
                return Test.TestTrue(TEXT("The plan on the phone says YOU ARE HERE, and the way out begins there"),
                    Filed && Filed->YouAreHere && Map->IsFirstRoomCell(*Filed->YouAreHere) && Filed->Route.Num() == 3);
            });
            Shoot(TEXT("signed-in"), .6);
            MovePhone(TEXT("put the phone away again"));
            Add(TEXT("the screen is offered"), [this](double) { return Prompt() == TEXT("E  ·  READ SCREEN"); });
            Use(TEXT("read the screen"), TEXT("E  ·  READ SCREEN"));
            Add(TEXT("the reader opens"), [this](double) { return Terminal().IsReading(); });
            Shoot(TEXT("menu"), .8);
            if (bTouch)
            {
                Add(TEXT("the room beside a phone's picture is covered"), [this](double Seconds)
                {
                    const auto* Hud = TouchHud();
                    const FTransform Pose = Terminal().GetScreenPose();
                    // The picture's left edge, and 3 mm beside it the tube's case begins to show.
                    FVector2D Picture, Case;
                    if (Seconds < .3 || !Hud || !Player->ProjectWorldLocationToScreen(Pose.TransformPosition(FVector(0., 13.8, 0.)), Picture) ||
                        !Player->ProjectWorldLocationToScreen(Pose.TransformPosition(FVector(0., 14.1, 0.)), Case)) return false;
                    const auto View = Display();
                    const double Dark = Hud->GetSurround() * View.Points.X * View.PixelsPerPoint;
                    Test.TestTrue(TEXT("Dark up to the tube's glass, over nothing of the picture, and only on a phone"), View.IsLarge() ? Dark == 0. :
                        Dark >= FMath::Max(0., Case.X) && Dark <= FMath::Max(0., Picture.X));
                    return true;
                });
            }
            else
            {
                Add(TEXT("turn the wheel"), [this](double Seconds) { return Seconds > .4 && Flick(EKeys::MouseScrollDown); });
                Add(TEXT("it lights the next line"), [this](double) { return Terminal().GetState()->Selected() == 1; });
                Add(TEXT("turn it back"), [this](double Seconds) { return Seconds > .4 && Flick(EKeys::MouseScrollUp); });
                Add(TEXT("it lights the first line again"), [this](double Seconds) { return Terminal().GetState()->Selected() == 0 && Seconds > .4; });
            }
            Add(TEXT("down to the door"), [this](double) { return bTouch ? PressDoorLine() : Tap(EKeys::Down); });
            Add(TEXT("open its page"), [this](double Seconds)
            {
                if (Seconds <= .4) return false;
                Test.TestEqual(TEXT("The line of the door is lit"), Terminal().GetState()->Selected(), int32(Desk::UnlockMemo));
                return bTouch ? PressDoorLine() : Tap(EKeys::Enter);
            });
            Add(TEXT("the door stays shut without the key"), [this](double Seconds)
            {
                Test.TestFalse(TEXT("No key, no door"), Room().Open() || Room().Waiting());
                return Seconds > .5;
            });
            const auto PageIsOpen = [this](double)
            {
                const auto& State = *Terminal().GetState();
                return State.CurrentPanel() == EPanel::Doc && State.Memo() == Desk::UnlockMemo;
            };
            Add(TEXT("its page is open"), PageIsOpen);
            Shoot(TEXT("no-key"), .8);
            if (bTouch)
            {
                // The phone's own buttons are no keyboard: the keys for fingers stay, and Back goes back even when it is let go at once.
                Add(TEXT("louder, and then Back"), [this](double Seconds)
                {
                    return Seconds > .4 && Flick(EKeys::Android_Volume_Up) && Flick(EKeys::Android_Back);
                });
                Add(TEXT("the menu is back"), [this](double Seconds) { return Terminal().GetState()->CurrentPanel() == EPanel::Main && Seconds > .4; });
                Add(TEXT("a key of a keyboard"), [this](double)
                {
                    const auto* Hud = TouchHud();
                    Test.TestTrue(TEXT("The screen and its button for leaving are still for a finger"),
                        Terminal().IsReading() && Named() == EFrontRoomsTerminalKeys::Touch && Hud && Hud->GetHudAlpha() > .9f);
                    return Flick(EKeys::N);
                });
                Add(TEXT("its keys are named"), [this](double) { return Named() == EFrontRoomsTerminalKeys::Handheld; });
                // Beside the picture that side is only for looking. This is beside the lines of the menu, where a tap does nothing else.
                Add(TEXT("a finger on the right of the picture"), [this](double) { return PressLetter(70, 12); });
                Add(TEXT("the finger has its keys back"), [this](double Seconds) { return Named() == EFrontRoomsTerminalKeys::Touch && Seconds > .4; });
                Add(TEXT("open its page once more"), [this](double) { return PressDoorLine(); });
                Add(TEXT("its page is open again"), PageIsOpen);
            }
            // The key that opened it also leaves, and does not open it again when it is held a little long.
            LeaveTerminal(TEXT("leave the terminal"), EKeys::E, .6);
            if (bTouch)
            {
                Add(TEXT("back in the room"), [this](double) { return !Terminal().IsReading() && !World->IsPaused(); });
                return;
            }
            Use(TEXT("read the screen with a pad"), TEXT("E  ·  READ SCREEN"), EKeys::Gamepad_FaceButton_Bottom);
            Add(TEXT("on a desk that is bumped"), [this](double Seconds)
            {
                if (!Terminal().IsReading()) return false;
                FSlateApplication::Get().OnRawMouseMove(3, 1);
                Test.TestTrue(TEXT("It names the pad's buttons all the while"), Named() == EFrontRoomsTerminalKeys::Pad);
                return Seconds > .5;
            });
            LeaveTerminal(TEXT("leave the terminal with the pad"), EKeys::Gamepad_FaceButton_Left);
            Use(TEXT("read the screen once more"), TEXT("E  ·  READ SCREEN"));
            Add(TEXT("beside a pad whose stick trembles"), [this](double Seconds)
            {
                if (!Terminal().IsReading()) return false;
                TiltStick(Seconds > .5 ? 0.f : .1f);
                Test.TestTrue(TEXT("It names the keyboard's keys all the while"),
                    Named() == (PLATFORM_MAC ? EFrontRoomsTerminalKeys::Mac : EFrontRoomsTerminalKeys::Pc));
                return Seconds > .5;
            });
            LeaveTerminal(TEXT("leave the terminal with its own key"), EKeys::F3);
            Add(TEXT("to the stair key"), [this](double)
            {
                if (Terminal().IsReading() || World->IsPaused()) return false;
                const auto* Key = Map->GetExitEnvironment()->StairKeyTarget.Get();
                if (!Test.TestNotNull(TEXT("The stair key on its plate"), Key)) return true;
                const FVector Out = Map->GetOpeningStation()->FloorKeyPose.GetRotation().GetForwardVector();
                FVector Feet = Key->Bounds.Origin + Out * 80.;
                Feet.Z = Map->GetActorLocation().Z;
                Stand(Feet, Key->Bounds.Origin);
                return true;
            });
            Shoot(TEXT("stair-key"));
            Use(TEXT("take the stair key"), TEXT("E  ·  TAKE KEY"));
            Add(TEXT("the key is in the hand"), [this](double) { return Map->GetExitInteraction()->IsStairKeyReadyForHud(); });
            Watch(TEXT("it comes in behind the glass"), [this](double) { return Map->GetStagedRelay() != nullptr; });
            Add(TEXT("back to the terminal"), [this, Reader](double)
            {
                Stand(InRoom(Reader), Terminal().GetScreenPose().GetLocation());
                return true;
            });
            Use(TEXT("read the screen again"), TEXT("E  ·  READ SCREEN"));
            // The menu's bar stands where it was left.
            Add(TEXT("ask for the door"), [this](double Seconds) { return Terminal().IsReading() && Seconds > .6 && Tap(EKeys::Enter); });
            Watch(TEXT("it waits for the floor check"), [this](double) { return Room().Waiting(); });
            Shoot(TEXT("floor-check"), .8);
            Add(TEXT("go back to the menu"), [this](double) { return Tap(EKeys::Escape); });
            Add(TEXT("the menu is back"), [this](double) { return Terminal().GetState()->CurrentPanel() == EPanel::Main; });
            LeaveTerminal(TEXT("leave the terminal from its menu"), EKeys::Escape);
            Add(TEXT("to the glass"), [this](double)
            {
                if (Terminal().IsReading() || World->IsPaused()) return false;
                if (Map->GetHallScene()) Stand(InHall(-4.4f), InHall(0.f) + FVector::UpVector * 135.);
                return true;
            });
            for (const TCHAR* Name : {TEXT("hall-1"), TEXT("hall-2"), TEXT("hall-3")}) Shoot(Name, 1.5, true);
            Watch(TEXT("it runs at the glass"), [this](double)
            {
                const auto* Relay = Map->GetStagedRelay();
                bCharged |= Relay && FVector::Dist2D(Relay->GetActorLocation(), InHall(0.f)) < 120.;
                return bCharged || !Relay;
            }, 40.);
            Shoot(TEXT("at-the-glass"), .1, true);
            Watch(TEXT("the phone rings"), [this](double Seconds)
            {
                const auto* Hall = Map->GetHall();
                bFlashed |= Hall->Scene.Ringing() && Hall->Phone.IsValid() && Hall->Phone->IsVisible() && Hall->RingLight->IsVisible() && Hall->Glow->IsVisible();
                return bFlashed && Seconds > 2.5;
            });
            Shoot(TEXT("ringing"), .1, true);
            Watch(TEXT("it is half the way to the phone, and the lamp is lit"), [this](double)
            {
                const auto* Hall = Map->GetHall();
                const auto* Relay = Map->GetStagedRelay();
                return !Hall->Scene.Ringing() || (Relay && FVector::Dist2D(Relay->GetActorLocation(), InHall(0.f)) > 1200. && Hall->Glow->IsVisible());
            }, 20.);
            Shoot(TEXT("red"), .02, true);
            Watch(TEXT("it stands at the phone"), [this](double) { return Map->GetHallScene()->Now() >= frontrooms::migration::hall_scene::Stage::Answer; }, 20.);
            Shoot(TEXT("at-the-phone"), .1, true);
            Add(TEXT("it goes, and the door is let go"), [this](double)
            {
                bWaited |= Room().Waiting();
                return !Map->GetStagedRelay() && Room().Open();
            }, 60.);
            Add(TEXT("to the first door"), [this](double)
            {
                const bool bHall = Map->GetHallScene() != nullptr;
                Test.TestTrue(TEXT("Behind a glass it ran at a player it saw, and the door waited for it"), bCharged == bHall && bWaited == bHall);
                const auto* Door = Map->FindLoadedDoor(Map->GetReceptionEdge(0));
                if (!Test.TestTrue(TEXT("The first door is not locked any more"), Door && !Door->IsOpeningLocked())) return true;
                const FVector Middle = Door->GetActorTransform().TransformPosition(FVector(50., 0., 0.)), North = Map->GetActorForwardVector();
                Stand(Middle - North * 130., Middle + North * 200. + FVector::UpVector * 150.);
                return true;
            });
            Shoot(TEXT("door"));
            Add(TEXT("walk through it"), [this](double Seconds)
            {
                if (!Down.IsValid())
                {
                    Send(EKeys::W, IE_Pressed);
                    Down = EKeys::W;
                }
                const auto* Door = Map->FindLoadedDoor(Map->GetReceptionEdge(0));
                const bool bOut = Door && FVector::DotProduct(Pawn->GetActorLocation() - Door->GetActorLocation(), Map->GetActorForwardVector()) > 80.;
                if (bOut || Seconds > 10.) Send(EKeys::W, IE_Released);
                return bOut;
            });
            Shoot(TEXT("outside"));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomPlayTest, "FrontRooms.FirstRoom.Play.WayOut",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFirstRoomPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FWayOut(*this, false));
    return true;
}

// With FrontRooms.Touch.HudPreview 1 before it, or on a touch screen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFirstRoomTouchPlayTest, "FrontRooms.FirstRoom.Play.Touch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFirstRoomTouchPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FWayOut(*this, true));
    return true;
}

#endif
