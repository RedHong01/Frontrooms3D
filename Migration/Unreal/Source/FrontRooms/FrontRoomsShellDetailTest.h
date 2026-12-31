#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/IConsoleManager.h"

/** Builds the shell with or without FrontRooms.ShellDetail for the length of a test. */
struct FFrontRoomsScopedShellDetail
{
    explicit FFrontRoomsScopedShellDetail(bool bDetail)
        : Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.ShellDetail"))), Before(Variable ? Variable->GetInt() : 0)
    {
        if (Variable) Variable->SetWithCurrentPriority(int32(bDetail));
    }
    ~FFrontRoomsScopedShellDetail() { if (Variable) Variable->SetWithCurrentPriority(Before); }

private:
    IConsoleVariable* Variable;
    int32 Before;
};
#endif
