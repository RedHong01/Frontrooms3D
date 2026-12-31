#pragma once

#include "FrontRoomsGrade.h"

namespace FrontRoomsPoolRoute { struct FPlan; }

/**
 * The looks of the display pools. Every pool room has a box with the look of its zone, which the camera blends into over 2.5 m.
 * Outside the boxes, and with FrontRooms.Pool.RoomLooks 0 (the Q key of the source's scene), a pool shows its own grade.
 */
namespace FrontRoomsPoolLook
{
    bool RoomLooksOn();

    /** A room's footprint, floor and ceiling in metres, X east and Z north as in the source. */
    struct FRoom
    {
        double X0, Z0, X1, Z1, Floor, Ceiling;
    };

    /** The look of one room of a display pool. */
    UFrontRoomsGradeVolume* Hang(AActor& Owner, USceneComponent& Parent, FrontRoomsGrade::EZone Zone, const FRoom& Room);

    /** The looks of a whole pool route, in place of the ones the owner had. */
    void HangRoute(AActor& Owner, USceneComponent& Parent, const FrontRoomsPoolRoute::FPlan& Plan);

    /** The own grade of the cell someone stands in. */
    FrontRoomsGrade::EZone OwnLook(const FrontRoomsPoolRoute::FPlan& Plan, const FVector& Feet);
}
