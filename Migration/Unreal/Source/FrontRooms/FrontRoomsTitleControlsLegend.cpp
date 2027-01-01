#include "FrontRoomsTitleControlsLegend.h"

#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsDesktopKeyboardProfile.h"
#include "FrontRoomsKeyboardMovementBinding.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTitleHandheldPrompt.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Layout/Geometry.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace FrontRoomsTitleControlsLegend
{
    namespace
    {
        constexpr double ReferenceWidth = 1920.;
        constexpr double ReferenceHeight = 1080.;
        constexpr double ControlsCenter = 168.;
        constexpr double DoorLessonPitch = 24.;
        constexpr float PointsPerPixel = .75f;
        constexpr float KeylineTapAlpha = .7763932f;

        FrontRoomsDesktopPadBinding::EFamily PadFamily(EInputDevice Device)
        {
            using namespace FrontRoomsDesktopPadBinding;
            return Device == EInputDevice::PlayStation ? EFamily::PlayStation :
                Device == EInputDevice::Nintendo ? EFamily::Nintendo : EFamily::Xbox;
        }

        FString PadLabel(EInputDevice Device, const APlayerController* Player, FrontRoomsDesktopPadBinding::EAction Action)
        {
            return FrontRoomsDesktopPadBinding::Label(FrontRoomsDesktopPadBinding::Key(Player, Action), PadFamily(Device));
        }

        bool IsDesktopKey(const FKey& Key)
        {
            return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsTouch() && !Key.IsAxis1D();
        }

        FString KeyName(const FKey& Key)
        {
            return Key.GetDisplayName(false).ToString().ToUpper();
        }

        FString MoveKeys(const UInputSettings& Settings, const APlayerController* Player)
        {
            const FName Forward(TEXT("MoveForward"));
            const FName Right(TEXT("MoveRight"));
            FString Keys[4];
            for (const FInputAxisKeyMapping& Mapping : Settings.GetAxisMappings())
            {
                if (!IsDesktopKey(Mapping.Key) || Mapping.Scale == 0.f) continue;

                int32 Index;
                if (Mapping.AxisName == Forward) Index = Mapping.Scale > 0.f ? 0 : 2;
                else if (Mapping.AxisName == Right) Index = Mapping.Scale < 0.f ? 1 : 3;
                else continue;
                if (Keys[Index].IsEmpty()) Keys[Index] = KeyName(Mapping.Key);
            }
            if (Player)
            {
                using EDirection = FrontRoomsKeyboardMovementBinding::EDirection;
                constexpr EDirection Order[] = {EDirection::Forward, EDirection::Left, EDirection::Back, EDirection::Right};
                for (int32 I = 0; I < UE_ARRAY_COUNT(Order); ++I)
                {
                    const auto Key = FrontRoomsKeyboardMovementBinding::Current(*Player, Order[I]);
                    if (Key.IsValid()) Keys[I] = KeyName(Key);
                }
            }

            TArray<FString, TInlineAllocator<4>> BoundKeys;
            bool bAllSingle = true;
            for (const FString& Key : Keys)
            {
                if (Key.IsEmpty()) continue;
                bAllSingle &= Key.Len() == 1;
                BoundKeys.Add(Key);
            }
            return FString::Join(BoundKeys, bAllSingle ? TEXT("") : TEXT(" "));
        }

        FString InteractKey(TConstArrayView<FInputActionKeyMapping> Mappings)
        {
            const FName Use(TEXT("Interact"));
            for (const FInputActionKeyMapping& Mapping : Mappings)
            {
                if (Mapping.ActionName != Use || !IsDesktopKey(Mapping.Key)) continue;
                FString Label;
                if (Mapping.bCtrl) Label += TEXT("CTRL+");
                if (Mapping.bAlt) Label += TEXT("ALT+");
                if (Mapping.bShift) Label += TEXT("SHIFT+");
                if (Mapping.bCmd) Label += TEXT("CMD+");
                return Label + KeyName(Mapping.Key);
            }
            return {};
        }

        FSlateFontInfo LegendFont(FStringView Language)
        {
            const TCHAR* File = TEXT("IBMPlexMono-Regular.ttf");
            float Size = 13.f;
            if (Language.Equals(TEXTVIEW("zh-Hans"))) { File = TEXT("NotoSansSC-Regular.ttf"); Size = 16.f; }
            else if (Language.Equals(TEXTVIEW("zh-Hant"))) { File = TEXT("NotoSansTC-Regular.otf"); Size = 16.f; }
            else if (Language.Equals(TEXTVIEW("ja"))) { File = TEXT("NotoSansJP-Regular.otf"); Size = 16.f; }
            else if (Language.Equals(TEXTVIEW("ko"))) { File = TEXT("NotoSansKR-Regular.otf"); Size = 16.f; }

            static TMap<FName, TSharedPtr<const FCompositeFont>> Faces;
            auto& Face = Faces.FindOrAdd(FName(File));
            if (!Face)
            {
                const FString Path = FPaths::ConvertRelativePathToFull(
                    FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts") / File);
                if (FPaths::FileExists(Path))
                    Face = MakeShared<FCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
            }
            return Face ? FSlateFontInfo(Face, Size * PointsPerPixel) :
                FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size * PointsPerPixel);
        }
    }

    EInputDevice GetDevice(const APlayerController* Player)
    {
        const auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
        const auto* Devices = UInputDeviceSubsystem::Get();
        const bool bPad = Local && Devices && Devices->GetMostRecentlyUsedHardwareDevice(
            Local->GetPlatformUserId()).PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;
        return bPad ? FrontRoomsTitleDevice(Player, EFrontRoomsTitleInput::Gamepad) : EInputDevice::KeyboardMouse;
    }

    bool IsHandsetButton(const FKey& Key)
    {
        return Key == EKeys::Android_Back || Key == EKeys::Android_Volume_Up || Key == EKeys::Android_Volume_Down;
    }

    TOptional<EInputDevice> GetPressedDevice(const APlayerController& Player)
    {
        const UPlayerInput* Input = Player.PlayerInput.Get();
        if (!Input) return {};
        // A stick or a trigger counts from three tenths of its way on, as for the touch controls.
        constexpr double Past = .3;
        const auto Tilt = [Input](const FKey& X, const FKey& Y) { return FVector2D(Input->GetRawKeyValue(X), Input->GetRawKeyValue(Y)).Size(); };
        bool bPad = Tilt(EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY) > Past || Tilt(EKeys::Gamepad_RightX, EKeys::Gamepad_RightY) > Past ||
            Input->GetRawKeyValue(EKeys::Gamepad_LeftTriggerAxis) > Past || Input->GetRawKeyValue(EKeys::Gamepad_RightTriggerAxis) > Past;
        bool bKeyboard = false;
        if (Input->WasJustPressed(EKeys::AnyKey))
        {
            // Not the buttons that the engine makes of a stick's or a trigger's way, and not the mouse's.
            static const TArray<FKey> Buttons = []
            {
                TArray<FKey> Keys;
                EKeys::GetAllKeys(Keys);
                Keys.RemoveAll([](const FKey& Key)
                {
                    return Key == EKeys::AnyKey || Key.IsAnalog() || Key.IsButtonAxis() || Key.IsMouseButton() || Key.IsTouch() ||
                        Key.IsGesture() || IsHandsetButton(Key);
                });
                return Keys;
            }();
            for (const FKey& Key : Buttons)
                if (Input->WasJustPressed(Key)) (Key.IsGamepadKey() ? bPad : bKeyboard) = true;
        }
        if (bPad) return FrontRoomsTitleDevice(&Player, EFrontRoomsTitleInput::Gamepad);
        return bKeyboard ? TOptional<EInputDevice>(EInputDevice::KeyboardMouse) : TOptional<EInputDevice>();
    }

    FString GetUseKey(EInputDevice Device, const APlayerController* Player)
    {
        if (Device != EInputDevice::KeyboardMouse)
            return PadLabel(Device, Player, FrontRoomsDesktopPadBinding::EAction::Use);
        if (const UPlayerInput* Input = Player ? Player->PlayerInput.Get() : nullptr)
            return InteractKey(Input->GetKeysForAction(TEXT("Interact")));
        return InteractKey(GetDefault<UInputSettings>()->GetActionMappings());
    }

    FString GetBackKey(EInputDevice Device, const APlayerController* Player)
    {
        return Device == EInputDevice::KeyboardMouse ? GetUseKey(Device, Player) :
            PadLabel(Device, Player, FrontRoomsDesktopPadBinding::EAction::Back);
    }

    FString GetPhoneKey(EInputDevice Device)
    {
        return Device == EInputDevice::KeyboardMouse ? KeyName(EKeys::Tab) :
            FrontRoomsDesktopPadBinding::Label(EKeys::Gamepad_RightShoulder, PadFamily(Device));
    }

    std::array<FString, 5> MakePairs(FStringView Language, EInputDevice Device,
        const APlayerController* Player)
    {
        const bool bPad = Device != EInputDevice::KeyboardMouse;
        const auto Translate = [Language](FStringView Words)
        {
            return FrontRoomsPhoneText::Translate(Words, Language);
        };
        const auto Pair = [&Translate](FStringView Pattern, const FString& Key)
        {
            if (Key.IsEmpty()) return FString();
            FString Words = Translate(Pattern);
            Words.ReplaceInline(TEXT("{0}"), *Key, ESearchCase::CaseSensitive);
            return Words;
        };

        const FString Move = bPad ? Translate(TEXTVIEW("LEFT STICK")) : MoveKeys(*GetDefault<UInputSettings>(), Player);
        const FString Look = Translate(bPad ? TEXTVIEW("RIGHT STICK") : TEXTVIEW("MOUSE"));
        namespace Keyboard = FrontRoomsDesktopKeyboardProfile;
        const FString Sprint = bPad ? PadLabel(Device, Player, FrontRoomsDesktopPadBinding::EAction::Sprint) :
            Keyboard::Label(Keyboard::Key(Player, Keyboard::EAction::Sprint));
        const FString Slow = bPad ? Translate(TEXTVIEW("HALF TILT")) :
            Keyboard::Label(Keyboard::Key(Player, Keyboard::EAction::Slow));
        return {
            Pair(TEXTVIEW("{0}  MOVE"), Move),
            Pair(TEXTVIEW("{0}  LOOK"), Look),
            Pair(TEXTVIEW("{0}  SPRINT"), Sprint),
            Pair(TEXTVIEW("{0}  SLOW"), Slow),
            Pair(TEXTVIEW("{0}  USE"), GetUseKey(Device, Player))
        };
    }

    FComposition Compose(FStringView Language, bool bDoorLesson, EInputDevice Device,
        const APlayerController* Player)
    {
        FComposition Result;
        auto Pairs = MakePairs(Language, Device, Player);
        TArray<FString, TInlineAllocator<5>> BoundPairs;
        for (FString& Pair : Pairs)
            if (!Pair.IsEmpty()) BoundPairs.Add(MoveTemp(Pair));
        Result.Words[0] = FString::Join(BoundPairs, TEXT("    "));
        if (bDoorLesson)
            Result.Words[1] = FrontRoomsPhoneText::Translate(TEXTVIEW("WALK INTO DOORS  \u00b7  STEP BACK TO SHUT"), Language);
        Result.Font = LegendFont(Language);
        const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        for (std::size_t I = 0; I < Result.Words.size(); ++I)
            Result.Widths[I] = float(Measure->Measure(Result.Words[I], Result.Font).X);
        return Result;
    }

    int32 PaintRow(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FString& Words, const FSlateFontInfo& Font, const frontrooms::migration::title_prompt::Row& Pose, int32 Row)
    {
        const FVector2D View = Geometry.GetLocalSize();
        if (View.X <= 0. || View.Y <= 0. || Pose.alpha <= 0.f || Words.IsEmpty()) return Layer;

        // CanvasScaler MatchWidthOrHeight (.5) uses the mean of the two log scales.
        const float Scale = static_cast<float>(FMath::Sqrt(View.X / ReferenceWidth * View.Y / ReferenceHeight));
        const auto& Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const float Alpha = Pose.alpha;
        const float MidpointY = ControlsCenter + Row * DoorLessonPitch;
        const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(244, 241, 232)).CopyWithNewOpacity(Alpha);
        const FLinearColor Keyline = FLinearColor::FromSRGBColor(FColor(20, 20, 20)).CopyWithNewOpacity(Alpha * KeylineTapAlpha);
        const FVector2f TextSize(Measure->Measure(Words, Font));
        const FVector2f Origin((View - FVector2D(TextSize) * Scale) * .5 + FVector2D(Pose.offset, MidpointY) * Scale);
        const auto Draw = [&](int32 DrawLayer, FVector2f Offset, FLinearColor Color)
        {
            FSlateDrawElement::MakeText(Elements, DrawLayer,
                Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Scale, Origin + Offset * Scale)),
                Words, Font, ESlateDrawEffect::None, Color);
        };
        Draw(Layer, FVector2f(-1.f, -1.f), Keyline);
        Draw(Layer, FVector2f(-1.f, 1.f), Keyline);
        Draw(Layer, FVector2f(1.f, -1.f), Keyline);
        Draw(Layer, FVector2f(1.f, 1.f), Keyline);
        Draw(Layer + 1, FVector2f::ZeroVector, Paper);
        return Layer + 2;
    }

    int32 Paint(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
        const FComposition& Composition, const FMotion::Frame& Pose)
    {
        int32 Top = Layer;
        for (std::size_t I = 0; I < Composition.Words.size(); ++I)
            Top = FMath::Max(Top, PaintRow(Geometry, Elements, Layer, Composition.Words[I], Composition.Font, Pose[I], int32(I)));
        return Top;
    }
}
