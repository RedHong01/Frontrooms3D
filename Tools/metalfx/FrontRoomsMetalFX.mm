// FrontRoomsMetalFX: Apple MetalFX temporal upscaling for Unity on macOS, the Mac's SUPER RESOLUTION (settings line,
// Red 2026-12-20: "DLSS只有在windows上才有，mac上则是metal的上采样。" and "Build MetalFX now").
//
// The C# side (Assets/Scripts/FrontRoomsMetalFX.cs) is a custom upscaler of URP 17.6's upscaler framework. Each frame it
// records one plugin event with a Frame (below): the RenderBuffers of URP's colour, depth and motion vectors at the drawn
// size, an output colour at the screen's size, the jitter and the motion-vector scale. On Unity's render thread this file
// resolves the buffers to MTLTextures (IUnityGraphicsMetal), keeps one MTLFXTemporalScaler per camera context (made again
// when a size or a pixel format changes) and encodes it.
//
// Unity's command buffer: Unity's EndCurrentCommandEncoder ends only a render encoder and Unity ends its blit and compute
// encoders lazily, so one may still be open; a command buffer takes one encoder at a time (游戏视觉's glass plugin crashed on
// exactly this, 2026-11-01, NativePlugin/FrontRoomsMetalGlassRT.mm CommitUnityBuffer). So the work goes into a fresh
// buffer: CommitCurrentCommandBuffer submits what Unity encoded so far, in order, and the buffer Unity then makes carries
// MetalFX and the rest of the frame. Unity's textures are hazard-tracked, which Metal honours across the command buffers
// of one queue. If Unity did not hand out a new buffer, nothing is encoded (fail closed) and the frame keeps its input.
//
// macOS 12 loads the dylib (MetalFX is weak-linked); every MetalFX call sits behind @available(macOS 13.0) and the build
// enforces it (-Werror=unguarded-availability-new). Built by build_frontrooms_metalfx.sh (universal arm64 + x86_64).

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "IUnityInterface.h"
#include "IUnityGraphics.h"
#include "IUnityGraphicsMetal.h"

namespace
{
// One frame's work. Must match FrontRoomsMetalFX.Frame* offsets in C# (64-bit only; 72 bytes).
struct Frame
{
    void* color;          // 0  RenderBuffer.GetNativeRenderBufferPtr() of URP's colour at the drawn size
    void* depth;          // 8  ... of the depth that goes with it
    void* motion;         // 16 ... of the motion vectors (RG16F, current minus previous, in UV units)
    void* output;         // 24 ... of the output colour at the screen's size
    int32_t contextId;    // 32 one scaler per camera context
    int32_t contentWidth; // 36 the drawn size this frame (<= the colour texture's size)
    int32_t contentHeight;// 40
    int32_t reset;        // 44 1 = drop the history (a cut, a resize)
    float jitterX;        // 48 pixel offset, see FrontRoomsMetalFX.JitterSign*
    float jitterY;        // 52
    float motionScaleX;   // 56 multiplies the motion texture into pixels pointing at the previous frame
    float motionScaleY;   // 60
    int32_t depthReversed;// 64 1 = reversed Z (Metal)
    int32_t autoExposure; // 68 1 = HDR input, MetalFX measures the exposure itself
};
static_assert(sizeof(Frame) == 72, "Frame layout must match FrontRoomsMetalFX.cs");

enum : int { EventEncode = 1, EventRelease = 2 };
enum : int { StatusLoaded = 1, StatusSupported = 2, StatusEncoded = 4, StatusError = 8 };
enum : int { StatEncodes = 0, StatSkipped = 1, StatScalers = 2, StatFailures = 3, StatCount = 4 };

IUnityInterfaces* s_Unity = nullptr;
IUnityGraphics* s_Graphics = nullptr;
IUnityGraphicsMetalV2* s_Metal = nullptr;

std::atomic<int> g_Status{0};
std::atomic<int64_t> g_Stats[StatCount];
std::mutex g_ErrorLock;
char g_LastError[512] = {0};

void SetError(const char* text)
{
    std::lock_guard<std::mutex> l(g_ErrorLock);
    std::snprintf(g_LastError, sizeof(g_LastError), "%s", text);
    g_Status.fetch_or(StatusError);
    g_Stats[StatFailures].fetch_add(1);
}

struct Context
{
    __strong id scaler = nil;   // id<MTLFXTemporalScaler>, typed only inside @available blocks
    MTLPixelFormat color = MTLPixelFormatInvalid, depth = MTLPixelFormatInvalid, motion = MTLPixelFormatInvalid,
                   output = MTLPixelFormatInvalid;
    NSUInteger inW = 0, inH = 0, outW = 0, outH = 0;
    bool autoExposure = false;
    bool failed = false;        // this shape was refused once: no retry every frame
};
std::mutex g_ContextLock;       // render thread only in practice; the lock keeps a release from the main thread safe
std::unordered_map<int32_t, Context> g_Contexts;

id<MTLDevice> Device()
{
    id<MTLDevice> device = s_Metal ? s_Metal->MetalDevice() : nil;
    return device ? device : MTLCreateSystemDefaultDevice();
}

bool DeviceSupported()
{
    if (@available(macOS 13.0, *))
    {
        id<MTLDevice> device = Device();
        return device && [MTLFXTemporalScalerDescriptor supportsDevice:device];
    }
    return false;
}

void Encode(const Frame* f) API_AVAILABLE(macos(13.0))
{
    if (!s_Metal || !f) { g_Stats[StatSkipped].fetch_add(1); return; }
    id<MTLTexture> color = s_Metal->TextureFromRenderBuffer((UnityRenderBuffer)f->color);
    id<MTLTexture> depth = s_Metal->TextureFromRenderBuffer((UnityRenderBuffer)f->depth);
    id<MTLTexture> motion = s_Metal->TextureFromRenderBuffer((UnityRenderBuffer)f->motion);
    id<MTLTexture> output = s_Metal->TextureFromRenderBuffer((UnityRenderBuffer)f->output);
    if (!color || !depth || !motion || !output)
    {
        char text[160];
        std::snprintf(text, sizeof(text), "a texture is missing: colour %d depth %d motion %d output %d",
                      color != nil, depth != nil, motion != nil, output != nil);
        SetError(text);
        g_Stats[StatSkipped].fetch_add(1);
        return;
    }

    id<MTLFXTemporalScaler> scaler = nil;
    {
        std::lock_guard<std::mutex> l(g_ContextLock);
        Context& c = g_Contexts[f->contextId];
        bool same = c.color == color.pixelFormat && c.depth == depth.pixelFormat && c.motion == motion.pixelFormat
                    && c.output == output.pixelFormat && c.inW == color.width && c.inH == color.height
                    && c.outW == output.width && c.outH == output.height && c.autoExposure == (f->autoExposure != 0);
        if (!same)
        {
            c.scaler = nil;
            c.failed = false;
            c.color = color.pixelFormat; c.depth = depth.pixelFormat; c.motion = motion.pixelFormat; c.output = output.pixelFormat;
            c.inW = color.width; c.inH = color.height; c.outW = output.width; c.outH = output.height;
            c.autoExposure = f->autoExposure != 0;
        }
        if (!c.scaler && !c.failed)
        {
            MTLFXTemporalScalerDescriptor* d = [MTLFXTemporalScalerDescriptor new];
            d.colorTextureFormat = c.color;
            d.depthTextureFormat = c.depth;
            d.motionTextureFormat = c.motion;
            d.outputTextureFormat = c.output;
            d.inputWidth = c.inW;
            d.inputHeight = c.inH;
            d.outputWidth = c.outW;
            d.outputHeight = c.outH;
            d.autoExposureEnabled = c.autoExposure;
            // The drawn size can be smaller than the colour texture (URP allocates at its largest): let MetalFX know the range.
            d.inputContentPropertiesEnabled = YES;
            d.inputContentMinScale = 1.0f;
            d.inputContentMaxScale = (float)c.outW / (float)(c.inW > 0 ? c.inW : 1) > 1.0f
                                         ? (float)c.outW / (float)(c.inW > 0 ? c.inW : 1) : 1.0f;
            c.scaler = [d newTemporalScalerWithDevice:Device()];
            if (!c.scaler)
            {
                c.failed = true;
                char text[256];
                std::snprintf(text, sizeof(text), "MetalFX refused a scaler: colour %lu depth %lu motion %lu output %lu, %lux%lu -> %lux%lu",
                              (unsigned long)c.color, (unsigned long)c.depth, (unsigned long)c.motion, (unsigned long)c.output,
                              (unsigned long)c.inW, (unsigned long)c.inH, (unsigned long)c.outW, (unsigned long)c.outH);
                SetError(text);
            }
            else
            {
                g_Stats[StatScalers].fetch_add(1);
                id<MTLFXTemporalScaler> made = c.scaler;
                MTLTextureUsage need = made.outputTextureUsage;
                if ((output.usage & need) != need)
                {
                    char text[160];
                    std::snprintf(text, sizeof(text), "the output texture lacks usage %lu (has %lu)", (unsigned long)need, (unsigned long)output.usage);
                    SetError(text);
                    c.scaler = nil;
                    c.failed = true;
                }
            }
        }
        scaler = c.scaler;
    }
    if (!scaler) { g_Stats[StatSkipped].fetch_add(1); return; }

    scaler.colorTexture = color;
    scaler.depthTexture = depth;
    scaler.motionTexture = motion;
    scaler.outputTexture = output;
    NSUInteger cw = f->contentWidth > 0 ? (NSUInteger)f->contentWidth : color.width;
    NSUInteger ch = f->contentHeight > 0 ? (NSUInteger)f->contentHeight : color.height;
    scaler.inputContentWidth = cw < color.width ? cw : color.width;
    scaler.inputContentHeight = ch < color.height ? ch : color.height;
    scaler.jitterOffsetX = f->jitterX;
    scaler.jitterOffsetY = f->jitterY;
    scaler.motionVectorScaleX = f->motionScaleX;
    scaler.motionVectorScaleY = f->motionScaleY;
    scaler.reset = f->reset != 0;
    scaler.depthReversed = f->depthReversed != 0;

    id<MTLCommandBuffer> unityCb = s_Metal->CurrentCommandBuffer();
    if (!unityCb) { g_Stats[StatSkipped].fetch_add(1); return; }
    s_Metal->EndCurrentCommandEncoder();
    s_Metal->CommitCurrentCommandBuffer();
    id<MTLCommandBuffer> cb = s_Metal->CurrentCommandBuffer();
    if (!cb || cb == unityCb)
    {
        SetError("Unity kept its command buffer open: frame left as drawn");
        g_Stats[StatSkipped].fetch_add(1);
        return;
    }
    [scaler encodeToCommandBuffer:cb];
    g_Status.fetch_or(StatusEncoded);
    g_Stats[StatEncodes].fetch_add(1);
}

void Release(int32_t contextId)
{
    std::lock_guard<std::mutex> l(g_ContextLock);
    g_Contexts.erase(contextId);
}

void UNITY_INTERFACE_API OnRenderEvent(int eventId, void* data)
{
    if (eventId == EventEncode)
    {
        if (@available(macOS 13.0, *)) Encode(static_cast<const Frame*>(data));
        else g_Stats[StatSkipped].fetch_add(1);
    }
    else if (eventId == EventRelease)
    {
        Release((int32_t)(intptr_t)data);
    }
}

void UNITY_INTERFACE_API OnGraphicsDeviceEvent(UnityGfxDeviceEventType type)
{
    if (type == kUnityGfxDeviceEventShutdown)
    {
        std::lock_guard<std::mutex> l(g_ContextLock);
        g_Contexts.clear();
    }
}
} // namespace

extern "C"
{

UNITY_INTERFACE_EXPORT void UNITY_INTERFACE_API UnityPluginLoad(IUnityInterfaces* interfaces)
{
    s_Unity = interfaces;
    s_Graphics = interfaces ? interfaces->Get<IUnityGraphics>() : nullptr;
    s_Metal = interfaces ? interfaces->Get<IUnityGraphicsMetalV2>() : nullptr;
    g_Status.fetch_or(StatusLoaded);
    if (s_Graphics) s_Graphics->RegisterDeviceEventCallback(OnGraphicsDeviceEvent);
}

UNITY_INTERFACE_EXPORT void UNITY_INTERFACE_API UnityPluginUnload()
{
    if (s_Graphics) s_Graphics->UnregisterDeviceEventCallback(OnGraphicsDeviceEvent);
    {
        std::lock_guard<std::mutex> l(g_ContextLock);
        g_Contexts.clear();
    }
    s_Metal = nullptr;
    s_Graphics = nullptr;
    s_Unity = nullptr;
}

// 1 loaded (Unity handed over its Metal interface), 2 this Mac's GPU runs MetalFX's temporal scaler, 4 a frame was encoded,
// 8 an error was recorded (FRMetalFX_CopyLastError).
UNITY_INTERFACE_EXPORT int UNITY_INTERFACE_API FRMetalFX_Status()
{
    int status = g_Status.load();
    if (s_Metal && DeviceSupported()) status |= StatusSupported;
    return status;
}

// The input-to-output scale range this GPU allows (macOS 14 reports it; 1 to 2 before).
UNITY_INTERFACE_EXPORT void UNITY_INTERFACE_API FRMetalFX_ScaleRange(float* minScale, float* maxScale)
{
    float lo = 1.0f, hi = 2.0f;
    if (@available(macOS 14.0, *))
    {
        id<MTLDevice> device = Device();
        if (device)
        {
            lo = [MTLFXTemporalScalerDescriptor supportedInputContentMinScaleForDevice:device];
            hi = [MTLFXTemporalScalerDescriptor supportedInputContentMaxScaleForDevice:device];
        }
    }
    if (minScale) *minScale = lo;
    if (maxScale) *maxScale = hi;
}

UNITY_INTERFACE_EXPORT UnityRenderingEventAndData UNITY_INTERFACE_API FRMetalFX_GetRenderEventFunc() { return OnRenderEvent; }

UNITY_INTERFACE_EXPORT int64_t UNITY_INTERFACE_API FRMetalFX_Stat(int id)
{
    return id >= 0 && id < StatCount ? g_Stats[id].load() : -1;
}

UNITY_INTERFACE_EXPORT int UNITY_INTERFACE_API FRMetalFX_CopyLastError(char* buffer, int length)
{
    std::lock_guard<std::mutex> l(g_ErrorLock);
    int n = (int)std::strlen(g_LastError);
    if (buffer && length > 0)
    {
        int c = n < length - 1 ? n : length - 1;
        std::memcpy(buffer, g_LastError, (size_t)c);
        buffer[c] = 0;
    }
    return n;
}

} // extern "C"
