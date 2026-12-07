#include "FrontRoomsTitleWordmarkOverlay.h"

#include "HAL/FileManager.h"
#include "Layout/Geometry.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"

namespace TitleMotion = frontrooms::migration::title_wordmark;

namespace FrontRoomsTitleOverlay
{
    void FWordmark::Load()
    {
        Relay = {};
        const FString Root = FPaths::ConvertRelativePathToFull(
            FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Brand"));
        const auto LoadVector = [&](const TCHAR* File)
        {
            const FString Path = Root / File;
            if (!IFileManager::Get().FileExists(*Path))
                return TUniquePtr<FSlateVectorImageBrush>{};

            return MakeUnique<FSlateVectorImageBrush>(
                Path, FVector2D(TitleMotion::Width, TitleMotion::Height));
        };

        Solid = LoadVector(TEXT("FrontRoomsLogo_Left.svg"));
        Near = LoadVector(TEXT("FrontRoomsLogo_S1.svg"));
        Far = LoadVector(TEXT("FrontRoomsLogo_S2.svg"));
    }

    int32 FWordmark::Paint(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer,
        float LogoOpacity, float CurtainOpacity, double LocalUnitsPerHandheldPoint) const
    {
        if (!IsReady() || LogoOpacity <= 0.f) return Layer;
        const auto View = Geometry.GetLocalSize();
        const auto Layout = LocalUnitsPerHandheldPoint > 0. ?
            TitleMotion::Handheld(View.X, View.Y, LocalUnitsPerHandheldPoint) :
            TitleMotion::Desktop(View.X, View.Y);
        if (Layout.scale <= 0.) return Layer;

        const FLinearColor Yellow = FLinearColor::FromSRGBColor(FColor(244, 223, 59));
        const FLinearColor Tint = FMath::Lerp(FLinearColor::White, Yellow, FMath::Clamp(CurtainOpacity, 0.f, 1.f));
        const FVector2D Start(Layout.left, Layout.top);
        const FVector2D Size(TitleMotion::Width * Layout.scale, TitleMotion::Height * Layout.scale);
        const auto Draw = [&](const FSlateVectorImageBrush& Brush, FVector2D Offset, float Opacity)
        {
            if (Opacity <= 0.f) return;
            FSlateDrawElement::MakeBox(Out, Layer++,
                Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start + Offset * Layout.scale)),
                &Brush, ESlateDrawEffect::None, Tint.CopyWithNewOpacity(Opacity));
        };

        // Unity positions its cropped VectorImages by their painted bounds.
        // Slate keeps the original full SVG viewBox, so move it by the difference.
        const auto Pose = Relay.Read(LogoOpacity);
        Draw(*Far, {Pose.farLeft - 879.734, 17.8 - 17.7891}, Pose.farOpacity);
        Draw(*Near, {Pose.nearLeft - 841.734, 17.8 - 17.7891}, Pose.nearOpacity);
        Draw(*Solid, {8. - 7.91016, 17.6 - 17.5938}, FMath::Clamp(LogoOpacity, 0.f, 1.f));
        return Layer;
    }
}
