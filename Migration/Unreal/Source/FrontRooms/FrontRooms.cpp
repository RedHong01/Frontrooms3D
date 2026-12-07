#include "FrontRooms.h"
#include "Modules/ModuleManager.h"

#if PLATFORM_WINDOWS
#include "FrontRoomsDesktopGraphics.h"
#include "Misc/CoreDelegates.h"

class FFrontRoomsGameModule final : public FDefaultGameModuleImpl
{
    FDelegateHandle GraphicsStartup;
    FDelegateHandle FrameTiming;

public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        if (!IsRunningCommandlet())
        {
            GraphicsStartup = FCoreDelegates::OnFEngineLoopInitComplete.AddStatic(&FrontRoomsDesktopGraphics::ApplySavedSettings);
            FrameTiming = FCoreDelegates::OnBeginFrame.AddStatic(&FrontRoomsDesktopGraphics::SampleFrameTiming);
        }
    }

    virtual void ShutdownModule() override
    {
        FCoreDelegates::OnFEngineLoopInitComplete.Remove(GraphicsStartup);
        FCoreDelegates::OnBeginFrame.Remove(FrameTiming);
        FDefaultGameModuleImpl::ShutdownModule();
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FFrontRoomsGameModule, FrontRooms, "FrontRooms");
#else
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FrontRooms, "FrontRooms");
#endif
