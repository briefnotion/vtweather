// Your own places: points you saved with a name (m), shown on the map and found by the go-to prompt (/).
// They are kept in places.json, next to the settings file, which like settings.json is yours and is never
// committed:
//
//   {"places": [{"name": "Home", "lat": 37.69, "lon": -97.34, "zoom_km": 80}]}
//
// A file that cannot be read in full is never written over: it may be one you edited by hand, and saving would
// lose what could not be read. Fix it or move it away, and saving works again.
#pragma once

#include <string>
#include <vector>

#include "view.h"

namespace vtw {

struct MyPlace {
    std::string name;
    GeoPoint at;
    double zoom_km = 80;           // the zoom it was saved at, which going to it brings back
};

// Where places.json is: the folder of the settings file in use, or the current folder if there is none.
std::string places_path(const std::string& settings_source);

class MyPlaces {
public:
    // Read the file. No file is no places and no problem. False with problem saying why if there is a file and
    // it could not be read in full: what could be read is kept, but nothing will be saved.
    bool load(const std::string& path, std::string& problem);

    const std::vector<MyPlace>& all() const { return places_; }

    // Each of these writes the file straight away. If it cannot be written, nothing changes and error says why.
    bool add(const MyPlace& place, std::string& error);
    bool replace(int index, const MyPlace& place, std::string& error);
    bool remove(int index, std::string& error);

private:
    bool save(const std::vector<MyPlace>& places, std::string& error);

    std::string path_;
    std::vector<MyPlace> places_;
    bool damaged_ = false;
};

}  // namespace vtw
