#include "FrontRoomsWindowFocus.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

namespace
{
    TAutoConsoleVariable<int32> FollowWindow(TEXT("FrontRooms.Window.PauseWhenAway"), -1,
        TEXT("Pause the run and stop the sound while another program is in front.\n")
        TEXT("-1: yes, except in unattended runs, which nobody can leave\n 0: never\n 1: always"),
        ECVF_Default);
}

bool FrontRoomsWindowFocus::IsAway()
{
    const int32 Follow = FollowWindow.GetValueOnGameThread();
    if (Follow == 0 || (Follow < 0 && FApp::IsUnattended())) return false;
    return FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive();
}
