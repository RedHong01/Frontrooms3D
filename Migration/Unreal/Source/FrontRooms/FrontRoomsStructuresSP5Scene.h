#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsSP5Dry.hpp"
#include "FrontRoomsStructuresSP5Lamps.h"

class UBoxComponent;
class USceneComponent;
class UWorld;

namespace FrontRoomsStructuresSP5
{
    namespace Source = frontrooms::migration::sp5_dry;
    inline constexpr auto MapPackage = TEXT("/Game/FrontRooms/UnityMapped/Structures_SP5_Run");
    inline constexpr auto MaterialFolder = TEXT("/Game/FrontRooms/UnityImported/Structures/SP5/");
    inline constexpr float PlayerHeight = 175.f;
    inline constexpr float RelayHeight = 205.f;
    inline constexpr float SpawnLift = 2.f;

    FVector ToWorld(Source::Vec3 Metres);
    Source::Vec3 ToLocal(const FVector& Position);
    FRotator View(const Source::Stop& Stop);

    enum class EClosetVariant : uint8 { New, Today };

    class FScene
    {
    public:
        bool Build(UWorld& World, bool bAuthoredLights = false, int32 FirstShadowOrdinal = 40,
            EClosetVariant Closet = EClosetVariant::New, bool bTodayDry = false);
        void Reset();
        Source::State Leave() { State.Leave(); return State; }
        void Restore(const Source::State& Previous);
        bool Use(const AActor& Pawn, const FVector& Eye, const FVector& Forward);
        Source::GoalPrompt Describe(const AActor& Pawn, const FVector& Eye, const FVector& Forward) const;
        void Tick(float LongitudinalMetres,float DeltaSeconds,const FVector& Eye,bool bGameModes=true);
        void TogglePower() { if (IsBuilt()) State.TogglePower(); }
        bool IsBuilt() const { return Owner.IsValid(); }
        const Source::State& GetState() const { return State; }
        const UBoxComponent* GetGoalCollision() const;
        const AActor* GetSceneActor() const { return Owner.Get(); }
        const FLamps& GetLamps() const { return Lamps; }
        int32 MountedKits() const { return KitCount; }
        int32 StaticCollisionCount() const { return CollisionCount; }

    private:
        bool HitsGoal(const AActor& Pawn, const FVector& Eye, const FVector& Forward) const;

        TWeakObjectPtr<AActor> Owner;
        TWeakObjectPtr<USceneComponent> Hinge;
        TWeakObjectPtr<UBoxComponent> GoalCollision;
        Source::State State;
        FLamps Lamps;
        int32 KitCount = 0;
        int32 CollisionCount = 0;
    };
}
