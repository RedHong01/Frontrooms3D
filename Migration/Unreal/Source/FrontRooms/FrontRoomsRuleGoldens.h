#pragma once

#include "CoreMinimal.h"
#include <string>
#include <vector>

/**
 * Compares the rules, played on the game's own data, with what Unity's editor exported at the same seeds
 * (Assets/Editor/UnrealMigration/FrontRoomsUnrealRuleGoldens.cs): one line of text for each record.
 */
namespace FrontRoomsRuleGoldens
{
    struct FFile
    {
        FString Name;
        FString Error;
        TArray<FString> First;
        int32 Records = 0;
        int32 Different = 0;

        bool Passed() const { return Error.IsEmpty() && Records > 0 && Different == 0; }
    };

    /** The exports of the Unity revision the port follows, kept beside the portable rules. */
    FString DefaultFolder();
    /** The records of one exported file against this port's, in order. */
    FFile CompareFile(const FString& Folder, const TCHAR* Name, const std::vector<std::string>& Lines);
    TArray<FFile> CompareMaps(const FString& Folder);
    TArray<FFile> CompareFloors(const FString& Folder);
    /** The Relay's pace: its director, the learning window and the guarantee, over whole runs. */
    TArray<FFile> ComparePace(const FString& Folder);
    /** The Relay's ways: a sweep's waypoints, how far its way is from a cell, what it keeps off round a Run! room, and where its first visit stands. */
    TArray<FFile> CompareWays(const FString& Folder);
    /** Floor 1's first room: its one door, the scene behind its glass, and the desk with the phone and the terminal. */
    TArray<FFile> CompareFirstRoom(const FString& Folder);

    /**
     * What a packaged game can check, having no golden files beside it: two hundred chunks and three whole runs against the
     * digest of Unity's records. The console command FrontRooms.Rules.SelfCheck writes the answer to the log.
     */
    bool SelfCheck(FString& Report);
}
