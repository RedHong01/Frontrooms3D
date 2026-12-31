#pragma once

#include "Templates/SharedPointer.h"
#include "UObject/StrongObjectPtr.h"

class UGameViewportClient;
class UTextureRenderTarget2D;
class UWorld;
struct FSlateBrush;

// UI-owned, one-view snapshot. The viewport remains the camera's render owner.
class FFrontRoomsCaughtFrost final
{
public:
    static TSharedPtr<FFrontRoomsCaughtFrost> Arm(UGameViewportClient& Client, UWorld& World);
    static TSharedPtr<FFrontRoomsCaughtFrost> ArmSettingsPreview(UGameViewportClient& Client, UWorld& World, FIntPoint Picture);
    // The camera's own picture in every frame until Cancel, which leaves the last one; with mips it may be drawn small.
    static TSharedPtr<FFrontRoomsCaughtFrost> ArmLive(UGameViewportClient& Client, UWorld& World, FIntPoint Picture, bool bMips);
    ~FFrontRoomsCaughtFrost();

    TSharedPtr<const FSlateBrush> BrushIfReady() const;
    UTextureRenderTarget2D* Picture() const { return Target.Get(); }
    int32 FramesTaken() const;
    void Cancel();

private:
    struct FRequest;
    class FCaptureView;

    static TSharedPtr<FFrontRoomsCaughtFrost> ArmCapture(UGameViewportClient& Client, UWorld& World, FIntPoint PreviewSize,
        bool bMips = false);
    FFrontRoomsCaughtFrost() = default;

    TStrongObjectPtr<UTextureRenderTarget2D> Target;
    TSharedPtr<FSlateBrush> Brush;
    TSharedPtr<FRequest, ESPMode::ThreadSafe> Request;
    TSharedPtr<FCaptureView, ESPMode::ThreadSafe> CaptureView;
};
