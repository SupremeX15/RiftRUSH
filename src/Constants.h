#pragma once
#include "raylib.h"

namespace rr {

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;
constexpr int LANE_COUNT = 3;
constexpr int HIGHSCORE_COUNT = 5;
constexpr int CHARACTER_COUNT = 4;
constexpr int MISSION_COUNT = 3;
constexpr int ACHIEVEMENT_COUNT = 10;
constexpr int ENV_COUNT = 4;

// Pseudo-perspective runways. Index 0 = near (front), 2 = far (back).
constexpr float LANE_GROUND[LANE_COUNT] = {614.0f, 528.0f, 452.0f};
constexpr float LANE_PLAYER_X[LANE_COUNT] = {238.0f, 274.0f, 308.0f};
constexpr float LANE_SCALE[LANE_COUNT] = {1.0f, 0.88f, 0.78f};

constexpr float SPAWN_X = 1380.0f;
constexpr float DESPAWN_X = -220.0f;
constexpr float METERS_PER_PIXEL = 0.05f;      // 20 px = 1 metre
constexpr float BASE_SPEED = 560.0f;           // px / second at run start
constexpr float MAX_SPEED = 1180.0f;
constexpr float SHIFT_COST = 20.0f;
constexpr float SHIFT_REGEN = 6.0f;            // per second
constexpr float SHIFT_MAX = 100.0f;
constexpr float ENV_DISTANCE_METERS = 450.0f;  // biome change interval

// Global timing / transition constants
constexpr float SCREEN_FADE_TIME = 0.28f;
constexpr float TIER_UNLOCK_METERS[ENV_COUNT] = {0.0f, 350.0f, 1100.0f, 2200.0f};

inline Color WithAlpha(Color c, unsigned char a) { c.a = a; return c; }

Color LerpColor(Color a, Color b, float t);
Color ScaleColor(Color c, float mul);

// Shared UI palette
namespace Pal {
constexpr Color Ink      = {7, 9, 26, 255};
constexpr Color Panel    = {12, 18, 44, 235};
constexpr Color PanelHi  = {20, 30, 70, 245};
constexpr Color Cyan     = {62, 230, 255, 255};
constexpr Color Blue     = {76, 132, 255, 255};
constexpr Color Magenta  = {255, 91, 205, 255};
constexpr Color Violet   = {162, 107, 255, 255};
constexpr Color Gold     = {255, 214, 92, 255};
constexpr Color Green    = {92, 255, 168, 255};
constexpr Color Red      = {255, 82, 99, 255};
constexpr Color Orange   = {255, 145, 66, 255};
constexpr Color White    = {238, 246, 255, 255};
constexpr Color Muted    = {145, 163, 205, 255};
constexpr Color Dim      = {78, 94, 140, 255};
}

} // namespace rr
