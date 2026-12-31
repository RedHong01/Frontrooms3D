#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsRunArt.h"
#include "FrontRoomsRunGoalLight.h"
#include "FrontRoomsRunPost.h"

struct FFrontRoomsProceduralRun
{
    FFrontRoomsProceduralRun(int32 InSeed, bool bInByFloor)
        : Seed(InSeed), bByFloor(bInByFloor), Deck(InSeed, bInByFloor) {}

    struct FFloor
    {
        FFloor(int32 InNumber, frontrooms::migration::MapGenerator&& InGenerator,
            frontrooms::migration::run_rooms::PlainDeck& Deck,
            frontrooms::migration::run_rooms::PlainSiteRules Rules,
            frontrooms::migration::run_rooms::PlainFloor::DeviceTouches Touches)
            : Number(InNumber), Generator(MoveTemp(InGenerator)),
              Budget(MakeShared<frontrooms::migration::TriggerDeviceBudget>(Generator.Seed())),
              Planner(Generator, *Budget, Deck, InNumber, MoveTemp(Rules), MoveTemp(Touches)) {}

        ~FFloor() { FrontRoomsRunPost::Remove(Grade); }

        int32 Number;
        frontrooms::migration::MapGenerator Generator;
        TSharedPtr<frontrooms::migration::TriggerDeviceBudget> Budget;
        frontrooms::migration::run_rooms::PlainFloor Planner;
        frontrooms::migration::MapGenerator::BorderOverrides Borders;
        frontrooms::migration::run_rooms::PlainAlarm Alarm;
        frontrooms::migration::run_rooms::PlainAlarmRig AlarmRig;
        FrontRoomsRunArt::FRoom Art;
        FrontRoomsRunGoalLight::FSpot GoalLight;
        FrontRoomsRunPost::FVolumes Grade;
        std::optional<frontrooms::migration::run_rooms::AlarmPoint> Player;
        bool bWayBegun = false;

        void RefreshBorders();
    };

    int32 Seed;
    bool bByFloor;
    bool bFirstSend = false;
    frontrooms::migration::run_rooms::PlainDeck Deck;
    TUniquePtr<FFloor> Floor;
};
