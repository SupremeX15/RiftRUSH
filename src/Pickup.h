#pragma once
#include "AssetManager.h"
#include "Types.h"

namespace rr {

struct Pickup {
    PickupType type = PickupType::Coin;
    PowerUpType power = PowerUpType::Magnet;
    int lane = 0;
    int dimMask = DIM_BOTH;
    float x = 0.0f;       // center x, screen space
    float y = 0.0f;       // used while magnetized
    float height = 62.0f; // local hover height for the lane-anchored pose
    float phase = 0.0f;
    bool magnetized = false;
    bool activeIn(int dimensionBit) const { return (dimMask & dimensionBit) != 0; }
};

Vector2 PickupPosition(const Pickup& p);
float PickupRadius(const Pickup& p); // scaled screen radius
float PickupVisibility(int dimMask, float shiftBlend);
void DrawPickup(const AssetManager& assets, const Pickup& p, const EnvDef& env, float shiftBlend, float time, float alpha);
const char* PowerUpShortLabel(PowerUpType type);

} // namespace rr
