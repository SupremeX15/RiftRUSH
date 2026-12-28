#pragma once
#include "Constants.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace rr {

template <typename T>
inline T ClampT(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float Clamp01(float v) { return ClampT(v, 0.0f, 1.0f); }
inline float SmoothStep(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }
inline float EaseOutCubic(float t) { t = 1.0f - Clamp01(t); return 1.0f - t * t * t; }
inline float EaseInCubic(float t) { t = Clamp01(t); return t * t * t; }
inline float EaseOutBack(float t) { t = Clamp01(t); float c1 = 1.70158f, c3 = c1 + 1.0f; float u = t - 1.0f; return 1.0f + c3 * u * u * u + c1 * u * u; }
inline float EaseOutQuad(float t) { t = 1.0f - Clamp01(t); return 1.0f - t * t; }
inline float Damp(float current, float target, float rate, float dt) { return Lerp(current, target, 1.0f - std::exp(-rate * dt)); }
inline float Pulse(float t, float speed) { return 0.5f + 0.5f * std::sin(t * speed); }

// Improved Perlin-free value noise helpers are unnecessary; simple hash-based RNG helpers are used for visuals.
inline float Hash01(unsigned int n) {
    n = (n << 13u) ^ n;
    n = n * (n * n * 15731u + 789221u) + 1376312589u;
    return static_cast<float>(n & 0x7fffffffu) / 2147483647.0f;
}

std::string FormatInt(int value);       // 12345 -> "12,345"
std::string FormatMeters(float meters); // 1234.5 -> "1,234 m"
std::string FormatTime(float seconds);  // 83.2 -> "01:23.2" style "01:23"
std::string Uppercase(std::string s);
std::string Trim(const std::string& s);
std::string FloatToStr(float v, int decimals = 2);
float StrToFloat(const std::string& s, float fallback = 0.0f);
int StrToInt(const std::string& s, int fallback = 0);

} // namespace rr
