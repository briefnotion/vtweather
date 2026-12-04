#include "coords.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace vtw {

namespace {

struct Number {
    double value = 0;              // with the sign or the letter applied
    char letter = 0;               // 'N', 'S', 'E', 'W', or 0 if none
};

bool is_direction(char c) {
    c = (char)std::toupper((unsigned char)c);
    return c == 'N' || c == 'S' || c == 'E' || c == 'W';
}

bool is_digit(char c) { return c >= '0' && c <= '9'; }

void skip_spaces(const std::string& s, size_t& at) {
    while (at < s.size() && s[at] == ' ') at++;
}

// One number, with its sign or its letter (before or after it), starting at `at`.
bool read_number(const std::string& s, size_t& at, Number& n, std::string& error) {
    skip_spaces(s, at);
    char letter = 0;
    if (at < s.size() && is_direction(s[at])) {
        letter = (char)std::toupper((unsigned char)s[at++]);
        skip_spaces(s, at);
    }
    char sign = 0;
    if (at < s.size() && (s[at] == '-' || s[at] == '+')) sign = s[at++];
    const size_t from = at;
    int digits = 0, points = 0;
    for (; at < s.size() && (is_digit(s[at]) || s[at] == '.'); at++) {
        if (s[at] == '.') points++;
        else digits++;
    }
    if (digits == 0 || points > 1) {
        error = "that is not a number of degrees";
        return false;
    }
    const double size = std::strtod(s.substr(from, at - from).c_str(), nullptr);
    if (!letter) {                                       // the letter may come after the number
        size_t after = at;
        skip_spaces(s, after);
        if (after < s.size() && is_direction(s[after])) {
            letter = (char)std::toupper((unsigned char)s[after]);
            at = after + 1;
        }
    }
    if (letter && sign) {
        error = "use a letter or a sign, not both";
        return false;
    }
    n.letter = letter;
    n.value = (sign == '-' || letter == 'S' || letter == 'W') ? -size : size;
    return true;
}

bool is_latitude_letter(char c) { return c == 'N' || c == 'S'; }

bool in_range(double value, bool latitude, std::string& error) {
    const double limit = latitude ? 90.0 : 180.0;
    if (std::fabs(value) <= limit) return true;
    error = latitude ? "latitude is -90 to 90" : "longitude is -180 to 180";
    return false;
}

}  // namespace

bool looks_like_coordinates(const std::string& text) {
    size_t at = 0;
    skip_spaces(text, at);
    if (at < text.size() && is_direction(text[at])) {
        at++;
        skip_spaces(text, at);
    }
    return at < text.size() && (is_digit(text[at]) || text[at] == '-' || text[at] == '+' || text[at] == '.');
}

bool parse_degrees(const std::string& text, bool latitude, double& out, std::string& error) {
    size_t at = 0;
    Number n;
    if (!read_number(text, at, n, error)) return false;
    skip_spaces(text, at);
    if (at != text.size()) {
        error = "one number of degrees only";
        return false;
    }
    if (n.letter && is_latitude_letter(n.letter) != latitude) {
        error = latitude ? "latitude takes N or S" : "longitude takes E or W";
        return false;
    }
    if (!in_range(n.value, latitude, error)) return false;
    out = n.value;
    return true;
}

bool parse_lat_lon(const std::string& text, GeoPoint& out, std::string& error) {
    size_t at = 0;
    Number first, second;
    if (!read_number(text, at, first, error)) return false;
    // a space, a comma or a letter has to stand between the two
    const size_t end_of_first = at;
    skip_spaces(text, at);
    bool separated = at > end_of_first || first.letter != 0;
    if (at < text.size() && text[at] == ',') {
        at++;
        separated = true;
    }
    skip_spaces(text, at);
    if (at == text.size()) {
        error = "two numbers: latitude, then longitude";
        return false;
    }
    if (!separated && !is_direction(text[at])) {
        error = "put a space or a comma between the two";
        return false;
    }
    if (!read_number(text, at, second, error)) return false;
    skip_spaces(text, at);
    if (at != text.size()) {
        error = "two numbers only: latitude, then longitude";
        return false;
    }

    bool swapped = false;                               // is the first one the longitude?
    if (first.letter) swapped = !is_latitude_letter(first.letter);
    else if (second.letter) swapped = is_latitude_letter(second.letter);
    if (first.letter && second.letter && is_latitude_letter(first.letter) == is_latitude_letter(second.letter)) {
        error = "one latitude (N or S) and one longitude (E or W)";
        return false;
    }
    const double lat = swapped ? second.value : first.value, lon = swapped ? first.value : second.value;
    if (!in_range(lat, true, error) || !in_range(lon, false, error)) return false;
    out = GeoPoint{lat, lon};
    return true;
}

}  // namespace vtw
