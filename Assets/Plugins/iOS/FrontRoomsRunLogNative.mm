// FrontRooms run log (line telemetry): the few iOS facts Unity does not expose (FrontRoomsRunLog.Upload.cs).
// Called on Unity's main thread. Frameworks: Foundation and AVFoundation, both already linked by Unity's iOS project.

#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdlib.h>
#include <string.h>

// 1 when TestFlight installed the app (its App Store receipt is a sandbox receipt), else 0.
extern "C" int FRRunLogIsTestFlight(void)
{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    NSURL *url = [[NSBundle mainBundle] appStoreReceiptURL];
#pragma clang diagnostic pop
    if (url == nil) return 0;
    return [[url lastPathComponent] isEqualToString:@"sandboxReceipt"] ? 1 : 0;
}

// NSProcessInfoThermalState: 0 nominal, 1 fair, 2 serious, 3 critical.
extern "C" int FRRunLogThermalState(void)
{
    return (int)[[NSProcessInfo processInfo] thermalState];
}

// The current output: 1 the built-in speaker or receiver, 2 wired or USB headphones, 3 Bluetooth, 4 other (AirPlay,
// HDMI, car), 0 unknown.
extern "C" int FRRunLogAudioRoute(void)
{
    AVAudioSessionRouteDescription *route = [[AVAudioSession sharedInstance] currentRoute];
    for (AVAudioSessionPortDescription *port in route.outputs)
    {
        NSString *t = port.portType;
        if ([t isEqualToString:AVAudioSessionPortBuiltInSpeaker] || [t isEqualToString:AVAudioSessionPortBuiltInReceiver]) return 1;
        if ([t isEqualToString:AVAudioSessionPortHeadphones] || [t isEqualToString:AVAudioSessionPortUSBAudio]) return 2;
        if ([t isEqualToString:AVAudioSessionPortBluetoothA2DP] || [t isEqualToString:AVAudioSessionPortBluetoothLE]
            || [t isEqualToString:AVAudioSessionPortBluetoothHFP]) return 3;
        return 4;
    }
    return 0;
}

// The system output volume, 0-1.
extern "C" float FRRunLogOutputVolume(void)
{
    return [[AVAudioSession sharedInstance] outputVolume];
}

// CFBundleVersion (the build number). The caller's marshalling frees the returned copy with free().
extern "C" char *FRRunLogBundleVersion(void)
{
    NSString *v = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleVersion"];
    const char *s = v != nil ? [v UTF8String] : "";
    return strdup(s != NULL ? s : "");
}
