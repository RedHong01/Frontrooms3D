#pragma once

#include "FrontRoomsRuleGoldens.hpp"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// The two JSON files Unity exports beside the golden files, the room module catalogue and the three stations, read without
// either editor. For the plain C++ tests; the game reads its catalogue through FrontRoomsModuleCatalog.
namespace frontrooms::migration::rule_goldens {

// As much JSON as those files hold.
struct Json final {
    double number = 0.; // true and false are 1 and 0.
    std::string text;
    std::vector<Json> items;
    std::vector<std::string> names; // An object's, one for each item.

    const Json* Find(std::string_view name) const {
        for (std::size_t i = 0; i < names.size(); ++i) if (names[i] == name) return &items[i];
        return nullptr;
    }
    const Json& operator[](std::string_view name) const {
        if (const auto* item = Find(name)) return *item;
        throw std::runtime_error("The export lacks " + std::string(name));
    }

    template<class Value> void To(Value& value) const { value = static_cast<Value>(number); }
    void To(bool& value) const { value = number != 0.; }
    void To(std::string& value) const { value = text; }
    template<class Value> void To(std::vector<Value>& values) const {
        values.clear();
        for (const auto& item : items) item.To(values.emplace_back());
    }
};

class JsonReader final {
public:
    static Json File(const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("Cannot read " + path);
        JsonReader reader;
        reader.text_.assign(std::istreambuf_iterator<char>(file), {});
        if (reader.text_.starts_with("\xef\xbb\xbf")) reader.at_ = 3;
        return reader.Value();
    }

private:
    std::string text_;
    std::size_t at_ = 0;

    char Next() {
        while (at_ < text_.size() && std::strchr(" \t\r\n", text_[at_])) ++at_;
        if (at_ >= text_.size()) throw std::runtime_error("The export ends too early");
        return text_[at_];
    }
    bool Take(char letter) {
        if (Next() != letter) return false;
        ++at_;
        return true;
    }
    void Need(char letter) {
        if (!Take(letter)) throw std::runtime_error("The export is not JSON at " + std::to_string(at_));
    }

    std::string Text() {
        std::string text;
        for (Need('"'); at_ < text_.size() && text_[at_] != '"'; ++at_) {
            if (text_[at_] == '\\') ++at_; // Only quotes, slashes and backslashes are escaped in names of assets.
            text += text_[at_];
        }
        Need('"');
        return text;
    }

    Json Value() {
        Json value;
        const char first = Next();
        if (first == '"') value.text = Text();
        else if (first == '{' || first == '[') {
            const char last = first == '{' ? '}' : ']';
            ++at_;
            if (Take(last)) return value;
            do {
                if (first == '{') {
                    value.names.push_back(Text());
                    Need(':');
                }
                value.items.push_back(Value());
            } while (Take(','));
            Need(last);
        } else if (first == 't' || first == 'f' || first == 'n') {
            value.number = first == 't';
            at_ += first == 'f' ? 5 : 4;
        } else {
            const char* start = text_.c_str() + at_;
            char* end = nullptr;
            value.number = std::strtod(start, &end);
            if (end == start) throw std::runtime_error("The export is not JSON at " + std::to_string(at_));
            at_ += end - start;
        }
        return value;
    }
};

inline RoomModuleData ReadModule(const Json& json) {
    RoomModuleData module;
#define FRONTROOMS_READ(field) json[#field].To(module.field)
    FRONTROOMS_READ(width), FRONTROOMS_READ(depth), FRONTROOMS_READ(height), FRONTROOMS_READ(theme);
    FRONTROOMS_READ(south), FRONTROOMS_READ(north), FRONTROOMS_READ(west), FRONTROOMS_READ(east);
    FRONTROOMS_READ(innerEast), FRONTROOMS_READ(innerNorth), FRONTROOMS_READ(lamps);
    FRONTROOMS_READ(columns), FRONTROOMS_READ(fill), FRONTROOMS_READ(weight), FRONTROOMS_READ(allowRotate);
    FRONTROOMS_READ(minTier), FRONTROOMS_READ(maxTier), FRONTROOMS_READ(placement), FRONTROOMS_READ(trigger);
    FRONTROOMS_READ(finish), FRONTROOMS_READ(backOfHouse);
#undef FRONTROOMS_READ
#define FRONTROOMS_READ(field) item[#field].To(part.field)
    for (const auto& item : json["customColumns"].items) {
        auto& part = module.customColumns.emplace_back();
        FRONTROOMS_READ(x), FRONTROOMS_READ(y), FRONTROOMS_READ(large);
    }
    for (const auto& item : json["props"].items) {
        auto& part = module.props.emplace_back();
        FRONTROOMS_READ(kit), FRONTROOMS_READ(x), FRONTROOMS_READ(z), FRONTROOMS_READ(y), FRONTROOMS_READ(yaw), FRONTROOMS_READ(noCollider);
    }
    for (const auto& item : json["markers"].items) {
        auto& part = module.markers.emplace_back();
        FRONTROOMS_READ(kind), FRONTROOMS_READ(x), FRONTROOMS_READ(z), FRONTROOMS_READ(y), FRONTROOMS_READ(yaw), FRONTROOMS_READ(tag), FRONTROOMS_READ(host);
    }
    if (const auto* edges = json.Find("edgeRecords"))
        for (const auto& item : edges->items) {
            auto& part = module.edgeRecords.emplace_back();
            FRONTROOMS_READ(side), FRONTROOMS_READ(index), FRONTROOMS_READ(archWidth);
        }
#undef FRONTROOMS_READ
    module.Normalize();
    return module;
}

struct Inputs final {
    std::string source; // Unity's revision.
    MapSettings settings;
    std::vector<RoomModuleData> modules;
    Stations stations;
};

inline Inputs ReadInputs(const std::string& folder) {
    Inputs inputs;
    const auto catalog = JsonReader::File(folder + "/module-catalog.json");
    catalog["sourceCommit"].To(inputs.source);
    const auto& generation = catalog["generation"];
    auto& settings = inputs.settings;
#define FRONTROOMS_READ(field) generation[#field].To(settings.field)
    FRONTROOMS_READ(lowShare), FRONTROOMS_READ(standardShare), FRONTROOMS_READ(tallShare);
    FRONTROOMS_READ(lowDoorway), FRONTROOMS_READ(standardDoorway), FRONTROOMS_READ(tallDoorway);
    FRONTROOMS_READ(lowWall), FRONTROOMS_READ(lowArch), FRONTROOMS_READ(standardWall), FRONTROOMS_READ(standardArch);
    FRONTROOMS_READ(tallWall), FRONTROOMS_READ(tallArch);
    FRONTROOMS_READ(lowRooms), FRONTROOMS_READ(lowRoomMin), FRONTROOMS_READ(lowRoomMax);
    FRONTROOMS_READ(standardRooms), FRONTROOMS_READ(standardRoomMin), FRONTROOMS_READ(standardRoomMax);
    FRONTROOMS_READ(tallRooms), FRONTROOMS_READ(tallRoomMin), FRONTROOMS_READ(tallRoomMax);
    FRONTROOMS_READ(borderOpening), FRONTROOMS_READ(columnMinRoomCells), FRONTROOMS_READ(level0ColumnRooms);
    FRONTROOMS_READ(officeColumnRooms), FRONTROOMS_READ(tallColumnHalls), FRONTROOMS_READ(officeShare);
    FRONTROOMS_READ(moduleChance), FRONTROOMS_READ(moduleTier);
    FRONTROOMS_READ(doorRooms), FRONTROOMS_READ(roomCells), FRONTROOMS_READ(roomMinCells), FRONTROOMS_READ(roomBridges);
    FRONTROOMS_READ(doorsPerPair), FRONTROOMS_READ(roomIdleWall);
#undef FRONTROOMS_READ
    for (const auto& item : catalog["modules"].items) {
        auto& module = inputs.modules.emplace_back(ReadModule(item["data"]));
        item["id"].To(module.id);
        item["name"].To(module.name);
    }

    const auto stations = JsonReader::File(folder + "/stations.json");
    const auto start = MakeStartGroupTemplate(ReadModule(stations["start"]));
    const auto waiting = MakeFloorStationTemplate(ReadModule(stations["waiting"])), desk = MakeFloorStationTemplate(ReadModule(stations["desk"]));
    if (!start || !waiting || !desk) throw std::runtime_error("The port refuses one of Unity's stations");
    inputs.stations = {*start, *waiting, *desk};
    return inputs;
}

} // namespace frontrooms::migration::rule_goldens
