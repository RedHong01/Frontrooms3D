#include "FrontRoomsPoolRuntimeLibrary.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace frontrooms::migration;
    using namespace frontrooms::migration::pool;
    using FObject = TSharedPtr<FJsonObject>;
    using FValue = TSharedPtr<FJsonValue>;

    FObject ReadObject(const FValue& Value)
    {
        const FObject* Object = nullptr;
        return Value && Value->TryGetObject(Object) && Object ? *Object : nullptr;
    }

    bool ReadInteger(const FValue& Value, int32& Out)
    {
        double Number = 0.;
        if (!Value || Value->Type != EJson::Number || !Value->TryGetNumber(Number) ||
            !(Number >= MIN_int32 && Number <= MAX_int32) || Number != static_cast<int32>(Number))
            return false;
        Out = static_cast<int32>(Number);
        return true;
    }

    bool ReadInteger(const FObject& Object, const TCHAR* Field, int32& Out)
    {
        return ReadInteger(Object->TryGetField(Field), Out);
    }

    bool ReadFloat(const FObject& Object, const TCHAR* Field, float& Out)
    {
        const auto Value = Object->TryGetField(Field);
        double Number = 0.;
        if (!Value || Value->Type != EJson::Number || !Value->TryGetNumber(Number) ||
            !FMath::IsFinite(Number) || FMath::Abs(Number) > MAX_flt)
            return false;
        Out = static_cast<float>(Number);
        return true;
    }

    bool ReadBool(const FObject& Object, const TCHAR* Field, bool& Out)
    {
        const auto Value = Object->TryGetField(Field);
        return Value && Value->Type == EJson::Boolean && Value->TryGetBool(Out);
    }

    bool ReadText(const FObject& Object, const TCHAR* Field, std::string& Out)
    {
        FString String;
        const auto Value = Object->TryGetField(Field);
        if (!Value || Value->Type != EJson::String || !Value->TryGetString(String)) return false;
        Out = TCHAR_TO_UTF8(*String);
        return true;
    }

    template <typename Enum>
    bool ReadEnum(const FValue& Value, Enum Last, Enum& Out)
    {
        int32 Number;
        if (!ReadInteger(Value, Number) || Number < 0 || Number > static_cast<int32>(Last)) return false;
        Out = static_cast<Enum>(Number);
        return true;
    }

    template <typename Enum>
    bool ReadEnum(const FObject& Object, const TCHAR* Field, Enum Last, Enum& Out)
    {
        return ReadEnum(Object->TryGetField(Field), Last, Out);
    }

    template <typename Item, typename Reader>
    bool ReadArray(const FObject& Object, const TCHAR* Field, std::vector<Item>& Out, Reader Decode)
    {
        const TArray<FValue>* Values = nullptr;
        if (!Object->TryGetArrayField(Field, Values) || !Values) return false;
        Out.reserve(Values->Num());
        for (const FValue& Value : *Values)
        {
            Item Decoded{};
            if (!Decode(Value, Decoded)) return false;
            Out.push_back(std::move(Decoded));
        }
        return true;
    }

    template <typename Enum>
    bool ReadEnumArray(const FObject& Object, const TCHAR* Field, std::vector<Enum>& Out, Enum Last)
    {
        return ReadArray(Object, Field, Out, [Last](const FValue& Value, Enum& Item)
        {
            return ReadEnum(Value, Last, Item);
        });
    }

    template <typename Item>
    bool ReadPose(const FObject& Object, Item& Out)
    {
        return ReadFloat(Object, TEXT("x"), Out.x) && ReadFloat(Object, TEXT("z"), Out.z) &&
            ReadFloat(Object, TEXT("y"), Out.y) && ReadFloat(Object, TEXT("yaw"), Out.yaw);
    }

    bool ReadColumn(const FValue& Value, ModuleColumn& Out)
    {
        const auto Row = ReadObject(Value);
        return Row && ReadInteger(Row, TEXT("x"), Out.x) && ReadInteger(Row, TEXT("y"), Out.y) &&
            ReadBool(Row, TEXT("large"), Out.large);
    }

    bool ReadProp(const FValue& Value, ModuleProp& Out)
    {
        const auto Row = ReadObject(Value);
        return Row && ReadText(Row, TEXT("kit"), Out.kit) && ReadPose(Row, Out) &&
            ReadBool(Row, TEXT("noCollider"), Out.noCollider);
    }

    bool ReadMarker(const FValue& Value, ModuleMarker& Out)
    {
        const auto Row = ReadObject(Value);
        return Row && ReadEnum(Row, TEXT("kind"), ModuleMarkerKind::StationArch, Out.kind) &&
            ReadPose(Row, Out) && ReadText(Row, TEXT("tag"), Out.tag) && ReadText(Row, TEXT("host"), Out.host);
    }

    bool ReadStandIn(const FValue& Value, PoolStandIn& Out)
    {
        const auto Row = ReadObject(Value);
        return Row && ReadText(Row, TEXT("kit"), Out.kit) && !Out.kit.empty() && ReadPose(Row, Out) &&
            ReadFloat(Row, TEXT("length"), Out.length) && ReadBool(Row, TEXT("collider"), Out.collider) &&
            ReadBool(Row, TEXT("fromBase"), Out.fromBase);
    }

    bool ReadEdgeRecord(const FValue& Value, PoolEdgeRecord& Out)
    {
        const auto Row = ReadObject(Value);
        int32 Trim;
        if (!Row || !ReadEnum(Row, TEXT("side"), ModuleSide::East, Out.side) ||
            !ReadInteger(Row, TEXT("index"), Out.index) || Out.index < 0 ||
            !ReadFloat(Row, TEXT("archWidth"), Out.archWidth) || Out.archWidth < 0.f ||
            !ReadFloat(Row, TEXT("crown"), Out.crown) ||
            !ReadEnum(Row, TEXT("style"), EdgeStyle::Gate, Out.style) ||
            !ReadInteger(Row, TEXT("trim"), Trim) || Trim < 0 || Trim > MAX_uint8)
            return false;
        Out.trim = static_cast<uint8>(Trim);
        return true;
    }

    bool ReadTerrain(const FValue& Value, CellTerrain& Out)
    {
        const auto Row = ReadObject(Value);
        if (!Row || !ReadEnum(Row, TEXT("water"), Water::Wade, Out.water) ||
            !ReadEnum(Row, TEXT("connector"), Connector::Void, Out.connector) ||
            !ReadFloat(Row, TEXT("floorY"), Out.floorY) || !ReadFloat(Row, TEXT("slopeX"), Out.slopeX) ||
            !ReadFloat(Row, TEXT("slopeZ"), Out.slopeZ) || !ReadFloat(Row, TEXT("waterY"), Out.waterY) ||
            !ReadBool(Row, TEXT("beach"), Out.beach) ||
            !ReadInteger(Row, TEXT("stairDir"), Out.stairDir) || Out.stairDir < 0 || Out.stairDir > 3 ||
            !ReadInteger(Row, TEXT("stairRisers"), Out.stairRisers) || Out.stairRisers < 0 || Out.stairRisers > MAX_uint8 ||
            !ReadFloat(Row, TEXT("stairFrom"), Out.stairFrom) || !ReadFloat(Row, TEXT("stairRise"), Out.stairRise) ||
            !ReadFloat(Row, TEXT("stairRun"), Out.stairRun))
            return false;
        return Out.connector != Connector::Stair ||
            (Out.stairRisers > 0 && Out.stairRise > 0.f && Out.stairRun > 0.f && Out.stairFrom >= 0.f &&
                Out.stairFrom + Out.stairRisers * Out.stairRun <= CellMeters + 1e-3f);
    }

    bool ReadModuleShape(const FObject& Row, RoomModuleData& Out)
    {
        return ReadInteger(Row, TEXT("width"), Out.width) && Out.width > 0 && Out.width <= MapConstants::ChunkCells &&
            ReadInteger(Row, TEXT("depth"), Out.depth) && Out.depth > 0 && Out.depth <= MapConstants::ChunkCells &&
            ReadEnum(Row, TEXT("height"), ZoneHeight::Tall, Out.height) &&
            ReadEnum(Row, TEXT("theme"), ZoneTheme::PoolDark, Out.theme) && Out.theme >= ZoneTheme::PoolClub &&
            ReadEnumArray(Row, TEXT("south"), Out.south, ModuleEdge::Door) &&
            ReadEnumArray(Row, TEXT("north"), Out.north, ModuleEdge::Door) &&
            ReadEnumArray(Row, TEXT("west"), Out.west, ModuleEdge::Door) &&
            ReadEnumArray(Row, TEXT("east"), Out.east, ModuleEdge::Door) &&
            ReadEnumArray(Row, TEXT("innerEast"), Out.innerEast, ModuleEdge::Door) &&
            ReadEnumArray(Row, TEXT("innerNorth"), Out.innerNorth, ModuleEdge::Door) &&
            ReadEnumArray(Row, TEXT("lamps"), Out.lamps, ModuleLamp::Off) &&
            ReadEnum(Row, TEXT("columns"), ModuleColumns::Custom, Out.columns) &&
            ReadArray(Row, TEXT("customColumns"), Out.customColumns, ReadColumn) &&
            ReadEnum(Row, TEXT("fill"), ModuleFill::Pile, Out.fill) &&
            ReadArray(Row, TEXT("props"), Out.props, ReadProp) &&
            ReadArray(Row, TEXT("markers"), Out.markers, ReadMarker) &&
            ReadFloat(Row, TEXT("weight"), Out.weight) && Out.weight >= 0.f && Out.weight <= 1000.f &&
            ReadBool(Row, TEXT("allowRotate"), Out.allowRotate) &&
            ReadInteger(Row, TEXT("minTier"), Out.minTier) && Out.minTier >= 0 &&
            ReadInteger(Row, TEXT("maxTier"), Out.maxTier) && Out.maxTier >= Out.minTier && Out.maxTier <= 9 &&
            ReadEnum(Row, TEXT("placement"), ModulePlacement::Corridor, Out.placement) &&
            ReadEnum(Row, TEXT("trigger"), ModuleTrigger::Alarm, Out.trigger) &&
            ReadEnum(Row, TEXT("finish"), ModuleFinish::Run, Out.finish) &&
            ReadBool(Row, TEXT("backOfHouse"), Out.backOfHouse);
    }

    bool ReadPool(const FObject& Row, PoolEdgeModule& Module, PoolRecipeModule& Recipe, FFrontRoomsPoolModuleSkin& Skin)
    {
        return Row && ReadFloat(Row, TEXT("baseY"), Module.baseY) && ReadFloat(Row, TEXT("waterY"), Skin.WaterY) &&
            ReadEnum(Row, TEXT("ceiling"), Ceiling::Rig, Skin.Ceiling) &&
            ReadEnum(Row, TEXT("lampKit"), LampKit::Windows, Skin.LampKit) &&
            ReadEnum(Row, TEXT("upper"), Upper::Block, Skin.Upper) &&
            ReadFloat(Row, TEXT("tileTop"), Skin.TileTop) && ReadFloat(Row, TEXT("bandLow"), Skin.BandLow) &&
            ReadFloat(Row, TEXT("bandHigh"), Skin.BandHigh) && ReadBool(Row, TEXT("bandOnFloor"), Skin.bBandOnFloor) &&
            ReadInteger(Row, TEXT("maxPerRun"), Recipe.maxPerRun) && Recipe.maxPerRun >= 0 &&
            ReadArray(Row, TEXT("cells"), Module.terrain, ReadTerrain) &&
            ReadArray(Row, TEXT("standIns"), Module.standIns, ReadStandIn);
    }

    bool ReadModule(const FObject& Data, PoolEdgeModule& Entry, PoolRecipeModule& Recipe,
        FFrontRoomsPoolModuleSkin& Skin, FString& Error)
    {
        auto& Shape = Entry.module;
        if (!Data || !ReadModuleShape(Data, Shape))
        {
            Error = TEXT("invalid normalized module shape, settings, or arrays");
            return false;
        }

        if (!ReadArray(Data, TEXT("edgeRecords"), Entry.records, ReadEdgeRecord))
        {
            Error = TEXT("invalid authored edge record");
            return false;
        }
        for (const auto& Record : Entry.records)
        {
            const int32 Limit = Record.side == ModuleSide::South || Record.side == ModuleSide::North ? Shape.width : Shape.depth;
            if (Record.index >= Limit)
            {
                Error = TEXT("authored edge index is outside its perimeter");
                return false;
            }
            Shape.edgeRecords.push_back({Record.side, Record.index, Record.archWidth});
        }

        Recipe.width = Shape.width;
        Recipe.depth = Shape.depth;
        Recipe.weight = Shape.weight;
        if (!ReadPool(ReadObject(Data->TryGetField(TEXT("pool"))), Entry, Recipe, Skin))
        {
            Error = TEXT("invalid or missing pool terrain, skin, or stand-ins");
            return false;
        }

        const auto Width = static_cast<std::size_t>(Shape.width), Depth = static_cast<std::size_t>(Shape.depth);
        if (Shape.south.size() != Width || Shape.north.size() != Width || Shape.west.size() != Depth ||
            Shape.east.size() != Depth || Shape.innerEast.size() != (Width - 1) * Depth ||
            Shape.innerNorth.size() != Width * (Depth - 1) || Shape.lamps.size() != Width * Depth ||
            Entry.terrain.size() != Width * Depth)
        {
            Error = TEXT("normalized arrays do not match the module footprint");
            return false;
        }
        return true;
    }

    bool IsCommit(const FString& Commit)
    {
        if (Commit.Len() != 40) return false;
        for (const TCHAR Character : Commit)
            if (!FChar::IsHexDigit(Character)) return false;
        return true;
    }
}

bool FFrontRoomsPoolRuntimeLibrary::Parse(const FString& Json, FFrontRoomsPoolRuntimeLibrary& Out, FString& Error)
{
    const auto Reader = TJsonReaderFactory<>::Create(Json);
    FObject Root;
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root)
    {
        Error = FString::Printf(TEXT("Could not parse pool module JSON. %s"), *Reader->GetErrorMessage());
        return false;
    }

    FFrontRoomsPoolRuntimeLibrary Parsed;
    FString Schema;
    int32 Version;
    const TArray<FValue>* ModuleRows = nullptr;
    if (!Root->TryGetStringField(TEXT("schema"), Schema) || Schema != TEXT("frontrooms.unity.pool-module-library") ||
        !ReadInteger(Root, TEXT("schemaVersion"), Version) || Version != 1 ||
        !Root->TryGetStringField(TEXT("sourceCommit"), Parsed.SourceCommit) || !IsCommit(Parsed.SourceCommit) ||
        !Root->TryGetStringField(TEXT("unityVersion"), Parsed.UnityVersion) || Parsed.UnityVersion.IsEmpty() ||
        !Root->TryGetArrayField(TEXT("modules"), ModuleRows) || !ModuleRows)
    {
        Error = TEXT("Expected the Unity pool module library v1 and valid source metadata.");
        return false;
    }
    Parsed.SourceCommit.ToLowerInline();

    constexpr auto& Ids = recipe_detail::ModuleIds;
    if (ModuleRows->Num() != static_cast<int32>(Ids.size()))
    {
        Error = FString::Printf(TEXT("Expected %d authored pool modules, found %d."),
            static_cast<int32>(Ids.size()), ModuleRows->Num());
        return false;
    }
    std::array<bool, Ids.size()> Seen{};
    Parsed.Modules.reserve(Ids.size());
    Parsed.RecipeModules.reserve(Ids.size());
    Parsed.Skins.reserve(Ids.size());
    for (int32 Index = 0; Index < ModuleRows->Num(); ++Index)
    {
        const auto Row = ReadObject((*ModuleRows)[Index]);
        PoolRecipeModule Recipe{};
        if (!Row || !ReadText(Row, TEXT("id"), Recipe.id))
        {
            Error = FString::Printf(TEXT("Authored pool module %d has no ID."), Index);
            return false;
        }
        const auto Id = std::find(Ids.begin(), Ids.end(), Recipe.id);
        if (Id == Ids.end() || Seen[Id - Ids.begin()])
        {
            Error = FString::Printf(TEXT("Unexpected or repeated pool module %s."), UTF8_TO_TCHAR(Recipe.id.c_str()));
            return false;
        }
        Seen[Id - Ids.begin()] = true;

        PoolEdgeModule Entry;
        Entry.module.id = Recipe.id;
        FFrontRoomsPoolModuleSkin Skin;
        FString Problem;
        if (!ReadModule(ReadObject(Row->TryGetField(TEXT("data"))), Entry, Recipe, Skin, Problem))
        {
            Error = FString::Printf(TEXT("Pool module %s has %s."), UTF8_TO_TCHAR(Recipe.id.c_str()), *Problem);
            return false;
        }
        Parsed.Modules.push_back(std::move(Entry));
        Parsed.RecipeModules.push_back(std::move(Recipe));
        Parsed.Skins.push_back(Skin);
    }
    Out = std::move(Parsed);
    Error.Reset();
    return true;
}

bool FFrontRoomsPoolRuntimeLibrary::Load(const FString& Path, FFrontRoomsPoolRuntimeLibrary& Out, FString& Error)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *Path))
    {
        Error = FString::Printf(TEXT("Could not read the pool module library at %s."), *Path);
        return false;
    }
    return Parse(Json, Out, Error);
}
