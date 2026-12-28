#pragma once
#include "Types.h"
#include "Utils.h"

namespace rr {

enum class ShiftFailure { None, Cooldown, NoEnergy, Blocked };

// Reality Shift resource + state machine:
//  * dimensions are authoritative immediately on a successful shift
//  * blend() animates smoothly from 0 (Normal) to 1 (Shadow) for all rendering/audio layers
//  * shifting costs energy, which regenerates over time and through fragments/recharge pickups
class RealityShift {
public:
    RealityShift();

    void reset();
    void update(float dt);

    ShiftFailure checkReady() const;
    void commitShift();       // consumes energy, toggles dimension, starts transition + cooldown
    void triggerDenied();     // UI/audio feedback for a rejected shift
    void addEnergy(float amount);

    Dimension dimension() const { return dimension_; }
    int dimensionBit() const { return dimension_ == Dimension::Normal ? DIM_NORMAL : DIM_SHADOW; }
    int dimensionIndex() const { return dimension_ == Dimension::Normal ? 0 : 1; }
    float energy() const { return energy_; }
    float energyFraction() const { return energy_ / MAX_ENERGY; }
    bool canAfford() const { return energy_ >= SHIFT_COST; }

    float blend() const { return blend_; }
    float targetBlend() const { return dimension_ == Dimension::Normal ? 0.0f : 1.0f; }
    bool transitioning() const { return transitionT_ < 1.0f; }
    float transitionKick() const;   // bell curve 0..1 during the shift animation
    float cooldownFraction() const { return Clamp01(cooldown_ / SHIFT_COOLDOWN); }
    float deniedFlash() const { return deniedFlash_; }
    float consumeFlash() const { return consumeFlash_; }

    static constexpr float MAX_ENERGY = 100.0f;
    static constexpr float SHIFT_COST = 20.0f;
    static constexpr float REGEN_PER_SECOND = 6.0f;
    static constexpr float TRANSITION_TIME = 0.33f;
    static constexpr float SHIFT_COOLDOWN = 0.30f;

private:
    Dimension dimension_ = Dimension::Normal;
    float energy_ = MAX_ENERGY;
    float blend_ = 0.0f;
    float blendFrom_ = 0.0f;
    float blendTo_ = 0.0f;
    float transitionT_ = 1.0f;
    float cooldown_ = 0.0f;
    float regenDelay_ = 0.0f;
    float deniedFlash_ = 0.0f;
    float consumeFlash_ = 0.0f;
};

} // namespace rr
