// Coordinates typed by a person, in decimal degrees. South and west can be written with a letter or with a
// minus sign:
//
//   37.69, -97.34          37.69 -97.34          37.69N 97.34W          N37.69 W97.34          97.34W 37.69N
//
// Without letters the latitude comes first. With letters either order will do. A letter and a sign on the same
// number (-97.34W) is refused, since it is not clear what was meant. The comma only separates the two numbers:
// a decimal point is always a full stop.
#pragma once

#include <string>

#include "view.h"

namespace vtw {

// True if the text starts the way coordinates do (a digit, a sign, a full stop, or N, S, E or W before one of
// those), so it is not the start of a place's name.
bool looks_like_coordinates(const std::string& text);

// A latitude and a longitude. False with error saying why if the text is not that.
bool parse_lat_lon(const std::string& text, GeoPoint& out, std::string& error);

// One of the two: a latitude (N or S, -90 to 90) or a longitude (E or W, -180 to 180).
bool parse_degrees(const std::string& text, bool latitude, double& out, std::string& error);

}  // namespace vtw
