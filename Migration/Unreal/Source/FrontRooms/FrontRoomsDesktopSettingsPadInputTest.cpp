#include "FrontRoomsDesktopSettingsPadInput.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Framework/Application/SlateApplication.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFrontRoomsDesktopPhonePeekPadRepeatTest,
    "FrontRooms.Settings.Input.DesktopPhonePeekPadRepeat",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDesktopPhonePeekPadRepeatTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("Slate is initialized"), FSlateApplication::IsInitialized()))
        return false;

    FSlateApplication& Slate = FSlateApplication::Get();
    constexpr uint32 User = 0;
    const auto Device = FInputDeviceId::CreateFromInternalId(0);
    FFrontRoomsDesktopSettingsPadInput Input;
    const auto Button = [&](const FKey& Key, bool bPressed, bool bRepeat = false)
    {
        const FKeyEvent Event(Key, FModifierKeysState(), Device, bRepeat, 0, 0, TOptional<int32>(User));
        if (bPressed) Input.HandleKeyDownEvent(Slate, Event);
        else Input.HandleKeyUpEvent(Slate, Event);
    };
    const auto Axis = [&](const FKey& Key, float Value)
    {
        const FAnalogInputEvent Event(Key, FModifierKeysState(), Device, false, 0, 0, Value, TOptional<int32>(User));
        Input.HandleAnalogInputEvent(Slate, Event);
    };

    const FIntPoint Left(-1, 0);
    const FIntPoint Right(1, 0);
    const FIntPoint Up(0, -1);
    const FIntPoint Down(0, 1);
    const FIntPoint NoDirection = FIntPoint::ZeroValue;

    Input.Synchronize(User);
    Button(EKeys::Gamepad_DPad_Left, true);
    TestTrue(TEXT("Slate observes the physical D-pad press"), Input.ObservedDPadPress(User, EKeys::Gamepad_DPad_Left));
    TestEqual(TEXT("A new D-pad press steps immediately"), Input.Read(User, 1., true), Left);
    TestEqual(TEXT("First repeat waits .35 seconds"), Input.Read(User, 1.34, true), NoDirection);
    TestEqual(TEXT("First repeat steps left"), Input.Read(User, 1.351, true), Left);
    TestEqual(TEXT("Following repeats wait .12 seconds"), Input.Read(User, 1.469, true), NoDirection);
    TestEqual(TEXT("Following repeat steps left"), Input.Read(User, 1.472, true), Left);

    Input.Synchronize(User);
    TestEqual(TEXT("Reopening with D-pad still held produces no step"), Input.Read(User, 10., true), NoDirection);
    Button(EKeys::Gamepad_DPad_Left, false);
    TestFalse(TEXT("The physical D-pad press is released"), Input.ObservedDPadPress(User, EKeys::Gamepad_DPad_Left));
    TestEqual(TEXT("D-pad release returns to neutral"), Input.Read(User, 11., true), NoDirection);
    Button(EKeys::Gamepad_DPad_Down, true, true);
    TestEqual(TEXT("First sight of an existing D-pad repeat waits for release"), Input.Read(User, 11.05, true), NoDirection);
    Button(EKeys::Gamepad_DPad_Down, false);

    Axis(EKeys::Gamepad_LeftX, .49f);
    TestEqual(TEXT("One stick axis below .5 remains neutral"), Input.Read(User, 11.1, true), NoDirection);
    Axis(EKeys::Gamepad_LeftY, .24f);
    TestEqual(TEXT("Radial threshold selects the dominant X axis"), Input.Read(User, 11.11, true), Right);
    Axis(EKeys::Gamepad_LeftX, 0.f);
    Axis(EKeys::Gamepad_LeftY, .7f);
    TestEqual(TEXT("Positive Unreal Y selects the upper row"), Input.Read(User, 11.2, true), Up);
    TestEqual(TEXT("Unfocused preview ignores a held stick"), Input.Read(User, 11.22, false), NoDirection);
    TestEqual(TEXT("Regaining focus suppresses the held stick"), Input.Read(User, 12., true), NoDirection);
    Axis(EKeys::Gamepad_LeftY, 0.f);
    TestEqual(TEXT("Stick release returns to neutral"), Input.Read(User, 13., true), NoDirection);
    Button(EKeys::Gamepad_DPad_Down, true);
    TestEqual(TEXT("A fresh direction works after regaining focus"), Input.Read(User, 13.1, true), Down);

    return true;
}

#endif
