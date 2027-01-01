#include "FrontRoomsRuleGoldens.h"

#include "Async/ParallelFor.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsStationEnvironment.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "../../../UnrealCore/FrontRoomsFirstRoomGoldens.hpp"
#include "../../../UnrealCore/FrontRoomsFirstVisitGoldens.hpp"
#include "../../../UnrealCore/FrontRoomsPaceGoldens.hpp"
#include "../../../UnrealCore/FrontRoomsRuleGoldens.hpp"
#include "../../../UnrealCore/FrontRoomsSweepGoldens.hpp"

namespace
{
    using namespace frontrooms::migration;
    using FrontRoomsRuleGoldens::FFile;

    bool LoadStations(rule_goldens::Stations& Out, FString& Error)
    {
        FFrontRoomsStationEnvironmentData Start, Lower;
        if (!FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Start, Error) ||
            !FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::LowerPath(), Lower, Error, true))
            return false;
        const auto First = MakeStartGroupTemplate(Start.Catalog.Modules.front());
        std::optional<FloorStationTemplate> Waiting, Desk;
        for (const auto& Module : Lower.Catalog.Modules)
        {
            if (Module.theme == ZoneTheme::Office) Desk = MakeFloorStationTemplate(Module);
            else if (Module.theme == ZoneTheme::Level0) Waiting = MakeFloorStationTemplate(Module);
        }
        if (!First || !Waiting || !Desk)
        {
            Error = TEXT("The game's station data lacks a station the goldens use.");
            return false;
        }
        Out = {*First, *Waiting, *Desk};
        return true;
    }

    FAutoConsoleCommand SelfCheckCommand(TEXT("FrontRooms.Rules.SelfCheck"),
        TEXT("Plays two hundred chunks and three runs by the rules and compares them with Unity's records."),
        FConsoleCommandDelegate::CreateLambda([]
        {
            FString Report;
            if (FrontRoomsRuleGoldens::SelfCheck(Report))
            {
                UE_LOG(LogTemp, Display, TEXT("%s"), *Report);
            }
            else
            {
                UE_LOG(LogTemp, Error, TEXT("%s"), *Report);
            }
        }));
}

FFile FrontRoomsRuleGoldens::CompareFile(const FString& Folder, const TCHAR* Name, const std::vector<std::string>& Lines)
{
    FFile Result{Name};
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *(Folder / Name)))
    {
        Result.Error = FString::Printf(TEXT("Cannot read %s"), *(Folder / Name));
        return Result;
    }
    std::istringstream Golden(TCHAR_TO_UTF8(*Text));
    const auto Comparison = rule_goldens::Compare(TCHAR_TO_UTF8(Name), Golden, Lines);
    Result.Records = Comparison.records;
    Result.Different = Comparison.different;
    for (const auto& Line : Comparison.first) Result.First.Add(UTF8_TO_TCHAR(Line.c_str()));
    return Result;
}

FString FrontRoomsRuleGoldens::DefaultFolder()
{
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../UnrealCore/Goldens/c6fbf18f"));
}

TArray<FFile> FrontRoomsRuleGoldens::CompareMaps(const FString& Folder)
{
    FFile Failed{TEXT("maps.txt")};
    FFrontRoomsModuleCatalog Catalog;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Failed.Error)) return {Failed};
    return {CompareFile(Folder, TEXT("maps.txt"), rule_goldens::Maps(Catalog.Settings(0), Catalog.Modules))};
}

TArray<FFile> FrontRoomsRuleGoldens::CompareFloors(const FString& Folder)
{
    FFile Failed{TEXT("floors.txt")};
    FFrontRoomsModuleCatalog Catalog;
    rule_goldens::Stations Stations;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Failed.Error) ||
        !LoadStations(Stations, Failed.Error)) return {Failed};

    auto Settings = Catalog.Settings(0);
    Settings.doorRooms = true;
    std::vector<rule_goldens::Played> Runs(rule_goldens::PlayedRuns);
    ParallelFor(rule_goldens::PlayedRuns, [&](int32 Number)
    {
        Runs[Number] = rule_goldens::PlayRun(Settings, Catalog.Modules, Stations, Number);
    }, EParallelForFlags::Unbalanced);
    rule_goldens::Played All;
    for (auto& Run : Runs) rule_goldens::Append(All, MoveTemp(Run));
    return {CompareFile(Folder, TEXT("floors.txt"), All.floors), CompareFile(Folder, TEXT("runs.txt"), All.runs)};
}

TArray<FFile> FrontRoomsRuleGoldens::ComparePace(const FString& Folder)
{
    std::vector<std::string> Lines(rule_goldens::PaceRun::Runs);
    ParallelFor(rule_goldens::PaceRun::Runs, [&](int32 Run) { Lines[Run] = rule_goldens::PaceRun(Run).Play(); });
    return {CompareFile(Folder, TEXT("pace.txt"), Lines)};
}

TArray<FFile> FrontRoomsRuleGoldens::CompareWays(const FString& Folder)
{
    FFile Failed{TEXT("sweeps.txt")};
    FFrontRoomsModuleCatalog Catalog;
    rule_goldens::Stations Stations;
    FString Sweeps, Guards, First;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Failed.Error) ||
        !LoadStations(Stations, Failed.Error)) return {Failed};
    // The maps' bounds, the surroundings of each Run! room and the wall a station's TV hangs on are read from Unity's own lines.
    FFileHelper::LoadFileToString(Sweeps, *(Folder / TEXT("sweeps.txt")));
    FFileHelper::LoadFileToString(Guards, *(Folder / TEXT("guards.txt")));
    FFileHelper::LoadFileToString(First, *(Folder / TEXT("first.txt")));
    std::istringstream Maps(TCHAR_TO_UTF8(*Sweeps)), Rooms(TCHAR_TO_UTF8(*Guards)), Walls(TCHAR_TO_UTF8(*First));
    auto Settings = Catalog.Settings(0);
    Settings.doorRooms = true;
    const auto Lines = rule_goldens::PlayWays(Settings, Catalog.Modules, Maps);
    return {CompareFile(Folder, TEXT("sweeps.txt"), Lines.sweeps), CompareFile(Folder, TEXT("ways.txt"), Lines.ways),
        CompareFile(Folder, TEXT("guards.txt"), rule_goldens::PlayGuards(Rooms)),
        CompareFile(Folder, TEXT("first.txt"), rule_goldens::PlayFirstVisits(Settings, Catalog.Modules, Stations, Walls))};
}

TArray<FFile> FrontRoomsRuleGoldens::CompareFirstRoom(const FString& Folder)
{
    FFile Failed{TEXT("first-room.txt")};
    FFrontRoomsModuleCatalog Catalog;
    FFrontRoomsStationEnvironmentData Station;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Failed.Error) ||
        !FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::FirstRoomPath(), Station, Failed.Error)) return {Failed};
    const auto Template = MakeStartGroupTemplate(Station.Catalog.Modules.front());
    if (!Template)
    {
        Failed.Error = TEXT("The first room's module makes no station.");
        return {Failed};
    }
    auto Settings = Catalog.Settings(0);
    Settings.doorRooms = true;
    std::vector<std::string> Rooms(rule_goldens::RoomSeeds);
    ParallelFor(rule_goldens::RoomSeeds, [&](int32 Index)
    {
        Rooms[Index] = rule_goldens::PlayRoom(Settings, Catalog.Modules, *Template, Index);
    }, EParallelForFlags::Unbalanced);

    std::vector<std::string> Scenes;
    for (const auto Seed : rule_goldens::SceneSeeds(Settings, Catalog.Modules, *Template))
        for (auto& Line : rule_goldens::PlayScenes(Settings, Catalog.Modules, *Template, Seed)) Scenes.push_back(MoveTemp(Line));
    FString Golden;
    FFileHelper::LoadFileToString(Golden, *(Folder / TEXT("first-room-scene.txt")));
    std::istringstream Theirs(TCHAR_TO_UTF8(*Golden));
    return {CompareFile(Folder, TEXT("first-room.txt"), Rooms),
        CompareFile(Folder, TEXT("first-room-scene.txt"), rule_goldens::TakeTurns(MoveTemp(Scenes), Theirs)),
        CompareFile(Folder, TEXT("first-room-desk.txt"), rule_goldens::PlayDesk())};
}

bool FrontRoomsRuleGoldens::SelfCheck(FString& Report)
{
    FFrontRoomsModuleCatalog Catalog;
    rule_goldens::Stations Stations;
    if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Report) ||
        !LoadStations(Stations, Report)) return false;
    const auto Records = rule_goldens::SelfCheckRecords(Catalog.Settings(0), Catalog.Modules, Stations);
    const FString Digest = UTF8_TO_TCHAR(rule_goldens::DigestOf(Records).c_str());
    const FString Unity = UTF8_TO_TCHAR(rule_goldens::SelfCheckDigest);
    Report = FString::Printf(TEXT("FrontRooms rules self-check: %d records give %s, Unity's give %s: %s"),
        int32(Records.size()), *Digest, *Unity, Digest == Unity ? TEXT("equal") : TEXT("DIFFERENT"));
    return Digest == Unity;
}
