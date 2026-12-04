#include "my_places.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>

namespace vtw {

namespace {

using Json = nlohmann::json;

// One entry of the file. False if it is not a place.
bool read_place(const Json& json, MyPlace& place) {
    if (!json.is_object() || !json.contains("name") || !json.contains("lat") || !json.contains("lon")) return false;
    if (!json["name"].is_string() || !json["lat"].is_number() || !json["lon"].is_number()) return false;
    place.name = json["name"].get<std::string>();
    place.at = GeoPoint{json["lat"].get<double>(), json["lon"].get<double>()};
    if (place.name.empty() || !(std::fabs(place.at.lat) <= 90) || !(std::fabs(place.at.lon) <= 180)) return false;
    if (json.contains("zoom_km")) {
        if (!json["zoom_km"].is_number()) return false;
        place.zoom_km = std::min(std::max(json["zoom_km"].get<double>(), MIN_KM_ACROSS), MAX_KM_ACROSS);
    }
    return true;
}

}  // namespace

std::string places_path(const std::string& settings_source) {
    const size_t slash = settings_source.find_last_of('/');
    if (slash == std::string::npos) return "places.json";
    return settings_source.substr(0, slash + 1) + "places.json";
}

bool MyPlaces::load(const std::string& path, std::string& problem) {
    path_ = path;
    places_.clear();
    damaged_ = false;
    std::ifstream in(path);
    if (!in.good()) return true;
    const Json json = Json::parse(in, nullptr, false);       // false: no exception
    if (json.is_discarded() || !json.is_object() || !json.contains("places") || !json["places"].is_array()) {
        damaged_ = true;
        problem = "'" + path + "' is not a places file";
        return false;
    }
    for (const Json& entry : json["places"]) {
        MyPlace place;
        if (read_place(entry, place)) places_.push_back(place);
        else damaged_ = true;
    }
    if (damaged_) problem = "'" + path + "' has an entry that cannot be read";
    return !damaged_;
}

bool MyPlaces::save(const std::vector<MyPlace>& places, std::string& error) {
    if (path_.empty()) { error = "no places file"; return false; }
    if (damaged_) { error = "places.json is damaged: fix it first"; return false; }
    Json list = Json::array();
    for (const MyPlace& place : places)
        list.push_back({{"name", place.name}, {"lat", place.at.lat}, {"lon", place.at.lon}, {"zoom_km", place.zoom_km}});
    const Json json = {{"places", list}};

    // written beside it and then moved over it, so a failure half way leaves the old file as it was
    const std::string temporary = path_ + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        out << json.dump(2, ' ', false, Json::error_handler_t::replace) << "\n";
        out.flush();
        if (!out.good()) {
            error = "could not write " + temporary;
            std::remove(temporary.c_str());
            return false;
        }
    }
    if (std::rename(temporary.c_str(), path_.c_str()) != 0) {
        error = "could not write " + path_;
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}

bool MyPlaces::add(const MyPlace& place, std::string& error) {
    std::vector<MyPlace> changed = places_;
    changed.push_back(place);
    if (!save(changed, error)) return false;
    places_ = std::move(changed);
    return true;
}

bool MyPlaces::replace(int index, const MyPlace& place, std::string& error) {
    if (index < 0 || index >= (int)places_.size()) { error = "no such place"; return false; }
    std::vector<MyPlace> changed = places_;
    changed[(size_t)index] = place;
    if (!save(changed, error)) return false;
    places_ = std::move(changed);
    return true;
}

bool MyPlaces::remove(int index, std::string& error) {
    if (index < 0 || index >= (int)places_.size()) { error = "no such place"; return false; }
    std::vector<MyPlace> changed = places_;
    changed.erase(changed.begin() + index);
    if (!save(changed, error)) return false;
    places_ = std::move(changed);
    return true;
}

}  // namespace vtw
