#pragma once

#include "FrontRoomsGrade.h"

namespace FrontRoomsRunPost
{
    using FVolumes = TArray<TWeakObjectPtr<UFrontRoomsGradeVolume>, TInlineAllocator<3>>;

    FVolumes Attach(AActor& Owner, USceneComponent& Parent, const FTransform& RoomPose,
        float Length, float EntranceHalfWidth);
    void Remove(FVolumes& Volumes);
}
