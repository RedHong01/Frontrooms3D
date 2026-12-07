#include "FrontRoomsTouchDisplay.h"
#include "../../../../UnrealCore/FrontRoomsTouchGameplay.hpp"

#include "CoreGlobals.h"
#include "HAL/CriticalSection.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeLock.h"
#import "IOS/IOSAppDelegate.h"
#import "IOS/IOSView.h"
#import <CoreMotion/CoreMotion.h>
#import <UIKit/UIKit.h>
#import <dispatch/dispatch.h>

#include <atomic>

namespace FrontRoomsTouchDisplay::IOS
{
    namespace
    {
        FCriticalSection MetricsLock;
        FMetrics LastMetrics;
        std::atomic<bool> ReadQueued{false};

        CMMotionManager* GyroManager()
        {
            static CMMotionManager* Manager = [[CMMotionManager alloc] init];
            return Manager;
        }

        int32 InterfaceOrientation(UIWindowScene* Scene)
        {
            if (!Scene) return 0;
#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 260000
            if (@available(iOS 26.0, *))
                return static_cast<int32>(Scene.effectiveGeometry.interfaceOrientation);
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            return static_cast<int32>(Scene.interfaceOrientation);
#pragma clang diagnostic pop
        }

#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 260000
        FVector4f ReadCornerRadii(UIView* View) API_AVAILABLE(ios(26.0))
        {
            if (!View.window) return FVector4f(0, 0, 0, 0);
            static UIView* Probe;
            if (!Probe || Probe.superview != View)
            {
                [Probe removeFromSuperview];
#if !__has_feature(objc_arc)
                [Probe release];
#endif
                Probe = [[UIView alloc] initWithFrame:View.bounds];
                Probe.userInteractionEnabled = NO;
                Probe.alpha = 0.0;
                Probe.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
                Probe.cornerConfiguration =
                    [UICornerConfiguration configurationWithRadius:[UICornerRadius containerConcentricRadius]];
                [View addSubview:Probe];
            }
            Probe.frame = View.bounds;
            return FVector4f(
                static_cast<float>([Probe effectiveRadiusForCorner:UIRectCornerBottomLeft]),
                static_cast<float>([Probe effectiveRadiusForCorner:UIRectCornerBottomRight]),
                static_cast<float>([Probe effectiveRadiusForCorner:UIRectCornerTopLeft]),
                static_cast<float>([Probe effectiveRadiusForCorner:UIRectCornerTopRight]));
        }
#endif

#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 270100
        void ReadRegions(UIView* View, UIViewReservedRegionKind* Kind, FNativeRegions& Out) API_AVAILABLE(ios(27.1))
        {
            const CGRect Bounds = View.bounds;
            for (UIViewReservedRegion* Region in [View reservedRegionsOfKind:Kind options:UIViewReservedRegionQueryOptionsNone])
            {
                if (Out.Num() >= MaxRegions) break;
                if (!Region.isActive || CGRectIsNull(Region.frame) || CGRectIsEmpty(Region.frame)) continue;
                const CGRect Frame = Region.frame;
                // UIKit already includes interactive margins. Convert once to bottom-left view points.
                Out.Emplace(
                    static_cast<float>(CGRectGetMinX(Frame) - CGRectGetMinX(Bounds)),
                    static_cast<float>(CGRectGetMaxY(Bounds) - CGRectGetMaxY(Frame)),
                    static_cast<float>(CGRectGetMaxX(Frame) - CGRectGetMinX(Bounds)),
                    static_cast<float>(CGRectGetMaxY(Bounds) - CGRectGetMinY(Frame)));
            }
        }
#endif

        void Capture()
        {
            FMetrics Metrics;
            UIView* View = [IOSAppDelegate GetDelegate].IOSView;
            Metrics.PreferredBodyPointSize = static_cast<float>([UIFont preferredFontForTextStyle:UIFontTextStyleBody].pointSize);
            Metrics.bReduceMotion = UIAccessibilityIsReduceMotionEnabled();
            Metrics.bTablet = [UIDevice currentDevice].userInterfaceIdiom == UIUserInterfaceIdiomPad;
            if (View)
            {
                const CGRect Bounds = View.bounds;
                Metrics.Points = FVector2D(Bounds.size.width, Bounds.size.height);
                const CGFloat Scale = View.traitCollection.displayScale;
                const CGFloat WindowScale = View.window.traitCollection.displayScale;
                Metrics.DisplayScale = static_cast<float>(Scale > 0.0 ? Scale : WindowScale);
                Metrics.bInsetsValid = View.window != nil && Metrics.Points.GetMin() > 0.;
                if (Metrics.bInsetsValid)
                {
                    const UIEdgeInsets Safe = View.safeAreaInsets;
                    Metrics.Insets = FMargin(static_cast<float>(Safe.left), static_cast<float>(Safe.top),
                        static_cast<float>(Safe.right), static_cast<float>(Safe.bottom));
                    Metrics.Orientation = InterfaceOrientation(View.window.windowScene);
#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 260000
                    if (@available(iOS 26.0, *)) Metrics.Corners = ReadCornerRadii(View);
#endif
#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 270100
                    if (@available(iOS 27.1, *))
                    {
                        ReadRegions(View, [UIViewReservedRegionKind occlusionRegionKind], Metrics.Occlusions);
                        ReadRegions(View, [UIViewReservedRegionKind divisionRegionKind], Metrics.Divisions);
                    }
#endif
                }
            }

            {
                FScopeLock Lock(&MetricsLock);
                LastMetrics = MoveTemp(Metrics);
            }
            ReadQueued.store(false, std::memory_order_release);
        }
    }

    bool HasGyroscope()
    {
        return GyroManager().gyroAvailable;
    }

    TOptional<FVector2D> ReadGyroscope(bool bTracking)
    {
        CMMotionManager* Manager = GyroManager();
        if (!Manager.gyroAvailable) return {};
        if (!bTracking)
        {
            if (Manager.gyroActive) [Manager stopGyroUpdates];
            return {};
        }

        static double StartedAt = 0.0;
        const double Now = NSProcessInfo.processInfo.systemUptime;
        if (!Manager.gyroActive)
        {
            StartedAt = Now;
            Manager.gyroUpdateInterval = 1.0 / 50.0;
            [Manager startGyroUpdates];
            return {};
        }
        CMGyroData* Sample = Manager.gyroData;
        if (!Sample || Sample.timestamp < StartedAt || Now - Sample.timestamp > .25) return {};

        using namespace frontrooms::migration::touchGameplay;
        ScreenRotation Rotation = ScreenRotation::Natural;
        switch (static_cast<UIInterfaceOrientation>(ReadMetrics().Orientation))
        {
            // UIKit names the interface orientation, opposite to the device orientation used by Unity.
            case UIInterfaceOrientationLandscapeRight: Rotation = ScreenRotation::CounterClockwise; break;
            case UIInterfaceOrientationLandscapeLeft: Rotation = ScreenRotation::Clockwise; break;
            case UIInterfaceOrientationPortraitUpsideDown: Rotation = ScreenRotation::UpsideDown; break;
            case UIInterfaceOrientationPortrait: break;
            default: return {};
        }
        const auto Rate = ScreenAngularVelocity(
            {static_cast<float>(Sample.rotationRate.x), static_cast<float>(Sample.rotationRate.y)}, Rotation);
        return FVector2D(Rate.x, Rate.y);
    }

    FMetrics ReadMetrics()
    {
        // One coherent sample per game frame. UIKit stays on its main queue; Unreal never waits on it.
        if (IsInGameThread())
        {
            static uint64 RequestedFrame = MAX_uint64;
            if (RequestedFrame != GFrameCounter)
            {
                RequestedFrame = GFrameCounter;
                if (!ReadQueued.exchange(true, std::memory_order_acq_rel))
                {
                    if ([NSThread isMainThread]) Capture();
                    else dispatch_async(dispatch_get_main_queue(), ^{ Capture(); });
                }
            }
        }
        FScopeLock Lock(&MetricsLock);
        return LastMetrics;
    }
}

extern "C" void FrontRoomsIOSDeferRightEdge(bool bDefer)
{
    static bool Deferred = false;
    if (Deferred == bDefer) return;
    Deferred = bDefer;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (!GConfig) return;
        constexpr int32 RightEdge = 1 << 3;
        GConfig->SetInt(TEXT("/Script/IOSRuntimeSettings.IOSRuntimeSettings"),
            TEXT("ScreenEdgesDeferredGestures"), bDefer ? RightEdge : 0, GEngineIni);
        [[IOSAppDelegate GetDelegate].IOSController setNeedsUpdateOfScreenEdgesDeferringSystemGestures];
    });
}
