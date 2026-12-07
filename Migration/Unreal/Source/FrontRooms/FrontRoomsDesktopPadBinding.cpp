#include "FrontRoomsDesktopPadBinding.h"

#include "FrontRoomsCampaign.h"
#include "Containers/StaticArray.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/ConfigCacheIni.h"
#include "../../../UnrealCore/FrontRoomsControlProfile.hpp"

namespace FrontRoomsDesktopPadBinding
{
    namespace
    {
        namespace Control = frontrooms::migration::controls;
        constexpr TCHAR Section[] = TEXT("FrontRooms.Controls");
        constexpr TCHAR Preference[] = TEXT("PadBindings");
        constexpr TCHAR LegacyPreference[] = TEXT("PadUseBackSwapped");
        struct FSlot
        {
            FName Input;
            const char* Preference;
            Control::BoardAction Action;
        };

        const FSlot Slots[] = {
            {TEXT("FrontRoomsPadInteract"), "PadUse", Control::BoardAction::PadUse},
            {TEXT("FrontRoomsPadSprint"), "PadSprint", Control::BoardAction::PadSprint},
            {TEXT("FrontRoomsPadCloseUpBack"), "PadBack", Control::BoardAction::PadBack},
            {TEXT("FrontRoomsPadZoom"), "PadZoom", Control::BoardAction::PadZoom},
        };
        using FMappings = TStaticArray<FInputActionKeyMapping, UE_ARRAY_COUNT(Slots)>;

        struct FControlKey { const FKey* Key; std::string_view Path; };
        const FControlKey Controls[] = {
            {&EKeys::Gamepad_FaceButton_Bottom, "<gamepad>/buttonsouth"}, {&EKeys::Gamepad_FaceButton_Right, "<gamepad>/buttoneast"},
            {&EKeys::Gamepad_FaceButton_Left, "<gamepad>/buttonwest"}, {&EKeys::Gamepad_FaceButton_Top, "<gamepad>/buttonnorth"},
            {&EKeys::Gamepad_LeftShoulder, "<gamepad>/leftshoulder"}, {&EKeys::Gamepad_RightShoulder, "<gamepad>/rightshoulder"},
            {&EKeys::Gamepad_LeftTrigger, "<gamepad>/lefttrigger"}, {&EKeys::Gamepad_RightTrigger, "<gamepad>/righttrigger"},
            {&EKeys::Gamepad_LeftThumbstick, "<gamepad>/leftstickpress"}, {&EKeys::Gamepad_RightThumbstick, "<gamepad>/rightstickpress"},
            {&EKeys::Gamepad_Special_Left, "<gamepad>/select"}, {&EKeys::Gamepad_Special_Right, "<gamepad>/start"},
            {&EKeys::Gamepad_DPad_Up, "<gamepad>/dpad/up"}, {&EKeys::Gamepad_DPad_Down, "<gamepad>/dpad/down"},
            {&EKeys::Gamepad_DPad_Left, "<gamepad>/dpad/left"}, {&EKeys::Gamepad_DPad_Right, "<gamepad>/dpad/right"},
        };

        int32 Index(EAction Action) { return int32(Action); }

        FKey NativeKey(std::string_view Path)
        {
            for (const auto& Candidate : Controls)
                if (Candidate.Path == Path) return *Candidate.Key;
            return EKeys::Invalid;
        }

        TOptional<FInputActionKeyMapping> ReadSlot(const APlayerController* Player, int32 At)
        {
            const UPlayerInput* Input = Player ? Player->PlayerInput.Get() : nullptr;
            if (!Input) return {};
            const auto& Keys = Input->GetKeysForAction(Slots[At].Input);
            if (Keys.Num() != 1 || SourcePath(Keys[0].Key).empty() ||
                Keys[0].bShift || Keys[0].bCtrl || Keys[0].bAlt || Keys[0].bCmd) return {};
            return Keys[0];
        }

        TOptional<FMappings> Read(const APlayerController& Player)
        {
            if (!Player.IsLocalController()) return {};
            FMappings Mappings;
            TSet<FKey> Used;
            for (int32 At = 0; At < UE_ARRAY_COUNT(Slots); ++At)
            {
                const auto Mapping = ReadSlot(&Player, At);
                if (!Mapping || Used.Contains(Mapping->Key)) return {};
                Mappings[At] = Mapping.GetValue();
                Used.Add(Mapping->Key);
            }
            return Mappings;
        }

        Control::Profile Profile(const FMappings& Mappings)
        {
            std::string Stored;
            for (int32 At = 0; At < UE_ARRAY_COUNT(Slots); ++At)
            {
                if (!Stored.empty()) Stored += '|';
                Stored += Slots[At].Preference;
                Stored += '=';
                Stored += SourcePath(Mappings[At].Key);
            }
            Control::Profile Profile;
            Profile.Load(Stored);
            return Profile;
        }

        bool Apply(APlayerController& Player, const FMappings& Before, const Control::Profile& Desired)
        {
            FMappings After = Before;
            TArray<int32, TInlineAllocator<4>> Changed;
            for (int32 At = 0; At < UE_ARRAY_COUNT(Slots); ++At)
            {
                After[At].Key = NativeKey(Desired.Effective(Slots[At].Action));
                if (!After[At].Key.IsValid()) return false;
                if (After[At].Key == Before[At].Key) continue;
                if (Player.IsInputKeyDown(Before[At].Key) || Player.IsInputKeyDown(After[At].Key)) return false;
                Changed.Add(At);
            }

            auto& Input = *Player.PlayerInput;
            for (int32 At : Changed) Input.RemoveActionMapping(Before[At]);
            for (int32 At : Changed) Input.AddActionMapping(After[At]);
            const auto Actual = Read(Player);
            bool bVerified = Actual.IsSet();
            if (Actual)
                for (int32 At : Changed) bVerified &= (*Actual)[At].Key == After[At].Key;
            if (bVerified) return true;

            for (int32 At : Changed) Input.RemoveActionMapping(After[At]);
            for (int32 At : Changed) Input.AddActionMapping(Before[At]);
            return false;
        }

        bool Save(APlayerController& Player, const FMappings& Before, const Control::Profile& Desired)
        {
            const auto* Mode = Player.GetWorld() ? Player.GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            if (!Mode || !Mode->IsCampaignPaused() || !Apply(Player, Before, Desired)) return false;
            if (GConfig)
            {
                const std::string Overrides = Desired.Overrides();
                if (Overrides.empty()) GConfig->RemoveKey(Section, Preference, GGameUserSettingsIni);
                else GConfig->SetString(Section, Preference, UTF8_TO_TCHAR(Overrides.c_str()), GGameUserSettingsIni);
                GConfig->RemoveKey(Section, LegacyPreference, GGameUserSettingsIni);
                GConfig->Flush(false, GGameUserSettingsIni);
            }
            return true;
        }

        FAssessment AssessProfile(const Control::Profile& Profile, EAction Action, const FKey& Candidate)
        {
            const auto Target = Slots[Index(Action)].Action;
            const auto Check = Profile.Check(Target, SourcePath(Candidate));
            EAction Owner = Action;
            for (int32 At = 0; At < UE_ARRAY_COUNT(Slots); ++At)
                if (Slots[At].Action == Check.owner) Owner = EAction(At);
            switch (Check.result)
            {
                case Control::Decision::Available: return {EDecision::Available, Action};
                case Control::Decision::Unchanged: return {EDecision::Unchanged, Action};
                case Control::Decision::Taken:
                {
                    const auto Reverse = Profile.Check(Check.owner, Profile.Effective(Target));
                    if (Reverse.result != Control::Decision::Locked) return {EDecision::Taken, Owner};
                    return {EDecision::SprintLocked, Owner};
                }
                case Control::Decision::Locked:
                    return {Check.lock == Control::Lock::Sprint ? EDecision::SprintLocked : EDecision::PhoneLocked, Action};
                default: return {EDecision::Fixed, Action};
            }
        }
    }

    std::string_view SourcePath(const FKey& Key)
    {
        for (const auto& Candidate : Controls)
            if (*Candidate.Key == Key) return Candidate.Path;
        return {};
    }

    FString Label(const FKey& Key, EFamily Family)
    {
        using namespace frontrooms::migration::controls_board;
        const Pad Device = Family == EFamily::PlayStation ? Pad::PlayStation :
            Family == EFamily::Nintendo ? Pad::Nintendo : Pad::Xbox;
        const auto Path = SourcePath(Key);
        if (!Path.empty())
            for (const auto& Part : Parts(Deck::Controller))
                if (Part.face != PadFace::None && SameControl(Path, Part.control))
                    return FString(UTF8_TO_TCHAR(PadName(Device, Part.face).data()));

        if (Key == EKeys::Gamepad_LeftThumbstick) return Device == Pad::PlayStation ? TEXT("L3") : TEXT("LS");
        if (Key == EKeys::Gamepad_RightThumbstick) return Device == Pad::PlayStation ? TEXT("R3") : TEXT("RS");
        if (Key == EKeys::Gamepad_DPad_Up) return TEXT("D-PAD UP");
        if (Key == EKeys::Gamepad_DPad_Down) return TEXT("D-PAD DOWN");
        if (Key == EKeys::Gamepad_DPad_Left) return TEXT("D-PAD LEFT");
        if (Key == EKeys::Gamepad_DPad_Right) return TEXT("D-PAD RIGHT");
        if (Key == EKeys::Gamepad_Special_Left) return Device == Pad::PlayStation ? TEXT("SHARE") :
            Device == Pad::Nintendo ? TEXT("-") : TEXT("VIEW");
        return Key.GetDisplayName().ToString().ToUpper();
    }

    FKey Default(EAction Action) { return NativeKey(Control::Profile::Default(Slots[Index(Action)].Action)); }

    FKey Key(const APlayerController* Player, EAction Action)
    {
        if (const auto Mapping = ReadSlot(Player, Index(Action))) return Mapping->Key;
        return Default(Action);
    }

    bool CanSwap(const APlayerController& Player) { return Read(Player).IsSet(); }

    FAssessment Assess(const APlayerController& Player, EAction Action, const FKey& Candidate)
    {
        const auto Before = Read(Player);
        return Before ? AssessProfile(Profile(*Before), Action, Candidate) : FAssessment{EDecision::Fixed, Action};
    }

    bool Change(APlayerController& Player, EAction Action, FKey Candidate, bool bApproveSwap)
    {
        const auto Before = Read(Player);
        if (!Before) return false;
        auto Desired = Profile(*Before);
        const auto Assessment = AssessProfile(Desired, Action, Candidate);
        if (Assessment.Decision == EDecision::Unchanged) return true;
        if (Assessment.Decision != EDecision::Available && !(bApproveSwap && Assessment.Decision == EDecision::Taken))
            return false;
        return Desired.Change(Slots[Index(Action)].Action, SourcePath(Candidate), bApproveSwap) && Save(Player, *Before, Desired);
    }

    bool Reset(APlayerController& Player, EAction Action)
    {
        const auto Before = Read(Player);
        if (!Before) return false;
        auto Desired = Profile(*Before);
        return Desired.Reset(Slots[Index(Action)].Action) && Save(Player, *Before, Desired);
    }

    bool AllDefault(const APlayerController& Player)
    {
        const auto Before = Read(Player);
        return !Before || Profile(*Before).Overrides().empty();
    }

    bool ResetAll(APlayerController& Player)
    {
        const auto Before = Read(Player);
        return Before && Save(Player, *Before, Control::Profile{});
    }

    bool SetSwapped(APlayerController& Player, bool bSwapped)
    {
        // The shared handheld board and the original two-button workflow still toggle this physical pair.
        const FKey Use = Key(&Player, EAction::Use);
        const FKey Back = Key(&Player, EAction::Back);
        if (!((Use == Default(EAction::Use) && Back == Default(EAction::Back)) ||
            (Use == Default(EAction::Back) && Back == Default(EAction::Use)))) return false;
        return Change(Player, EAction::Use, Default(bSwapped ? EAction::Back : EAction::Use), true);
    }

    void Restore(APlayerController& Player)
    {
        const auto Before = Read(Player);
        if (!Before || !GConfig) return;
        Control::Profile Desired;
        FString Saved;
        if (GConfig->GetString(Section, Preference, Saved, GGameUserSettingsIni))
        {
            Desired.Load(TCHAR_TO_UTF8(*Saved));
        }
        else
        {
            bool bSwapped = false;
            if (GConfig->GetBool(Section, LegacyPreference, bSwapped, GGameUserSettingsIni) && bSwapped)
                Desired.Change(Control::BoardAction::PadUse, SourcePath(Default(EAction::Back)), true);
        }
        Apply(Player, *Before, Desired);
    }
}
