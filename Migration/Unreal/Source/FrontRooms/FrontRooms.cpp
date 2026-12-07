#include "FrontRooms.h"
#include "Modules/ModuleManager.h"

#if PLATFORM_WINDOWS
#include "FrontRoomsDesktopGraphics.h"
#include "Misc/CoreDelegates.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

class FFrontRoomsGameModule final : public FDefaultGameModuleImpl
{
    FDelegateHandle GraphicsStartup;
    FDelegateHandle FrameTiming;
#if WITH_EDITOR
    FDelegateHandle SceneHDRPIEStart;
    FDelegateHandle SceneHDRPIEEnd;
#endif

public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
        if (!IsRunningCommandlet())
        {
            GraphicsStartup = FCoreDelegates::OnFEngineLoopInitComplete.AddStatic(&FrontRoomsDesktopGraphics::ApplySavedSettings);
            FrameTiming = FCoreDelegates::OnBeginFrame.AddStatic(&FrontRoomsDesktopGraphics::SampleFrameTiming);
#if WITH_EDITOR
            if (GIsEditor)
            {
                SceneHDRPIEStart = FEditorDelegates::PostPIEStarted.AddStatic(&FrontRoomsDesktopGraphics::BeginSceneHDRPIE);
                SceneHDRPIEEnd = FEditorDelegates::EndPIE.AddStatic(&FrontRoomsDesktopGraphics::EndSceneHDRPIE);
            }
#endif
        }
    }

    virtual void ShutdownModule() override
    {
        FCoreDelegates::OnFEngineLoopInitComplete.Remove(GraphicsStartup);
        FCoreDelegates::OnBeginFrame.Remove(FrameTiming);
#if WITH_EDITOR
        FEditorDelegates::PostPIEStarted.Remove(SceneHDRPIEStart);
        FEditorDelegates::EndPIE.Remove(SceneHDRPIEEnd);
        FrontRoomsDesktopGraphics::EndSceneHDRPIE(false);
#endif
        FDefaultGameModuleImpl::ShutdownModule();
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FFrontRoomsGameModule, FrontRooms, "FrontRooms");
#else
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FrontRooms, "FrontRooms");
#endif
