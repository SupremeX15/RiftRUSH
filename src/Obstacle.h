#pragma once
#include "AssetManager.h"
#include "Types.h"

namespace rr {

struct ObstacleSpec {
    float hitWidth;     // local (unscaled) units
    float hitHeight;
    float bottomOffset; // gap below the hitbox (slide-under hazards use ~44)
    float visualWidth;
};

const ObstacleSpec& GetObstacleSpec(ObstacleType type);

struct Obstacle {
    ObstacleType type = ObstacleType::LowBarrier;
    int lane = 0;
    int dimMask = DIM_BOTH; // bit 0 normal, bit 1 shadow
    float x = 0.0f;         // center x, screen space
    float phase = 0.0f;     // per-object animation seed
    int tag = 0;            // 0 = procedural hazard, >0 = guided-tutorial step marker
    bool resolved = false;  // near-miss already evaluated
    bool activeIn(int dimensionBit) const { return (dimMask & dimensionBit) != 0; }
};

// Collision/hit box in screen space for the obstacle's lane.
Rectangle ObstacleHitbox(const Obstacle& o);
// How visible the obstacle should be given the current shift blend (0 normal .. 1 shadow).
float ObstacleVisibility(int dimMask, float shiftBlend);

// Draws one obstacle in the given environment + shift blend. alpha fades it during transitions.
void DrawObstacle(const AssetManager& assets, const Obstacle& o, const EnvDef& env, float shiftBlend,
                  float time, float alpha);

} // namespace rr
