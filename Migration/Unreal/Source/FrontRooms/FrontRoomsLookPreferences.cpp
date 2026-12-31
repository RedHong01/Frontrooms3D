#include "FrontRoomsLookPreferences.h"

#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Misc/ConfigCacheIni.h"

namespace FrontRoomsLookPreferences
{
    namespace
    {
        constexpr const TCHAR* Section = TEXT("FrontRooms.Controls");

        constexpr int32 MouseStops[] = {25, 50, 75, 100, 125, 150, 200};
        constexpr int32 TurnStops[] = {50, 75, 100, 125, 150};
        constexpr int32 DeadZoneStops[] = {4, 8, 12, 16, 20, 25};
        constexpr int32 RumbleStops[] = {25, 50, 75, 100};

        // The original's names, stops and defaults: nothing changes until the player moves a row.
        struct FChoice
        {
            const TCHAR* Key;
            int32 Default;
            TConstArrayView<int32> Stops;
            int32 Last = 1;
        };
        const FChoice Choices[] = {
            {TEXT("MouseSensitivity"), 100, MouseStops},
            {TEXT("InvertMouse"), 0},
            {TEXT("PadLookSpeed"), 100, TurnStops},
            {TEXT("InvertPad"), 0},
            {TEXT("PadResponse"), 1, {}, 2},
            {TEXT("PadDeadZone"), 12, DeadZoneStops},
            {TEXT("VerticalLook"), 100, TurnStops},
            {TEXT("PadRumble"), 1},
            {TEXT("PadRumbleStrength"), 100, RumbleStops}
        };

        const FChoice& Find(EChoice Choice) { return Choices[static_cast<uint8>(Choice)]; }

        /**
         * What the player has in hand. The original's measure: a button, or a stick or trigger beyond .3 of its way, makes it the
         * controller; a key or the mouse gives it back. The engine's own record takes any reading, and a stick at rest can flicker.
         */
        class FHand final : public IInputProcessor
        {
        public:
            void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
            bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
            {
                if (!Event.GetKey().IsGamepadKey()) Pad.Reset();
                else if (!IsStickAsKey(Event.GetKey())) Pad = Event.GetInputDeviceId();
                return false;
            }
            bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& Event) override
            {
                if (Event.GetKey().IsGamepadKey() && FMath::Abs(Event.GetAnalogValue()) > .3f) Pad = Event.GetInputDeviceId();
                return false;
            }
            bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& Event) override
            {
                if (!Event.GetCursorDelta().IsNearlyZero()) Pad.Reset();
                return false;
            }
            bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override
            {
                Pad.Reset();
                return false;
            }
            bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent&, const FPointerEvent*) override
            {
                Pad.Reset();
                return false;
            }

            bool HasPad() const
            {
                return Pad && IPlatformInputDeviceMapper::Get().GetInputDeviceConnectionState(*Pad) == EInputDeviceConnectionState::Connected;
            }

        private:
            /** The engine also sends a stick's direction as a key, from a quarter of its way on. */
            static bool IsStickAsKey(const FKey& Key)
            {
                for (const FKey& Stick : {EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftStick_Down, EKeys::Gamepad_LeftStick_Left,
                    EKeys::Gamepad_LeftStick_Right, EKeys::Gamepad_RightStick_Up, EKeys::Gamepad_RightStick_Down,
                    EKeys::Gamepad_RightStick_Left, EKeys::Gamepad_RightStick_Right})
                    if (Key == Stick) return true;
                return false;
            }

            TOptional<FInputDeviceId> Pad;
        };

        FHand* Hand()
        {
            static TSharedPtr<FHand> Watching;
            if (!Watching && FSlateApplication::IsInitialized())
            {
                Watching = MakeShared<FHand>();
                FSlateApplication::Get().RegisterInputPreProcessor(Watching);
            }
            return Watching.Get();
        }

        int32 Snap(const FChoice& Choice, int32 Value)
        {
            if (Choice.Stops.IsEmpty()) return FMath::Clamp(Value, 0, Choice.Last);
            int32 Closest = Choice.Stops[0];
            for (const int32 Stop : Choice.Stops)
                if (FMath::Abs(Value - Stop) < FMath::Abs(Value - Closest)) Closest = Stop;
            return Closest;
        }

        int32* Values()
        {
            static int32 Saved[UE_ARRAY_COUNT(Choices)];
            static bool bLoaded = false;
            if (!bLoaded)
            {
                bLoaded = true;
                Load();
            }
            return Saved;
        }
    }

    void Load()
    {
        Hand();     // from the first start of the settings on, so that nothing the player does is missed
        int32* Saved = Values();
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Choices); ++Index)
        {
            const FChoice& Choice = Choices[Index];
            int32 Value = Choice.Default;
            if (GConfig) GConfig->GetInt(Section, Choice.Key, Value, GGameUserSettingsIni);
            Saved[Index] = Snap(Choice, Value);
        }
    }

    int32 Get(EChoice Choice) { return Values()[static_cast<uint8>(Choice)]; }
    int32 Default(EChoice Choice) { return Find(Choice).Default; }
    TConstArrayView<int32> Stops(EChoice Choice) { return Find(Choice).Stops; }

    void Save(EChoice Choice, int32 Value)
    {
        Value = Snap(Find(Choice), Value);
        Values()[static_cast<uint8>(Choice)] = Value;
        if (!GConfig) return;
        GConfig->SetInt(Section, Find(Choice).Key, Value, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }

    float MouseScale() { return Get(EChoice::MouseSensitivity) * .01f; }
    float VerticalScale() { return Get(EChoice::VerticalLook) * .01f; }

    FVector2D StickTilt(FVector2D Raw)
    {
        // The original's stick: one round dead zone for both axes, and full tilt at .925 of the travel.
        const double Rest = Get(EChoice::PadDeadZone) * .01;
        const double Reach = FMath::Clamp((Raw.Size() - Rest) / (.925 - Rest), 0., 1.);
        return Reach > 0. ? Raw.GetSafeNormal() * Reach : FVector2D::ZeroVector;
    }

    FVector2D StickTurn(FVector2D Raw)
    {
        const FVector2D Tilt = StickTilt(Raw);
        // LINEAR keeps the tilt, CURVED squares it, so that a small push aims finely, and PRECISE cubes it.
        const double Share = FMath::Pow(Tilt.Size(), double(Get(EChoice::PadResponse)));
        FVector2D Rate = Tilt * FVector2D(160., 110.) * (Share * Get(EChoice::PadLookSpeed) * .01);
        Rate.Y *= Get(EChoice::InvertPad) ? -VerticalScale() : VerticalScale();
        return Rate;
    }

    bool IsPadInUse()
    {
        const auto* Now = Hand();
        return Now && Now->HasPad();
    }
}
