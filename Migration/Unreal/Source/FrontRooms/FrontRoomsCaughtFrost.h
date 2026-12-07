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
    ~FFrontRoomsCaughtFrost();

    TSharedPtr<const FSlateBrush> BrushIfReady() const;
    void Cancel();

private:
    struct FRequest;
    class FCaptureView;

    FFrontRoomsCaughtFrost() = default;

    TStrongObjectPtr<UTextureRenderTarget2D> Target;
    TSharedPtr<FSlateBrush> Brush;
    TSharedPtr<FRequest, ESPMode::ThreadSafe> Request;
    TSharedPtr<FCaptureView, ESPMode::ThreadSafe> CaptureView;
};
