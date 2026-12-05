#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
namespace FrontRoomsPoolRoute { struct FRoom; }
namespace UE::Geometry { class FDynamicMesh3; }

namespace FrontRoomsPoolRouteStandIns
{
    enum class EFinish : uint8
    {
        Gray, Dark, Sign, Locker, Chair, Teal, Rose, CourtRed, Wood, Towel, Board, Paint, Tube, Grout,
        GlassBlock, Window, SoffitLens, Steel, Tile, LobbyCeiling, Count
    };

    UMaterialInterface* Load(EFinish Finish);

    // All output uses route-actor local centimetres. FloorAt uses absolute Unity plan metres.
    void AppendRoom(const FrontRoomsPoolRoute::FRoom& Room, TFunctionRef<float(float X, float Z)> FloorAt,
                    UE::Geometry::FDynamicMesh3& Opaque, UE::Geometry::FDynamicMesh3& Emissive,
                    TArray<FBox>& Collision, TFunctionRef<int32(EFinish)> MaterialSlot);

#if WITH_EDITOR
    bool Generate();
#endif
}
