#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopSettingsRows.h"
#include "FrontRoomsProceduralWorld.h"

#include "Components/LocalLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/InputSettings.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "InputKeyEventArgs.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SWindow.h"

/** What the settings tests share: the running campaign, its open sheet, and what the settings file holds on the disk. */
namespace FrontRoomsSettingsTest
{
    struct FGame
    {
        UGameViewportClient* Viewport = nullptr;
        UWorld* World = nullptr;
        AFrontRoomsCampaignMode* Mode = nullptr;
        AFrontRoomsCampaignController* Player = nullptr;
        TSharedPtr<SWindow> Window;

        explicit operator bool() const { return Mode && Player && Viewport->Viewport && Window; }

        static FGame Find()
        {
            FGame Game;
            Game.Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            Game.World = Game.Viewport ? Game.Viewport->GetWorld() : nullptr;
            Game.Mode = Game.World ? Game.World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            Game.Player = Game.World ? Cast<AFrontRoomsCampaignController>(Game.World->GetFirstPlayerController()) : nullptr;
            Game.Window = Game.Viewport ? Game.Viewport->GetWindow() : nullptr;
            return Game;
        }

        bool IsWalking() const
        {
            return !Mode->IsAtTitle() && Mode->GetRuntimeWorld() && Player->GetPawn() && Player->GetViewTarget() == Player->GetPawn() &&
                !World->IsPaused() && !Player->IsMoveInputIgnored();
        }

        void Press(FKey Key) const
        {
            for (const EInputEvent Event : {IE_Pressed, IE_Released})
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event,
                    FPlatformTime::Cycles64()));
        }

        /** A run that draws into nothing has no window of the system's, and so no screens and no list from the driver. */
        bool HasSystemWindow() const { return Window->GetNativeWindow() && Window->GetNativeWindow()->GetOSWindowHandle(); }

        TSharedPtr<SWidget> Widget(FName Tag) const { return FindIn(Window->GetContent(), Tag); }

        /** The settings row that has the keys now, or nothing. */
        static TSharedPtr<SWidget> RowInHand()
        {
            for (auto At = FSlateApplication::Get().GetUserFocusedWidget(0); At; At = At->GetParentWidget())
                if (At->GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting"))) return At;
            return nullptr;
        }

        /** The settings row that holds a tagged control. */
        TSharedPtr<SWidget> Row(FName Tag) const
        {
            for (auto At = Widget(Tag); At; At = At->GetParentWidget())
                if (At->GetTag() == FName(TEXT("FrontRooms.Pause.Row.Setting"))) return At;
            return nullptr;
        }

    private:
        static TSharedPtr<SWidget> FindIn(const TSharedRef<SWidget>& Root, FName Tag)
        {
            if (!Root->GetVisibility().IsVisible()) return nullptr;
            if (Root->GetTag() == Tag) return Root;
            // A page that is on its way out still shows, but nobody can use it.
            if (!Root->GetVisibility().AreChildrenHitTestVisible()) return nullptr;
            if (auto* Children = Root->GetChildren())
                for (int32 Index = 0; Index < Children->Num(); ++Index)
                    if (auto Found = FindIn(Children->GetChildAt(Index), Tag)) return Found;
            return nullptr;
        }
    };

    /** A stage machine over the running campaign. It starts the run by itself and gives up after a while. */
    class FCampaignStages : public IAutomationLatentCommand
    {
    public:
        explicit FCampaignStages(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() final
        {
            const double Now = FPlatformTime::Seconds();
            if (Deadline == 0.) Deadline = Now + 90.;
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The test timed out in stage %d."), Stage));
                return true;
            }
            const FGame Game = FGame::Find();
            if (!Game) return false;
            if (Game.Mode->IsAtTitle())
            {
                if (Now >= NextStart)
                {
                    Game.Mode->StartFromTitle(*Game.Player);
                    NextStart = Now + 1.;
                }
                return false;
            }
            if (!bWalked)
            {
                // A test before this one can have left the pause menu open.
                if (Game.Mode->IsCampaignPaused() && Now >= NextStart)
                {
                    Game.Press(EKeys::Escape);
                    NextStart = Now + 1.;
                }
                if (!Game.IsWalking() || ++Frames < 30) return false;
                bWalked = true;
                Frames = 0;
            }
            return Run(Game);
        }

    protected:
        /** True ends the test. */
        virtual bool Run(const FGame& Game) = 0;

        /** Waits a few frames after the last stage, so that the game has seen what it did. */
        bool Settled(int32 Count = 5) { return ++Frames > Count; }
        void Wait(int32 More = 0) { Frames = -More; }
        void Next()
        {
            ++Stage;
            Wait();
        }

        FAutomationTestBase& Test;
        int32 Stage = 0;

    private:
        double Deadline = 0., NextStart = 0.;
        int32 Frames = 0;
        bool bWalked = false;
    };

    /**
     * The lamps of the maze that burn now, the nearest first. A run starts in one of the rooms of the title, and those differ from
     * run to run. The lamps of a stair light nothing but the stair, so they do not count.
     */
    template<typename FLight>
    TArray<FLight*> BurningLamps(const FGame& Game)
    {
        const FVector Eye = Game.Player->GetPawn()->GetActorLocation();
        TArray<FLight*> Lamps;
        for (TObjectIterator<FLight> It; It; ++It)
            if (It->GetWorld() == Game.World && It->SceneProxy && It->Intensity > 0.f && It->LightingChannels.bChannel0 &&
                It->GetForwardVector().Z < -.99 && Cast<AFrontRoomsProceduralWorld>(It->GetOwner())) Lamps.Add(*It);
        Lamps.Sort([Eye](const FLight& A, const FLight& B)
        {
            return FVector::DistSquared(A.GetComponentLocation(), Eye) < FVector::DistSquared(B.GetComponentLocation(), Eye);
        });
        return Lamps;
    }

    /** Puts the player on the floor beside a lamp, looking up at it. */
    inline void StandUnder(const FGame& Game, const FVector& Lamp)
    {
        APawn* const Pawn = Game.Player->GetPawn();
        Pawn->SetActorLocation(FVector(Lamp.X + 60., Lamp.Y, Pawn->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
        Game.Player->SetControlRotation((Lamp - Pawn->GetPawnViewLocation()).Rotation());
    }

    /**
     * Puts the player among lamps of the maze that burn. A run begins behind the entrance, and the lamps round it wait for its doors,
     * so there is none near. False until one burns. Those on this side of the doors then take a second to come up.
     */
    inline bool StandAmongLamps(const FGame& Game)
    {
        const auto Lamps = BurningLamps<ULocalLightComponent>(Game);
        if (!Lamps.IsEmpty()) StandUnder(Game, Lamps[0]->GetComponentLocation());
        return !Lamps.IsEmpty();
    }

    inline void PressInSheet(FKey Key)
    {
        const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
        FSlateApplication::Get().ProcessKeyDownEvent(Event);
        FSlateApplication::Get().ProcessKeyUpEvent(Event);
    }

    /** Enter opens a closed row first. The next Enter acts. */
    inline void AcceptOn(const TSharedPtr<SWidget>& Row)
    {
        FSlateApplication::Get().SetKeyboardFocus(Row, EFocusCause::Navigation);
        if (Row && !FrontRoomsDesktopSettingsRows::IsExpanded(*Row)) PressInSheet(EKeys::Enter);
        PressInSheet(EKeys::Enter);
    }

    /** What the next start of the game reads: the file on the disk, not the copy in memory. */
    inline TOptional<FString> SavedText(const TCHAR* Section, const TCHAR* Key)
    {
        const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
        if (!Branch) return {};
        FConfigFile File;
        File.Read(Branch->IniPath);
        FString Value;
        return File.GetString(Section, Key, Value) ? TOptional<FString>(Value) : TOptional<FString>();
    }

    inline TOptional<int32> SavedInt(const TCHAR* Section, const TCHAR* Key)
    {
        const auto Text = SavedText(Section, Key);
        return Text ? TOptional<int32>(FCString::Atoi(**Text)) : TOptional<int32>();
    }

    /** Puts a setting back as it was before the test. */
    struct FKeepInt
    {
        const TCHAR* Section;
        const TCHAR* Key;
        TOptional<int32> Before;

        FKeepInt(const TCHAR* InSection, const TCHAR* InKey) : Section(InSection), Key(InKey)
        {
            int32 Value = 0;
            if (GConfig->GetInt(Section, Key, Value, GGameUserSettingsIni)) Before = Value;
        }
        ~FKeepInt() { Restore(); }
        void Restore() const
        {
            if (Before) GConfig->SetInt(Section, Key, *Before, GGameUserSettingsIni);
            else GConfig->RemoveKey(Section, Key, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }
        FKeepInt(const FKeepInt&) = delete;
        FKeepInt& operator=(const FKeepInt&) = delete;
    };

    /** A Windows controller that exists only for the test. Its latest input makes it the device in hand. */
    class FPad
    {
    public:
        ~FPad()
        {
            if (!Id.IsValid()) return;
            FInputDeviceRegistry::RemoveDevice(Id);
            IPlatformInputDeviceMapper::Get().Internal_SetInputDeviceConnectionState(Id, EInputDeviceConnectionState::Disconnected);
        }

        bool Connect(const APlayerController& Player)
        {
            const auto* Local = Player.GetLocalPlayer();
            if (!Local || !UInputDeviceSubsystem::Get()) return false;
            User = Local->GetPlatformUserId();
            auto& Mapper = IPlatformInputDeviceMapper::Get();
            Id = Mapper.AllocateNewInputDeviceId();
            Mapper.Internal_MapInputDeviceToUser(Id, User, EInputDeviceConnectionState::Connected);
            const FHardwareDeviceIdentifier Pad(TEXT("XInputInterface"), TEXT("XInputController"),
                EHardwareDevicePrimaryType::Gamepad, EHardwareDeviceSupportedFeatures::Gamepad);
            auto* Known = UInputPlatformSettings::Get();
            if (!Known->GetHardwareDeviceForClassName(Pad.HardwareDeviceIdentifier)) Known->AddHardwareDeviceIdentifier(Pad);
            FInputDeviceRegistry::RegisterDevice({Id, Pad.InputClassName, Pad.HardwareDeviceIdentifier});

            // Windows names its keyboard at start-up, so it can take over from a controller again. A windowless run does not.
            const auto Keyboard = Mapper.GetDefaultInputDevice();
            const auto& Keys = FHardwareDeviceIdentifier::DefaultKeyboardAndMouse;
            if (!FInputDeviceRegistry::FindDescriptor(Keyboard))
                FInputDeviceRegistry::RegisterDevice({Keyboard, Keys.InputClassName, Keys.HardwareDeviceIdentifier});
            return true;
        }

        /** Half the way of the right stick makes it the device in hand, a flicker of its rest does not. */
        void Take(float Tilt = .5f) const
        {
            auto& Slate = FSlateApplication::Get();
            Slate.ProcessAnalogInputEvent(FAnalogInputEvent(EKeys::Gamepad_RightX, FModifierKeysState(), Id, false, 0, 0, Tilt,
                Slate.GetUserIndexForPlatformUser(User).Get(0)));
        }

        static void TakeKeyboard()
        {
            PressInSheet(EKeys::ScrollLock);
        }

    private:
        FInputDeviceId Id = INPUTDEVICEID_NONE;
        FPlatformUserId User = PLATFORMUSERID_NONE;
    };
}

#endif
