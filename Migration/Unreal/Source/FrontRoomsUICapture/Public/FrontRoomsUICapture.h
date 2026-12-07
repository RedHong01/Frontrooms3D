#pragma once

class FRDGBuilder;
class FSceneView;
struct FScreenPassRenderTarget;
struct FScreenPassTexture;

namespace FrontRoomsUICapture
{
    enum class ETransfer { ScRGB, PQRec2020 };

    FRONTROOMSUICAPTURE_API void AddHDRToSlatePass(FRDGBuilder& Graph, const FSceneView& View,
        const FScreenPassTexture& Input, const FScreenPassRenderTarget& Output, float PaperWhiteNits, ETransfer Transfer);
}
