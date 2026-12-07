#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "Input/Events.h"

class FFrontRoomsDesktopSettingsPadInput final : public IInputProcessor
{
public:
    void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}

    static int32 DPadIndex(const FKey& Key)
    {
        if (Key == EKeys::Gamepad_DPad_Left) return 0;
        if (Key == EKeys::Gamepad_DPad_Right) return 1;
        if (Key == EKeys::Gamepad_DPad_Up) return 2;
        if (Key == EKeys::Gamepad_DPad_Down) return 3;
        return INDEX_NONE;
    }

    static bool IsStickAxis(const FKey& Key)
    {
        return Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY;
    }

    static bool IsDirectionKey(const FKey& Key)
    {
        return DPadIndex(Key) != INDEX_NONE || Key == EKeys::Gamepad_LeftStick_Left ||
            Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down;
    }

    bool ObservedDPadPress(uint32 User, const FKey& Key) const
    {
        const int32 Index = DPadIndex(Key);
        if (Index == INDEX_NONE) return false;
        const auto* Device = CurrentPads.Find(User);
        return Device && Pads.FindChecked(*Device).DPad[Index];
    }

    bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        RecordButton(Event, true);
        return false;
    }

    bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
    {
        RecordButton(Event, false);
        return false;
    }

    bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override
    {
        const FKey Key = Event.GetKey();
        if (!IsStickAxis(Key)) return false;
        FPad& Pad = Pads.FindOrAdd(Event.GetInputDeviceId());
        const auto Before = Pad.Direction();
        (Key == EKeys::Gamepad_LeftX ? Pad.Stick.X : Pad.Stick.Y) = Event.GetAnalogValue();
        RememberDevice(Event, Before, Pad.Direction());
        return false;
    }

    void Synchronize(uint32 User)
    {
        ListeningUser = User;
        Held = ReadDirection(User);
        RepeatAt = TNumericLimits<double>::Max();
    }

    void OnActivationChanged(bool)
    {
        if (ListeningUser.IsSet()) Synchronize(ListeningUser.GetValue());
    }

    FIntPoint Read(uint32 User, double Now, bool bActive)
    {
        const auto Direction = ReadDirection(User);
        if (!bActive)
        {
            Synchronize(User);
            return FIntPoint::ZeroValue;
        }
        if (Direction == FIntPoint::ZeroValue)
        {
            Held = Direction;
            return Direction;
        }
        if (Direction != Held)
        {
            Held = Direction;
            RepeatAt = Now + .35;
            return Direction;
        }
        if (Now < RepeatAt) return FIntPoint::ZeroValue;
        RepeatAt = Now + .12;
        return Direction;
    }

private:
    struct FPad
    {
        FVector2D Stick = FVector2D::ZeroVector;
        bool DPad[4] = {};

        FIntPoint Direction() const
        {
            const FVector2D Digital(double(DPad[1]) - double(DPad[0]), double(DPad[2]) - double(DPad[3]));
            const FVector2D Direction = Digital.GetSafeNormal() + (Stick.SizeSquared() > .25 ? Stick : FVector2D::ZeroVector);
            if (FMath::Abs(Direction.X) > FMath::Abs(Direction.Y) + .01) return {Direction.X > 0. ? 1 : -1, 0};
            if (FMath::Abs(Direction.Y) > .01) return {0, Direction.Y > 0. ? -1 : 1};
            return FIntPoint::ZeroValue;
        }
    };

    TMap<FInputDeviceId, FPad> Pads;
    TMap<uint32, FInputDeviceId> CurrentPads;
    FIntPoint Held = FIntPoint::ZeroValue;
    double RepeatAt = 0.;
    TOptional<uint32> ListeningUser;

    void RecordButton(const FKeyEvent& Event, bool bPressed)
    {
        const int32 Index = DPadIndex(Event.GetKey());
        if (Index == INDEX_NONE) return;
        FPad& Pad = Pads.FindOrAdd(Event.GetInputDeviceId());
        const auto Before = Pad.Direction();
        const bool bHeldBeforeObservation = bPressed && Event.IsRepeat() && !Pad.DPad[Index];
        Pad.DPad[Index] = bPressed;
        RememberDevice(Event, Before, Pad.Direction());
        if (bHeldBeforeObservation && ListeningUser == Event.GetUserIndex()) Synchronize(Event.GetUserIndex());
    }

    void RememberDevice(const FKeyEvent& Event, FIntPoint Before, FIntPoint After)
    {
        if (After != Before && After != FIntPoint::ZeroValue)
            CurrentPads.Add(Event.GetUserIndex(), Event.GetInputDeviceId());
    }

    FIntPoint ReadDirection(uint32 User) const
    {
        const auto* Device = CurrentPads.Find(User);
        return Device ? Pads.FindChecked(*Device).Direction() : FIntPoint::ZeroValue;
    }
};
