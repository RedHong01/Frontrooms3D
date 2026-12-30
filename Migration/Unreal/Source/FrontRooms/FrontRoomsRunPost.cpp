#include "FrontRoomsRunPost.h"

namespace FrontRoomsRunPost
{
    FVolumes Attach(AActor& Owner, USceneComponent& Parent, const FTransform& RoomPose,
        float Length, float EntranceHalfWidth)
    {
        // BuildPost in FrontRoomsRunRig uses the fixed full corridor length.
        // The boxes are centred on the corridor and each of its openings.
        constexpr double HalfHeight = 145., WallHalf = 8., HalfMouthDepth = 19., GoalHalfWidth = 50.;
        constexpr double MouthInset = HalfMouthDepth - WallHalf;
        FVolumes Volumes;
        const auto MakeVolume = [&](const TCHAR* Name, FVector Centre, FVector Extent, float Blend)
        {
            Volumes.Add(UFrontRoomsGradeVolume::Attach(Owner, Parent, Name, FrontRoomsGrade::EZone::Run,
                FTransform(RoomPose.GetRotation(), RoomPose.TransformPosition(Centre)), Extent, Blend, 2.f));
        };

        const double HalfLength = Length * .5;
        MakeVolume(TEXT("RunBPostBody"), {HalfLength, 0., HalfHeight}, {HalfLength, 150., HalfHeight}, 30.f);
        MakeVolume(TEXT("RunBPostEntrance"), {MouthInset, 0., HalfHeight},
            {HalfMouthDepth, EntranceHalfWidth, HalfHeight}, 100.f);
        MakeVolume(TEXT("RunBPostGoal"), {Length - MouthInset, 0., HalfHeight},
            {HalfMouthDepth, GoalHalfWidth, HalfHeight}, 100.f);
        return Volumes;
    }

    void Remove(FVolumes& Volumes)
    {
        for (auto& Entry : Volumes) UFrontRoomsGradeVolume::Remove(Entry.Get());
        Volumes.Reset();
    }
}
