#include "Utils.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace rr {

unsigned char ClampByte(float v) {
    return static_cast<unsigned char>(ClampT(v, 0.0f, 255.0f));
}

Color LerpColor(Color a, Color b, float t) {
    t = Clamp01(t);
    return Color{ClampByte(a.r + (b.r - a.r) * t), ClampByte(a.g + (b.g - a.g) * t),
                 ClampByte(a.b + (b.b - a.b) * t), ClampByte(a.a + (b.a - a.a) * t)};
}

Color ScaleColor(Color c, float mul) {
    return Color{ClampByte(c.r * mul), ClampByte(c.g * mul), ClampByte(c.b * mul), c.a};
}

std::string FormatInt(int value) {
    std::string digits = std::to_string(value < 0 ? -(long long)value : (long long)value);
    std::string out;
    int count = 0;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
        out.push_back(digits[static_cast<size_t>(i)]);
        if (++count % 3 == 0 && i > 0) out.push_back(',');
    }
    if (value < 0) out.push_back('-');
    std::reverse(out.begin(), out.end());
    return out;
}

std::string FormatMeters(float meters) {
    return FormatInt(static_cast<int>(meters)) + " m";
}

std::string FormatTime(float seconds) {
    int total = static_cast<int>(seconds);
    int mins = total / 60;
    int secs = total % 60;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", mins, secs);
    return buf;
}

std::string Uppercase(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string FloatToStr(float v, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, v);
    return buf;
}

float StrToFloat(const std::string& s, float fallback) {
    try { return std::stof(s); } catch (...) { return fallback; }
}

int StrToInt(const std::string& s, int fallback) {
    try { return std::stoi(s); } catch (...) { return fallback; }
}

} // namespace rr
