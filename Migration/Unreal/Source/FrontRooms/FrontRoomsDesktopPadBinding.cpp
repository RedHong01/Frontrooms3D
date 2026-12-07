#include "FrontRoomsDesktopPadBinding.h"

#include "FrontRoomsCampaign.h"
#include "FrontRoomsTouchDisplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/ConfigCacheIni.h"

namespace FrontRoomsDesktopPadBinding
{
    namespace
    {
        constexpr TCHAR Section[] = TEXT("FrontRooms.Controls");
        constexpr TCHAR Preference[] = TEXT("PadUseBackSwapped");
        const FName UseName(TEXT("FrontRoomsPadInteract"));
        const FName BackName(TEXT("FrontRoomsPadCloseUpBack"));

        struct FPair
        {
            FInputActionKeyMapping Use;
            FInputActionKeyMapping Back;

            bool IsSwapped() const { return Use.Key == EKeys::Gamepad_FaceButton_Right; }
        };

        bool IsFaceKey(FKey Key)
        {
            return Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right;
        }

        TOptional<FPair> Mappings(const APlayerController* Player)
        {
            const UPlayerInput* Input = Player ? Player->PlayerInput.Get() : nullptr;
            if (!Input) return {};
            const auto& Uses = Input->GetKeysForAction(UseName);
            const auto& Backs = Input->GetKeysForAction(BackName);
            if (Uses.Num() != 1 || Backs.Num() != 1) return {};
            const auto IsValid = [](const FInputActionKeyMapping& Mapping)
            {
                return IsFaceKey(Mapping.Key) && !Mapping.bShift && !Mapping.bCtrl && !Mapping.bAlt && !Mapping.bCmd;
            };
            if (!IsValid(Uses[0]) || !IsValid(Backs[0]) || Uses[0].Key == Backs[0].Key) return {};
            return FPair{Uses[0], Backs[0]};
        }

        bool Apply(APlayerController& Player, bool bSwapped)
        {
            const auto Before = Mappings(&Player);
            if (!Before || !Player.IsLocalController() || FrontRoomsTouchDisplay::WantsTouchControls()) return false;
            if (Before->IsSwapped() == bSwapped) return true;
            if (Player.IsInputKeyDown(Before->Use.Key) || Player.IsInputKeyDown(Before->Back.Key)) return false;

            UPlayerInput& Input = *Player.PlayerInput;
            FPair After = Before.GetValue();
            Swap(After.Use.Key, After.Back.Key);
            Input.RemoveActionMapping(Before->Use);
            Input.RemoveActionMapping(Before->Back);
            Input.AddActionMapping(After.Use);
            Input.AddActionMapping(After.Back);
            const auto Actual = Mappings(&Player);
            if (Actual && Actual->IsSwapped() == bSwapped) return true;

            Input.RemoveActionMapping(After.Use);
            Input.RemoveActionMapping(After.Back);
            Input.AddActionMapping(Before->Use);
            Input.AddActionMapping(Before->Back);
            return false;
        }
    }

    FKey Default(EAction Action)
    {
        return Action == EAction::Use ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
    }

    FKey Key(const APlayerController* Player, EAction Action)
    {
        if (const auto Pair = Mappings(Player))
            return Action == EAction::Use ? Pair->Use.Key : Pair->Back.Key;
        return Default(Action);
    }

    bool CanSwap(const APlayerController& Player)
    {
        return Player.IsLocalController() && Mappings(&Player).IsSet();
    }

    bool SetSwapped(APlayerController& Player, bool bSwapped)
    {
        const auto* Mode = Player.GetWorld() ? Player.GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        if (!Mode || !Mode->IsCampaignPaused() || !Apply(Player, bSwapped)) return false;
        if (GConfig)
        {
            if (bSwapped) GConfig->SetBool(Section, Preference, true, GGameUserSettingsIni);
            else GConfig->RemoveKey(Section, Preference, GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }
        return true;
    }

    void Restore(APlayerController& Player)
    {
        bool bSwapped = false;
        if (GConfig && GConfig->GetBool(Section, Preference, bSwapped, GGameUserSettingsIni) && bSwapped)
            Apply(Player, true);
    }
}
