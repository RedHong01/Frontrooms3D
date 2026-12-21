// Build-host probe: can this Mac's GPU make and run an MTLFXTemporalScaler with the formats URP hands the plugin?
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>
#include <cstdio>
static id<MTLTexture> Tex(id<MTLDevice> d, MTLPixelFormat f, NSUInteger w, NSUInteger h, MTLTextureUsage u) {
    MTLTextureDescriptor* t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:NO];
    t.usage = u; t.storageMode = MTLStorageModePrivate; return [d newTextureWithDescriptor:t];
}
static int Try(id<MTLDevice> dev, id<MTLCommandQueue> q, const char* label, MTLPixelFormat c, MTLPixelFormat dp, MTLPixelFormat mv, NSUInteger iw, NSUInteger ih, NSUInteger ow, NSUInteger oh) API_AVAILABLE(macos(13.0)) {
    MTLFXTemporalScalerDescriptor* d = [MTLFXTemporalScalerDescriptor new];
    d.colorTextureFormat = c; d.depthTextureFormat = dp; d.motionTextureFormat = mv; d.outputTextureFormat = c;
    d.inputWidth = iw; d.inputHeight = ih; d.outputWidth = ow; d.outputHeight = oh; d.autoExposureEnabled = YES;
    d.inputContentPropertiesEnabled = YES; d.inputContentMinScale = 1.0f; d.inputContentMaxScale = (float)ow / iw > 1 ? (float)ow / iw : 1;
    id<MTLFXTemporalScaler> s = [d newTemporalScalerWithDevice:dev];
    if (!s) { printf("%-34s REFUSED\n", label); return 1; }
    MTLTextureUsage RW = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite | MTLTextureUsageRenderTarget;
    s.colorTexture = Tex(dev, c, iw, ih, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget);
    s.depthTexture = Tex(dev, dp, iw, ih, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget);
    s.motionTexture = Tex(dev, mv, iw, ih, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget);
    s.outputTexture = Tex(dev, c, ow, oh, RW);
    s.inputContentWidth = iw; s.inputContentHeight = ih; s.depthReversed = YES; s.motionVectorScaleX = -(float)iw; s.motionVectorScaleY = -(float)ih;
    id<MTLCommandBuffer> cb = [q commandBuffer]; [s encodeToCommandBuffer:cb]; [cb commit]; [cb waitUntilCompleted];
    printf("%-34s ok  (output usage needs %lu, GPU status %ld%s)\n", label, (unsigned long)s.outputTextureUsage, (long)cb.status, cb.error ? ", error" : "");
    return cb.error ? 1 : 0;
}
int main() {
    @autoreleasepool {
        id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
        printf("GPU %s\n", dev.name.UTF8String);
        if (@available(macOS 14.0, *)) {
            printf("temporal supported %d, scale range %.2f .. %.2f\n", [MTLFXTemporalScalerDescriptor supportsDevice:dev],
                   [MTLFXTemporalScalerDescriptor supportedInputContentMinScaleForDevice:dev], [MTLFXTemporalScalerDescriptor supportedInputContentMaxScaleForDevice:dev]);
            id<MTLCommandQueue> q = [dev newCommandQueue]; int bad = 0;
            bad += Try(dev, q, "RGBA16F D32S8 RG16F 1707x960->2560", MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float_Stencil8, MTLPixelFormatRG16Float, 1707, 960, 2560, 1440);
            bad += Try(dev, q, "RG11B10F D32S8 RG16F 1280x720->2560", MTLPixelFormatRG11B10Float, MTLPixelFormatDepth32Float_Stencil8, MTLPixelFormatRG16Float, 1280, 720, 2560, 1440);
            bad += Try(dev, q, "RGBA16F D32F RG16F native 2560", MTLPixelFormatRGBA16Float, MTLPixelFormatDepth32Float, MTLPixelFormatRG16Float, 2560, 1440, 2560, 1440);
            bad += Try(dev, q, "BGRA8 sRGB D32S8 RG16F (SDR)", MTLPixelFormatBGRA8Unorm_sRGB, MTLPixelFormatDepth32Float_Stencil8, MTLPixelFormatRG16Float, 1707, 960, 2560, 1440);
            bad += Try(dev, q, "RGBA16F R32F(depth copy) RG16F", MTLPixelFormatRGBA16Float, MTLPixelFormatR32Float, MTLPixelFormatRG16Float, 1707, 960, 2560, 1440);
            printf("%s\n", bad ? "SOME REFUSED" : "ALL OK");
        }
    }
    return 0;
}
