#if PLATFORM_IOS && !PLATFORM_TVOS && !PLATFORM_VISIONOS
#include "IOS/IOSPlatformFramePacer.h"

namespace FrontRoomsHandheldPower::IOS
{
    bool CanPaceProMotion()
    {
        static const bool bSupported = FIOSPlatformRHIFramePacer::GetMaxRefreshRate() >= 120 &&
            FIOSPlatformRHIFramePacer::SupportsFramePace(40) && FIOSPlatformRHIFramePacer::SupportsFramePace(120);
        return bSupported;
    }

    int32 SetFramePace(int32 Requested)
    {
        return FIOSPlatformRHIFramePacer::SupportsFramePace(Requested)
            ? FIOSPlatformRHIFramePacer::SetFramePace(Requested) : 0;
    }
}
#endif