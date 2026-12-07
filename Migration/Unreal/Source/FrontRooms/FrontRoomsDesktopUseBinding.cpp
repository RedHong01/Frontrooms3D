#include "FrontRoomsDesktopUseBinding.h"

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"
#include "Engine/World.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/ConfigCacheIni.h"
#include "../../../UnrealCore/FrontRoomsControlProfile.hpp"

namespace FrontRoomsDesktopUseBinding
{
    namespace
    {
        namespace Control = frontrooms::migration::controls;
        constexpr auto Section = TEXT("FrontRooms.Controls");
        constexpr auto Preference = TEXT("UseKeyboard");
        const FName Interact(TEXT("Interact"));

        FString Letter(FKey Key)
        {
            const FString Name = Key.GetFName().ToString();
            return Name.Len() == 1 && Name[0] >= 'A' && Name[0] <= 'Z' ? Name : FString();
        }

        std::string Path(FKey Key)
        {
            const FString LetterName = Letter(Key);
            if (LetterName.IsEmpty()) return {};
            std::string Result = "<keyboard>/";
            Result += char(LetterName[0] - 'A' + 'a');
            return Result;
        }

        TOptional<FInputActionKeyMapping> DesktopMapping(TConstArrayView<FInputActionKeyMapping> Mappings)
        {
            TOptional<FInputActionKeyMapping> Found;
            for (const auto& Mapping : Mappings)
            {
                if (Mapping.ActionName != Interact || Mapping.Key.IsGamepadKey()) continue;
                if (Found.IsSet() || Mapping.bShift || Mapping.bCtrl || Mapping.bAlt || Mapping.bCmd || Letter(Mapping.Key).IsEmpty())
                    return {};
                Found = Mapping;
            }
            return Found;
        }

        bool IsOtherConfiguredInput(const UPlayerInput& Input, const UInputSettings& Settings, FKey Key)
        {
            TSet<FName> Actions;
            TSet<FName> Axes;
            for (const auto& Mapping : Settings.GetActionMappings())
                if (Mapping.ActionName != Interact) Actions.Add(Mapping.ActionName);
            for (const auto& Mapping : Settings.GetAxisMappings()) Axes.Add(Mapping.AxisName);

            for (FName Name : Actions)
                for (const auto& Mapping : Input.GetKeysForAction(Name))
                    if (Mapping.Key == Key) return true;
            for (FName Name : Axes)
                for (const auto& Mapping : Input.GetKeysForAxis(Name))
                    if (Mapping.Key == Key) return true;
            return false;
        }

        EResult Apply(APlayerController& Player, FKey Candidate)
        {
            UPlayerInput* Input = Player.PlayerInput;
            const auto* Settings = GetDefault<UInputSettings>();
            if (!Input || !Settings || !Player.IsLocalController() || FrontRoomsTouchDisplay::WantsTouchControls())
                return EResult::Unavailable;

            const auto Original = DesktopMapping(Input->GetKeysForAction(Interact));
            if (!Original.IsSet()) return EResult::Unavailable;
            if (Original->Key == Candidate) return EResult::Unchanged;
            const auto Target = Path(Candidate);
            if (Target.empty()) return EResult::Fixed;

            // Desktop tab/back and handset keys read by direct BindKey/InputKey entries. The first
            // native scope permits letters only, so phone digits and the always-fixed buttons
            // never reach this legacy Interact mapping.
            if (Candidate == EKeys::Q || Candidate == EKeys::S || Candidate == EKeys::T ||
                Settings->ConsoleKeys.Contains(Candidate))
                return EResult::Fixed;

            Control::Profile Rules(PLATFORM_MAC != 0);
            switch (Rules.Check(Control::BoardAction::Use, Target).result)
            {
                case Control::Decision::Taken: return EResult::Taken;
                case Control::Decision::Reserved:
                case Control::Decision::Locked: return EResult::Fixed;
                default: break;
            }
            if (IsOtherConfiguredInput(*Input, *Settings, Candidate)) return EResult::Taken;
            if (Player.IsInputKeyDown(Original->Key) || Player.IsInputKeyDown(Candidate)) return EResult::Busy;

            // Keep the existing Interact IE_Pressed/IE_Released delegate pair. Only its local key
            // mapping changes after the selection's release, with rollback if an engine mapping
            // also owns the action and would leave both keys live.
            FInputActionKeyMapping Replacement = Original.GetValue();
            Replacement.Key = Candidate;
            Input->RemoveActionMapping(Original.GetValue());
            Input->AddActionMapping(Replacement);
            const auto Installed = DesktopMapping(Input->GetKeysForAction(Interact));
            if (!Installed.IsSet() || Installed->Key != Candidate)
            {
                Input->RemoveActionMapping(Replacement);
                Input->AddActionMapping(Original.GetValue());
                return EResult::Unavailable;
            }
            return EResult::Applied;
        }
    }

    FKey Current(const APlayerController& Player)
    {
        const auto* Input = Player.PlayerInput.Get();
        if (!Input) return {};
        const auto Mapping = DesktopMapping(Input->GetKeysForAction(Interact));
        return Mapping ? Mapping->Key : FKey();
    }

    FKey ProjectDefault()
    {
        const auto Mapping = DesktopMapping(GetDefault<UInputSettings>()->GetActionMappings());
        return Mapping ? Mapping->Key : FKey();
    }

    EResult Change(APlayerController& Player, FKey Candidate)
    {
        const auto* Mode = Player.GetWorld() ? Player.GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        if (!Mode || !Mode->IsCampaignPaused()) return EResult::Unavailable;

        const EResult Result = Apply(Player, Candidate);
        if (GConfig && Result == EResult::Applied)
        {
            if (Candidate == ProjectDefault()) GConfig->RemoveKey(Section, Preference, GGameUserSettingsIni);
            else GConfig->SetString(Section, Preference, *Letter(Candidate), GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }
        return Result;
    }

    void Restore(APlayerController& Player)
    {
        FString Value;
        if (GConfig && GConfig->GetString(Section, Preference, Value, GGameUserSettingsIni))
            Apply(Player, FKey(FName(*Value)));
    }
}
