#pragma once

#include "InputCoreTypes.h"
#include <string_view>

class APlayerController;

namespace FrontRoomsDesktopPadBinding
{
    enum class EAction : uint8 { Use, Sprint, Back, Zoom };
    enum class EFamily : uint8 { Xbox, PlayStation, Nintendo };
    enum class EDecision : uint8 { Available, Unchanged, Taken, SprintLocked, PhoneLocked, Fixed };
    struct FAssessment
    {
        EDecision Decision;
        EAction Owner;
    };

    FKey Key(const APlayerController* Player, EAction Action);
    FKey Default(EAction Action);
    std::string_view SourcePath(const FKey& Key);
    FString Label(const FKey& Key, EFamily Family);
    FAssessment Assess(const APlayerController& Player, EAction Action, const FKey& Candidate);
    bool CanSwap(const APlayerController& Player);
    bool Change(APlayerController& Player, EAction Action, FKey Candidate, bool bApproveSwap = false);
    bool Reset(APlayerController& Player, EAction Action);
    bool AllDefault(const APlayerController& Player);
    bool ResetAll(APlayerController& Player);
    bool SetSwapped(APlayerController& Player, bool bSwapped);
    void Restore(APlayerController& Player);
}
