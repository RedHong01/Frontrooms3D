#pragma once

#include "CoreMinimal.h"

class SWidget;
struct FSlateFontInfo;

namespace FrontRoomsStructuresHubSigns
{
    struct FDistrict { const TCHAR* Code; const TCHAR* Title; const TCHAR* Try; };
    const FDistrict& District(int32 Key);
    FString PadLabel(int32 Key,bool bAvailable);
    FString DistrictBody(int32 Key,bool bAvailable);
    const TCHAR* Keys();
    const TCHAR* Exclusions();
    const TCHAR* FontPath(int32 Face);
    FSlateFontInfo Font(int32 Face,float PointSize);
    TSharedRef<SWidget> Placard(const FString& Chip,const FString& Name,const FString& Body,float& HeightCm);
    constexpr float PixelsPerCm=6.f;
}
