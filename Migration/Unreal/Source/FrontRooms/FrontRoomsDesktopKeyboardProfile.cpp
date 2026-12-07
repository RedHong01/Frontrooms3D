#include "FrontRoomsDesktopKeyboardProfile.h"

#include "Engine/World.h"
#include "FrontRoomsCampaign.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/ConfigCacheIni.h"
#include <algorithm>
#include <array>

namespace FrontRoomsDesktopKeyboardProfile
{
    namespace
    {
        namespace Control = frontrooms::migration::controls;

        constexpr TCHAR Section[] = TEXT("FrontRooms.Controls");
        constexpr TCHAR Preference[] = TEXT("KeyboardBindingsV1");
        constexpr TCHAR DefaultsMarker[] = TEXT("defaults");
        const FName CloseUpBack(TEXT("FrontRoomsKeyboardCloseUpBack"));

        struct FSlot
        {
            FName Mapping;
            float Scale;
            const TCHAR* LegacyPreference;
            const char* SourceName;
            FKey Stock;
        };

        const std::array Slots{
            FSlot{TEXT("MoveForward"), 1.f, TEXT("ForwardKeyboard"), "Forward", EKeys::W},
            FSlot{TEXT("MoveForward"), -1.f, TEXT("BackKeyboard"), "Back", EKeys::S},
            FSlot{TEXT("MoveRight"), -1.f, TEXT("LeftKeyboard"), "Left", EKeys::A},
            FSlot{TEXT("MoveRight"), 1.f, TEXT("RightKeyboard"), "Right", EKeys::D},
            FSlot{TEXT("FrontRoomsKeyboardSprint"), 0.f, TEXT("SprintKeyboard"), "Sprint", EKeys::LeftControl},
            FSlot{TEXT("Interact"), 0.f, TEXT("UseKeyboard"), "Use", EKeys::E},
            FSlot{TEXT("FrontRoomsKeyboardEndRun"), 0.f, TEXT("EndRunKeyboard"), "Restart", EKeys::R},
            FSlot{TEXT("FrontRoomsKeyboardZoom"), 0.f, TEXT("ZoomKeyboard"), "Zoom", EKeys::RightMouseButton},
            FSlot{TEXT("FrontRoomsKeyboardSlow"), 0.f, TEXT("SlowKeyboard"), "Slow", EKeys::LeftShift},
        };

        static_assert(static_cast<size_t>(EAction::PadUse) == Slots.size());
        constexpr size_t Index(EAction Action) { return static_cast<size_t>(Action); }
        constexpr bool IsKeyboardAction(EAction Action) { return Index(Action) < Slots.size(); }
        constexpr std::array MoveOrder{EAction::Forward, EAction::Left, EAction::Back, EAction::Right};
        using FKeys = std::array<FKey, Slots.size()>;

        bool IsDigitalDesktop(FKey Key)
        {
            return Key.IsValid() && !Key.IsAnalog() && !Key.IsGamepadKey() && !Key.IsTouch() &&
                Key != EKeys::AnyKey && Key != EKeys::MouseScrollUp && Key != EKeys::MouseScrollDown;
        }

        bool IsArrow(FKey Key)
        {
            return Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right;
        }

        std::string SourcePath(FKey Key)
        {
            static const struct { FKey Key; const char* Path; } Aliases[] = {
                {EKeys::LeftMouseButton, "<mouse>/leftbutton"}, {EKeys::RightMouseButton, "<mouse>/rightbutton"},
                {EKeys::MiddleMouseButton, "<mouse>/middlebutton"}, {EKeys::ThumbMouseButton, "<mouse>/backbutton"},
                {EKeys::ThumbMouseButton2, "<mouse>/forwardbutton"}, {EKeys::MouseScrollUp, "<mouse>/scroll/y"},
                {EKeys::MouseScrollDown, "<mouse>/scroll/y"}, {EKeys::MouseWheelAxis, "<mouse>/scroll/y"},
                {EKeys::MouseX, "<mouse>/delta"}, {EKeys::MouseY, "<mouse>/delta"},
                {EKeys::LeftControl, "<keyboard>/leftctrl"}, {EKeys::RightControl, "<keyboard>/rightctrl"},
                {EKeys::LeftCommand, "<keyboard>/leftmeta"}, {EKeys::RightCommand, "<keyboard>/rightmeta"},
                {EKeys::Up, "<keyboard>/uparrow"}, {EKeys::Down, "<keyboard>/downarrow"},
                {EKeys::Left, "<keyboard>/leftarrow"}, {EKeys::Right, "<keyboard>/rightarrow"},
                {EKeys::SpaceBar, "<keyboard>/space"}, {EKeys::Tilde, "<keyboard>/backquote"},
                {EKeys::Apostrophe, "<keyboard>/quote"}, {EKeys::Hyphen, "<keyboard>/minus"},
                {EKeys::Zero, "<keyboard>/0"}, {EKeys::One, "<keyboard>/1"}, {EKeys::Two, "<keyboard>/2"},
                {EKeys::Three, "<keyboard>/3"}, {EKeys::Four, "<keyboard>/4"}, {EKeys::Five, "<keyboard>/5"},
                {EKeys::Six, "<keyboard>/6"}, {EKeys::Seven, "<keyboard>/7"}, {EKeys::Eight, "<keyboard>/8"},
                {EKeys::Nine, "<keyboard>/9"}, {EKeys::NumPadZero, "<keyboard>/numpad0"},
                {EKeys::NumPadOne, "<keyboard>/numpad1"}, {EKeys::NumPadTwo, "<keyboard>/numpad2"},
                {EKeys::NumPadThree, "<keyboard>/numpad3"}, {EKeys::NumPadFour, "<keyboard>/numpad4"},
                {EKeys::NumPadFive, "<keyboard>/numpad5"}, {EKeys::NumPadSix, "<keyboard>/numpad6"},
                {EKeys::NumPadSeven, "<keyboard>/numpad7"}, {EKeys::NumPadEight, "<keyboard>/numpad8"},
                {EKeys::NumPadNine, "<keyboard>/numpad9"},
                {EKeys::Add, "<keyboard>/numpadplus"}, {EKeys::Subtract, "<keyboard>/numpadminus"},
                {EKeys::Multiply, "<keyboard>/numpadmultiply"}, {EKeys::Divide, "<keyboard>/numpaddivide"},
                {EKeys::Decimal, "<keyboard>/numpadperiod"},
            };
            for (const auto& Alias : Aliases)
                if (Alias.Key == Key) return Alias.Path;

            if (!IsDigitalDesktop(Key) || Key.IsMouseButton()) return {};
            const FString Name = Key.GetFName().ToString().ToLower();
            if (Name.Contains(TEXT("=")) || Name.Contains(TEXT("|"))) return {};
            return std::string("<keyboard>/") + TCHAR_TO_UTF8(*Name);
        }

        FKey NativeKey(std::string_view Path)
        {
            static const TMap<FString, FKey> Keys = []
            {
                TArray<FKey> Registered;
                EKeys::GetAllKeys(Registered);
                TMap<FString, FKey> Out;
                for (const FKey& Key : Registered)
                {
                    if (!IsDigitalDesktop(Key)) continue;
                    const auto Path = SourcePath(Key);
                    if (!Path.empty()) Out.Add(UTF8_TO_TCHAR(Path.c_str()), Key);
                }
                return Out;
            }();
            const FUTF8ToTCHAR Text(Path.data(), int32(Path.size()));
            const auto* Key = Keys.Find(FString(Text.Length(), Text.Get()));
            return Key ? *Key : FKey();
        }

        FKey Primary(const UPlayerInput& Input, const FSlot& Slot)
        {
            FKey Key;
            if (Slot.Scale == 0.f)
            {
                for (const auto& Mapping : Input.GetKeysForAction(Slot.Mapping))
                {
                    if (Mapping.Key.IsGamepadKey() || Mapping.Key.IsTouch()) continue;
                    if (Key.IsValid() || !IsDigitalDesktop(Mapping.Key) || Mapping.bShift || Mapping.bCtrl ||
                        Mapping.bAlt || Mapping.bCmd) return {};
                    Key = Mapping.Key;
                }
            }
            else
            {
                for (const auto& Mapping : Input.GetKeysForAxis(Slot.Mapping))
                {
                    if (Mapping.Scale != Slot.Scale || !IsDigitalDesktop(Mapping.Key) || IsArrow(Mapping.Key)) continue;
                    if (Key.IsValid()) return {};
                    Key = Mapping.Key;
                }
            }
            return Key;
        }

        TOptional<FKeys> Read(const APlayerController& Player)
        {
            const auto* Input = Player.PlayerInput.Get();
            if (!Input || !Player.IsLocalController()) return {};
            FKeys Keys;
            TSet<FKey> Used;
            for (size_t I = 0; I < Slots.size(); ++I)
            {
                Keys[I] = Primary(*Input, Slots[I]);
                if (SourcePath(Keys[I]).empty() || Used.Contains(Keys[I])) return {};
                Used.Add(Keys[I]);
            }
            const auto& Back = Input->GetKeysForAction(CloseUpBack);
            if (Back.Num() != 1 || Back[0].Key != Keys[Index(EAction::Back)] ||
                Back[0].bShift || Back[0].bCtrl || Back[0].bAlt || Back[0].bCmd) return {};
            return Keys;
        }

        bool IsCampaignPaused(const APlayerController& Player)
        {
            const auto* World = Player.GetWorld();
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            return Mode && Mode->IsCampaignPaused();
        }

        bool IsExternallyFixed(const UPlayerInput& Input, const FKeys& Keys, FKey Key)
        {
            const auto* Settings = GetDefault<UInputSettings>();
            if (Settings->ConsoleKeys.Contains(Key) || Key == EKeys::O || Key == EKeys::Q || Key == EKeys::T ||
                Key == EKeys::F3 || Key == EKeys::F11 || Key == EKeys::Home || Key == EKeys::End ||
                Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::BackSpace ||
                Key == EKeys::PageUp || Key == EKeys::PageDown || Key == EKeys::LeftBracket ||
                Key == EKeys::RightBracket || Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three) return true;

            TSet<FName> Actions, Axes;
            for (const auto& Entry : Settings->GetActionMappings())
            {
                const auto Name = Entry.ActionName;
                // The legacy Sprint action is only bound by the non-authored movement path.
                if (Name == CloseUpBack || Name == TEXT("Sprint")) continue;
                if (std::none_of(Slots.begin(), Slots.end(), [Name](const auto& Slot)
                    { return Slot.Scale == 0.f && Slot.Mapping == Name; }))
                    Actions.Add(Name);
            }
            for (const auto& Entry : Settings->GetAxisMappings()) Axes.Add(Entry.AxisName);

            for (FName Name : Actions)
                for (const auto& Mapping : Input.GetKeysForAction(Name))
                    if (Mapping.Key == Key) return true;
            for (FName Name : Axes)
                for (const auto& Mapping : Input.GetKeysForAxis(Name))
                {
                    if (Mapping.Key != Key) continue;
                    bool bEditable = false;
                    for (const auto Action : MoveOrder)
                    {
                        const auto& Slot = Slots[Index(Action)];
                        bEditable |= Name == Slot.Mapping && Mapping.Scale == Slot.Scale && Key == Keys[Index(Action)];
                    }
                    if (!bEditable) return true;
                }
            return false;
        }

        void Append(std::string& Record, const FSlot& Slot, FKey Key)
        {
            const auto Path = SourcePath(Key);
            if (Path.empty() || Key == Slot.Stock) return;
            if (!Record.empty()) Record += '|';
            Record += Slot.SourceName;
            Record += '=';
            Record += Path;
        }

        TOptional<Control::Profile> SourceProfile(const FKeys& Keys)
        {
            Control::Profile Profile(PLATFORM_MAC || PLATFORM_IOS);
            std::string Record;
            for (size_t I = 0; I < Slots.size(); ++I) Append(Record, Slots[I], Keys[I]);
            Profile.Load(Record);
            for (size_t I = 0; I < Slots.size(); ++I)
                if (Profile.Effective(static_cast<EAction>(I)) != SourcePath(Keys[I])) return {};
            return Profile;
        }

        FAssessment Assess(const UPlayerInput& Input, const FKeys& Keys, const Control::Profile& Profile,
            EAction Action, FKey Candidate)
        {
            if (Candidate == Keys[Index(Action)]) return {EResult::Unchanged, Action, ELock::None, {}};
            const auto Decision = Profile.Check(Action, SourcePath(Candidate));
            if (Decision.result == Control::Decision::Locked) return {EResult::Locked, Action, Decision.lock, Candidate};
            if (!IsDigitalDesktop(Candidate) || Decision.result == Control::Decision::Reserved ||
                IsExternallyFixed(Input, Keys, Candidate)) return {EResult::Fixed, Action, Decision.lock, Candidate};
            if (Decision.result == Control::Decision::Taken)
            {
                const FKey Old = Keys[Index(Action)];
                const auto Reverse = Profile.Check(Decision.owner, SourcePath(Old));
                if (Reverse.result == Control::Decision::Locked) return {EResult::Locked, Decision.owner, Reverse.lock, Old};
                if (Reverse.result == Control::Decision::Reserved || IsExternallyFixed(Input, Keys, Old))
                    return {EResult::Fixed, Decision.owner, Reverse.lock, Old};
                return {EResult::Taken, Decision.owner, ELock::None, {}};
            }
            return {EResult::Applied, Action, ELock::None, {}};
        }

        FKeys NativeKeys(const Control::Profile& Profile)
        {
            FKeys Keys;
            for (size_t I = 0; I < Slots.size(); ++I)
                Keys[I] = NativeKey(Profile.Effective(static_cast<EAction>(I)));
            return Keys;
        }

        void Replace(UPlayerInput& Input, const FKeys& Before, const FKeys& After)
        {
            const size_t Back = Index(EAction::Back);
            for (size_t I = 0; I < Slots.size(); ++I)
            {
                if (Before[I] == After[I]) continue;
                const auto& Slot = Slots[I];
                if (Slot.Scale != 0.f) Input.RemoveAxisMapping({Slot.Mapping, Before[I], Slot.Scale});
                else Input.RemoveActionMapping({Slot.Mapping, Before[I]});
                if (I == Back) Input.RemoveActionMapping({CloseUpBack, Before[I]});
            }
            for (size_t I = 0; I < Slots.size(); ++I)
            {
                if (Before[I] == After[I]) continue;
                const auto& Slot = Slots[I];
                if (Slot.Scale != 0.f) Input.AddAxisMapping({Slot.Mapping, After[I], Slot.Scale});
                else Input.AddActionMapping({Slot.Mapping, After[I]});
                if (I == Back) Input.AddActionMapping({CloseUpBack, After[I]});
            }
        }

        EResult Install(APlayerController& Player, const FKeys& Before, const FKeys& After)
        {
            if (Before == After) return EResult::Unchanged;
            auto& Input = *Player.PlayerInput;
            for (size_t I = 0; I < Slots.size(); ++I)
            {
                if (!After[I].IsValid()) return EResult::Unavailable;
                if (Before[I] == After[I]) continue;
                if (IsExternallyFixed(Input, Before, After[I])) return EResult::Fixed;
                if (Player.IsInputKeyDown(Before[I]) || Player.IsInputKeyDown(After[I])) return EResult::Busy;
            }

            Replace(Input, Before, After);
            const auto Actual = Read(Player);
            if (Actual && *Actual == After) return EResult::Applied;
            Replace(Input, After, Before);
            return EResult::Unavailable;
        }

        EResult InstallAndSave(APlayerController& Player, const FKeys& Before, const Control::Profile& Profile)
        {
            const auto Result = Install(Player, Before, NativeKeys(Profile));
            if (Result != EResult::Applied || !GConfig) return Result;
            const auto Overrides = Profile.Overrides();
            GConfig->SetString(Section, Preference, Overrides.empty() ? DefaultsMarker : UTF8_TO_TCHAR(Overrides.c_str()),
                GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
            return Result;
        }
    }

    FKey Key(const APlayerController* Player, EAction Action)
    {
        if (!IsKeyboardAction(Action)) return {};
        if (!Player) return Default(Action);
        const auto* Input = Player->PlayerInput.Get();
        return Input ? Primary(*Input, Slots[Index(Action)]) : FKey();
    }

    FKey Default(EAction Action) { return IsKeyboardAction(Action) ? Slots[Index(Action)].Stock : FKey(); }

    FString Label(const FKey& Key)
    {
        if (Key == EKeys::LeftMouseButton) return TEXT("LEFT CLICK");
        if (Key == EKeys::RightMouseButton) return TEXT("RIGHT CLICK");
        if (Key == EKeys::MiddleMouseButton) return TEXT("MIDDLE CLICK");
        if (Key == EKeys::ThumbMouseButton) return TEXT("MOUSE BACK");
        if (Key == EKeys::ThumbMouseButton2) return TEXT("MOUSE FORWARD");
        return Key.GetDisplayName(false).ToString().ToUpper();
    }

    bool CanEdit(const APlayerController& Player) { return Read(Player).IsSet(); }

    FAssessment Assess(const APlayerController& Player, EAction Action, FKey Candidate)
    {
        const auto Before = Read(Player);
        if (!Before || !IsKeyboardAction(Action)) return {EResult::Unavailable, Action, ELock::None, {}};
        const auto Profile = SourceProfile(*Before);
        return Profile ? Assess(*Player.PlayerInput, *Before, *Profile, Action, Candidate)
            : FAssessment{EResult::Unavailable, Action, ELock::None, {}};
    }

    EResult Change(APlayerController& Player, EAction Action, FKey Candidate, bool bConfirmSwap)
    {
        if (!IsKeyboardAction(Action) || !IsCampaignPaused(Player)) return EResult::Unavailable;
        const auto Before = Read(Player);
        if (!Before) return EResult::Unavailable;
        auto Profile = SourceProfile(*Before);
        if (!Profile) return EResult::Unavailable;
        const auto Result = Assess(*Player.PlayerInput, *Before, *Profile, Action, Candidate).Result;
        if (Result != EResult::Applied && !(Result == EResult::Taken && bConfirmSwap)) return Result;
        if (!Profile->Change(Action, SourcePath(Candidate), bConfirmSwap)) return EResult::Unavailable;
        return InstallAndSave(Player, *Before, *Profile);
    }

    EResult Reset(APlayerController& Player, EAction Action)
    {
        if (!IsKeyboardAction(Action)) return EResult::Unavailable;
        return ResetActions(Player, MakeArrayView(&Action, 1));
    }

    EResult ResetActions(APlayerController& Player, TConstArrayView<EAction> Actions)
    {
        if (!IsCampaignPaused(Player)) return EResult::Unavailable;
        const auto Before = Read(Player);
        if (!Before) return EResult::Unavailable;
        auto Profile = SourceProfile(*Before);
        if (!Profile) return EResult::Unavailable;
        for (const auto Action : Actions)
        {
            if (!IsKeyboardAction(Action)) return EResult::Unavailable;
            Profile->Reset(Action);
        }
        return InstallAndSave(Player, *Before, *Profile);
    }

    EResult ResetMovement(APlayerController& Player)
    {
        return ResetActions(Player, MakeArrayView(MoveOrder.data(), int32(MoveOrder.size())));
    }

    EResult ResetAll(APlayerController& Player)
    {
        if (!IsCampaignPaused(Player)) return EResult::Unavailable;
        const auto Before = Read(Player);
        if (!Before) return EResult::Unavailable;
        return InstallAndSave(Player, *Before, Control::Profile(PLATFORM_MAC || PLATFORM_IOS));
    }

    bool HasChanges(const APlayerController& Player)
    {
        const auto Before = Read(Player);
        if (!Before) return false;
        for (size_t I = 0; I < Slots.size(); ++I)
            if ((*Before)[I] != Slots[I].Stock) return true;
        return false;
    }

    bool HasMovementChanges(const APlayerController& Player)
    {
        const auto Before = Read(Player);
        if (!Before) return false;
        return std::any_of(MoveOrder.begin(), MoveOrder.end(), [&Before](EAction Action)
            { return (*Before)[Index(Action)] != Default(Action); });
    }

    void Restore(APlayerController& Player)
    {
        const auto Before = Read(Player);
        if (!Before || !GConfig) return;

        FString Stored;
        std::string Record;
        if (GConfig->GetString(Section, Preference, Stored, GGameUserSettingsIni))
        {
            TArray<FString> Entries;
            Stored.ParseIntoArray(Entries, TEXT("|"));
            for (const auto& Entry : Entries)
            {
                FString Name, Path;
                if (!Entry.Split(TEXT("="), &Name, &Path)) continue;
                const auto Slot = std::find_if(Slots.begin(), Slots.end(), [&Name](const FSlot& Row)
                    { return Name == UTF8_TO_TCHAR(Row.SourceName); });
                if (Slot == Slots.end()) continue;
                const auto Candidate = NativeKey(TCHAR_TO_UTF8(*Path.TrimStartAndEnd().ToLower()));
                if (Candidate.IsValid() && !IsExternallyFixed(*Player.PlayerInput, *Before, Candidate))
                    Append(Record, *Slot, Candidate);
            }
        }
        else
        {
            bool bHasLegacy = false;
            for (size_t I = 0; I < Slots.size(); ++I)
            {
                FString Value;
                FKey Candidate = (*Before)[I];
                if (GConfig->GetString(Section, Slots[I].LegacyPreference, Value, GGameUserSettingsIni))
                {
                    bHasLegacy = true;
                    const FKey Legacy{FName(*Value)};
                    if (Legacy.IsValid() && !IsExternallyFixed(*Player.PlayerInput, *Before, Legacy)) Candidate = Legacy;
                }
                Append(Record, Slots[I], Candidate);
            }
            if (!bHasLegacy) return;
        }

        Control::Profile Desired(PLATFORM_MAC || PLATFORM_IOS);
        Desired.Load(Record);
        Install(Player, *Before, NativeKeys(Desired));
    }
}
