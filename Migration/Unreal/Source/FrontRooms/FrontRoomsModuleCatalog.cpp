#include "FrontRoomsModuleCatalog.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace frontrooms::migration;
    using FObject = TSharedPtr<FJsonObject>;
    using FValue = TSharedPtr<FJsonValue>;
    using FValues = TArray<FValue>;

    bool Number(const FObject& Object, const TCHAR* Field, float& Out)
    {
        double Value;
        if (!Object->TryGetNumberField(Field, Value) || !FMath::IsFinite(Value) || FMath::Abs(Value) > MAX_flt)
            return false;
        Out = static_cast<float>(Value);
        return true;
    }

    bool Integer(const FValue& Item, int32& Out)
    {
        double Value;
        if (!Item || !Item->TryGetNumber(Value) || !(Value >= MIN_int32 && Value <= MAX_int32) ||
            Value != static_cast<int32>(Value)) return false;
        Out = static_cast<int32>(Value);
        return true;
    }

    bool Integer(const FObject& Object, const TCHAR* Field, int32& Out)
    {
        return Integer(Object->TryGetField(Field), Out);
    }

    template <typename Enum>
    bool EnumValue(const FValue& Item, Enum Last, Enum& Out)
    {
        int32 Value;
        if (!Integer(Item, Value) || Value < 0 || Value > static_cast<int32>(Last)) return false;
        Out = static_cast<Enum>(Value);
        return true;
    }

    template <typename Item, typename Decode>
    bool Array(const FObject& Object, const TCHAR* Field, std::vector<Item>& Out, Decode Read)
    {
        const FValues* Values;
        if (!Object->TryGetArrayField(Field, Values)) return false;
        Out.reserve(Values->Num());
        for (const FValue& Value : *Values)
        {
            Item Decoded{};
            if (!Read(Value, Decoded)) return false;
            Out.emplace_back(std::move(Decoded));
        }
        return true;
    }

    template <typename Enum>
    bool EnumArray(const FObject& Object, const TCHAR* Field, std::vector<Enum>& Out, Enum Last)
    {
        return Array(Object, Field, Out, [Last](const FValue& Value, Enum& Item)
        {
            return EnumValue(Value, Last, Item);
        });
    }

    bool String(const FObject& Object, const TCHAR* Field, std::string& Out)
    {
        FString Value;
        if (!Object->TryGetStringField(Field, Value)) return false;
        Out = TCHAR_TO_UTF8(*Value);
        return true;
    }

    FObject ObjectValue(const FValue& Value)
    {
        const FObject* Object;
        return Value && Value->TryGetObject(Object) ? *Object : nullptr;
    }

    // Rooms that end at doorways. A catalog exported before c6fbf18f lacks these fields and keeps the built-in values.
    bool ReadRoomSettings(const FObject& Object, MapSettings& Out)
    {
        const TPair<const TCHAR*, float MapSettings::*> Probabilities[] =
        {
            {TEXT("roomBridges"), &MapSettings::roomBridges}, {TEXT("roomIdleWall"), &MapSettings::roomIdleWall}
        };
        const TPair<const TCHAR*, int32 MapSettings::*> Counts[] =
        {
            {TEXT("roomCells"), &MapSettings::roomCells}, {TEXT("roomMinCells"), &MapSettings::roomMinCells},
            {TEXT("doorsPerPair"), &MapSettings::doorsPerPair}
        };
        for (const auto& Field : Probabilities)
            if (Object->HasField(Field.Key) && !Number(Object, Field.Key, Out.*Field.Value)) return false;
        for (const auto& Field : Counts)
            if (Object->HasField(Field.Key) && !Integer(Object, Field.Key, Out.*Field.Value)) return false;
        return !Object->HasField(TEXT("doorRooms")) || Object->TryGetBoolField(TEXT("doorRooms"), Out.doorRooms);
    }

    bool ReadSettings(const FObject& Object, MapSettings& Out)
    {
        if (!Object) return false;
        const TPair<const TCHAR*, float MapSettings::*> Probabilities[] =
        {
            {TEXT("lowShare"), &MapSettings::lowShare}, {TEXT("standardShare"), &MapSettings::standardShare},
            {TEXT("tallShare"), &MapSettings::tallShare}, {TEXT("lowDoorway"), &MapSettings::lowDoorway},
            {TEXT("standardDoorway"), &MapSettings::standardDoorway}, {TEXT("tallDoorway"), &MapSettings::tallDoorway},
            {TEXT("lowWall"), &MapSettings::lowWall}, {TEXT("lowArch"), &MapSettings::lowArch},
            {TEXT("standardWall"), &MapSettings::standardWall}, {TEXT("standardArch"), &MapSettings::standardArch},
            {TEXT("tallWall"), &MapSettings::tallWall}, {TEXT("tallArch"), &MapSettings::tallArch},
            {TEXT("borderOpening"), &MapSettings::borderOpening}, {TEXT("level0ColumnRooms"), &MapSettings::level0ColumnRooms},
            {TEXT("officeColumnRooms"), &MapSettings::officeColumnRooms}, {TEXT("tallColumnHalls"), &MapSettings::tallColumnHalls},
            {TEXT("officeShare"), &MapSettings::officeShare}, {TEXT("moduleChance"), &MapSettings::moduleChance}
        };
        const TPair<const TCHAR*, int32 MapSettings::*> Counts[] =
        {
            {TEXT("lowRooms"), &MapSettings::lowRooms}, {TEXT("lowRoomMin"), &MapSettings::lowRoomMin},
            {TEXT("lowRoomMax"), &MapSettings::lowRoomMax}, {TEXT("standardRooms"), &MapSettings::standardRooms},
            {TEXT("standardRoomMin"), &MapSettings::standardRoomMin}, {TEXT("standardRoomMax"), &MapSettings::standardRoomMax},
            {TEXT("tallRooms"), &MapSettings::tallRooms}, {TEXT("tallRoomMin"), &MapSettings::tallRoomMin},
            {TEXT("tallRoomMax"), &MapSettings::tallRoomMax}, {TEXT("columnMinRoomCells"), &MapSettings::columnMinRoomCells},
            {TEXT("moduleTier"), &MapSettings::moduleTier}
        };
        for (const auto& Field : Probabilities)
            if (!Number(Object, Field.Key, Out.*Field.Value)) return false;
        for (const auto& Field : Counts)
            if (!Integer(Object, Field.Key, Out.*Field.Value)) return false;
        return ReadRoomSettings(Object, Out);
    }

    bool ReadModule(const FObject& Object, RoomModuleData& Out)
    {
        if (!Object) return false;
        const auto ReadEdge = [&](const TCHAR* Field, std::vector<ModuleEdge>& Edges)
        {
            return EnumArray(Object, Field, Edges, ModuleEdge::Door);
        };

        return Integer(Object, TEXT("width"), Out.width) &&
            Integer(Object, TEXT("depth"), Out.depth) &&
            EnumValue(Object->TryGetField(TEXT("height")), ZoneHeight::Tall, Out.height) &&
            EnumValue(Object->TryGetField(TEXT("theme")), ZoneTheme::PoolDark, Out.theme) &&
            ReadEdge(TEXT("south"), Out.south) && ReadEdge(TEXT("north"), Out.north) &&
            ReadEdge(TEXT("west"), Out.west) && ReadEdge(TEXT("east"), Out.east) &&
            ReadEdge(TEXT("innerEast"), Out.innerEast) && ReadEdge(TEXT("innerNorth"), Out.innerNorth) &&
            EnumArray(Object, TEXT("lamps"), Out.lamps, ModuleLamp::Off) &&
            EnumValue(Object->TryGetField(TEXT("columns")), ModuleColumns::Custom, Out.columns) &&
            EnumValue(Object->TryGetField(TEXT("fill")), ModuleFill::Pile, Out.fill) &&
            Number(Object, TEXT("weight"), Out.weight) &&
            Object->TryGetBoolField(TEXT("allowRotate"), Out.allowRotate) &&
            Integer(Object, TEXT("minTier"), Out.minTier) &&
            Integer(Object, TEXT("maxTier"), Out.maxTier) &&
            EnumValue(Object->TryGetField(TEXT("placement")), ModulePlacement::Corridor, Out.placement) &&
            EnumValue(Object->TryGetField(TEXT("trigger")), ModuleTrigger::Alarm, Out.trigger) &&
            EnumValue(Object->TryGetField(TEXT("finish")), ModuleFinish::Run, Out.finish) &&
            Object->TryGetBoolField(TEXT("backOfHouse"), Out.backOfHouse) &&
            Array(Object, TEXT("customColumns"), Out.customColumns, [](const FValue& Value, ModuleColumn& Column)
            {
                const FObject Row = ObjectValue(Value);
                return Row && Integer(Row, TEXT("x"), Column.x) && Integer(Row, TEXT("y"), Column.y) &&
                    Row->TryGetBoolField(TEXT("large"), Column.large);
            }) &&
            Array(Object, TEXT("props"), Out.props, [](const FValue& Value, ModuleProp& Prop)
            {
                const FObject Row = ObjectValue(Value);
                return Row && String(Row, TEXT("kit"), Prop.kit) && Number(Row, TEXT("x"), Prop.x) &&
                    Number(Row, TEXT("z"), Prop.z) && Number(Row, TEXT("y"), Prop.y) &&
                    Number(Row, TEXT("yaw"), Prop.yaw) && Row->TryGetBoolField(TEXT("noCollider"), Prop.noCollider);
            }) &&
            Array(Object, TEXT("markers"), Out.markers, [](const FValue& Value, ModuleMarker& Marker)
            {
                const FObject Row = ObjectValue(Value);
                return Row && EnumValue(Row->TryGetField(TEXT("kind")), ModuleMarkerKind::StationArch, Marker.kind) &&
                    Number(Row, TEXT("x"), Marker.x) && Number(Row, TEXT("z"), Marker.z) &&
                    Number(Row, TEXT("y"), Marker.y) && Number(Row, TEXT("yaw"), Marker.yaw) &&
                    String(Row, TEXT("tag"), Marker.tag) && String(Row, TEXT("host"), Marker.host);
            }) &&
            Array(Object, TEXT("edgeRecords"), Out.edgeRecords, [](const FValue& Value, ModuleEdgeRecord& Edge)
            {
                const FObject Row = ObjectValue(Value);
                return Row && EnumValue(Row->TryGetField(TEXT("side")), ModuleSide::East, Edge.side) &&
                    Integer(Row, TEXT("index"), Edge.index) && Number(Row, TEXT("archWidth"), Edge.archWidth);
            });
    }

    bool EqualModuleData(const RoomModuleData& A, const RoomModuleData& B)
    {
        const auto EqualPose = [](const auto& Left, const auto& Right)
        {
            return FMath::IsNearlyEqual(Left.x, Right.x, 0.0001f) && FMath::IsNearlyEqual(Left.z, Right.z, 0.0001f) &&
                FMath::IsNearlyEqual(Left.y, Right.y, 0.0001f) && FMath::IsNearlyEqual(Left.yaw, Right.yaw, 0.0001f);
        };
        return A.width == B.width && A.depth == B.depth && A.height == B.height && A.theme == B.theme &&
            A.south == B.south && A.north == B.north && A.west == B.west && A.east == B.east &&
            A.innerEast == B.innerEast && A.innerNorth == B.innerNorth && A.lamps == B.lamps &&
            A.columns == B.columns && A.fill == B.fill && A.weight == B.weight && A.allowRotate == B.allowRotate &&
            A.minTier == B.minTier && A.maxTier == B.maxTier && A.placement == B.placement &&
            A.trigger == B.trigger && A.finish == B.finish && A.backOfHouse == B.backOfHouse &&
            std::equal(A.customColumns.begin(), A.customColumns.end(), B.customColumns.begin(), B.customColumns.end(),
                [](const ModuleColumn& X, const ModuleColumn& Y) { return X.x == Y.x && X.y == Y.y && X.large == Y.large; }) &&
            std::equal(A.props.begin(), A.props.end(), B.props.begin(), B.props.end(),
                [&](const ModuleProp& X, const ModuleProp& Y) { return X.kit == Y.kit && X.noCollider == Y.noCollider && EqualPose(X, Y); }) &&
            std::equal(A.markers.begin(), A.markers.end(), B.markers.begin(), B.markers.end(), [&](const ModuleMarker& X, const ModuleMarker& Y)
            {
                return X.kind == Y.kind && X.tag == Y.tag && X.host == Y.host && EqualPose(X, Y);
            }) &&
            std::equal(A.edgeRecords.begin(), A.edgeRecords.end(), B.edgeRecords.begin(), B.edgeRecords.end(),
                [](const ModuleEdgeRecord& X, const ModuleEdgeRecord& Y)
                {
                    return X.side == Y.side && X.index == Y.index && FMath::IsNearlyEqual(X.archWidth, Y.archWidth, 0.0001f);
                });
    }

    bool CheckRotations(const FObject& Entry, const RoomModuleData& Module, FString& Error)
    {
        const int32 Count = Module.allowRotate ? 4 : 1;
        const FValues* Turns;
        if (!Entry->TryGetArrayField(TEXT("turns"), Turns) || Turns->Num() != Count)
        {
            Error = FString::Printf(TEXT("Expected %d Unity variants of %s"), Count, UTF8_TO_TCHAR(Module.name.c_str()));
            return false;
        }
        for (int32 Turn = 0; Turn < Count; ++Turn)
        {
            const FObject Record = ObjectValue((*Turns)[Turn]);
            int32 QuarterTurns;
            RoomModuleData Expected;
            if (!Record || !Integer(Record, TEXT("quarterTurns"), QuarterTurns) || QuarterTurns != Turn ||
                !ReadModule(ObjectValue(Record->TryGetField(TEXT("data"))), Expected) ||
                !EqualModuleData(Module.Rotated(Turn), Expected))
            {
                Error = FString::Printf(TEXT("Unity rotation differs for %s, quarter turn %d"), UTF8_TO_TCHAR(Module.name.c_str()), Turn);
                return false;
            }
        }
        return true;
    }
}

FString FFrontRoomsModuleCatalog::DefaultPath()
{
    return FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/module-catalog.json");
}

bool FFrontRoomsModuleCatalog::Load(const FString& Path, FFrontRoomsModuleCatalog& Catalog, FString& Error, bool bVerifyUnityRotations)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *Path))
    {
        Error = FString::Printf(TEXT("Cannot read the Level 0 module catalog at %s"), *Path);
        return false;
    }
    return Parse(Json, Catalog, Error, bVerifyUnityRotations, Path);
}

bool FFrontRoomsModuleCatalog::Parse(const FString& Json, FFrontRoomsModuleCatalog& Catalog, FString& Error,
    bool bVerifyUnityRotations, const FString& Path)
{
    using namespace frontrooms::migration;
    FFrontRoomsModuleCatalog Decoded;
    FString Schema;
    FObject Root;
    int32 Version;
    float CellSize;
    const FValues* Entries = nullptr;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root ||
        !Root->TryGetStringField(TEXT("schema"), Schema) || Schema != TEXT("frontrooms.unreal.room-module-catalog") ||
        !Integer(Root, TEXT("schemaVersion"), Version) || Version != 1 ||
        !Root->TryGetStringField(TEXT("sourceCommit"), Decoded.SourceCommit) || Decoded.SourceCommit.Len() != 40 ||
        !Root->TryGetStringField(TEXT("unityVersion"), Decoded.UnityVersion) || Decoded.UnityVersion.IsEmpty() ||
        !Number(Root, TEXT("cellSizeMetres"), CellSize) || CellSize != MapConstants::CellSizeMeters ||
        !ReadSettings(ObjectValue(Root->TryGetField(TEXT("generation"))), Decoded.Generation) ||
        !Root->TryGetArrayField(TEXT("modules"), Entries) || Entries->IsEmpty())
    {
        Error = FString::Printf(TEXT("Cannot read the Level 0 module catalog at %s"), *Path);
        return false;
    }

    Root->TryGetStringField(TEXT("profileGuid"), Decoded.ProfileGuid);

    const FValues* PropKits = nullptr;
    if (Root->TryGetArrayField(TEXT("propKits"), PropKits))
    {
        for (const FValue& Value : *PropKits)
        {
            const FObject Record = ObjectValue(Value);
            FString Kit, Mesh;
            if (!Record || !Record->TryGetStringField(TEXT("kit"), Kit) || Kit.IsEmpty() || Decoded.PropKits.Contains(Kit))
            {
                Error = FString::Printf(TEXT("Invalid room prop kit at %s"), *Path);
                return false;
            }
            FFrontRoomsModulePropKit Data;
            if (Record->TryGetStringField(TEXT("unrealMesh"), Mesh)) Data.Mesh = FSoftObjectPath(Mesh);
            float X, Z, Width, Depth, Height;
            if (Number(Record, TEXT("height"), Height) && Height >= 0.f) Data.Height = Height;
            if (Number(Record, TEXT("centreX"), X) && Number(Record, TEXT("centreZ"), Z) &&
                Number(Record, TEXT("width"), Width) && Number(Record, TEXT("depth"), Depth) && Width > 0 && Depth > 0)
            {
                const FVector2D Half(Width * 0.5, Depth * 0.5);
                const FVector2D Centre(X, Z);
                Data.Footprint = FBox2D(Centre - Half, Centre + Half);
            }
            Decoded.PropKits.Add(Kit, MoveTemp(Data));
        }
    }

    TSet<FString> Ids;
    for (const FValue& Value : *Entries)
    {
        const FObject Entry = ObjectValue(Value);
        RoomModuleData Module;
        FString Id, Name;
        int32 Index;
        if (!Entry || !Integer(Entry, TEXT("moduleIndex"), Index) || Index != static_cast<int32>(Decoded.Modules.size()) ||
            !Entry->TryGetStringField(TEXT("id"), Id) || Id.Len() != 32 || Ids.Contains(Id) ||
            !Entry->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty() ||
            !ReadModule(ObjectValue(Entry->TryGetField(TEXT("data"))), Module))
        {
            Error = FString::Printf(TEXT("Invalid Level 0 module catalog record %d at %s"), static_cast<int32>(Decoded.Modules.size()), *Path);
            return false;
        }
        Ids.Add(Id);
        Module.id = TCHAR_TO_UTF8(*Id);
        Module.name = TCHAR_TO_UTF8(*Name);
        Module.Normalize();
        if (bVerifyUnityRotations && !CheckRotations(Entry, Module, Error)) return false;
        Decoded.Modules.emplace_back(std::move(Module));
    }
    Catalog = MoveTemp(Decoded);
    return true;
}

frontrooms::migration::MapSettings FFrontRoomsModuleCatalog::Settings(int32 Seed) const
{
    frontrooms::migration::MapSettings Settings = Generation;
    Settings.seed = Seed;
    return Settings;
}
