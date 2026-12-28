#include "RealityShift.h"
#include "Utils.h"
#include <cmath>

namespace rr {

RealityShift::RealityShift() { reset(); }

void RealityShift::reset() {
    dimension_ = Dimension::Normal;
    energy_ = MAX_ENERGY;
    blend_ = 0.0f;
    blendFrom_ = 0.0f;
    blendTo_ = 0.0f;
    transitionT_ = 1.0f;
    cooldown_ = 0.0f;
    regenDelay_ = 0.0f;
    deniedFlash_ = 0.0f;
    consumeFlash_ = 0.0f;
}

void RealityShift::update(float dt) {
    dt = std::max(0.0f, dt);
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    deniedFlash_ = std::max(0.0f, deniedFlash_ - dt * 3.2f);
    consumeFlash_ = std::max(0.0f, consumeFlash_ - dt * 3.6f);

    // Energy waits out the short post-shift delay, then regenerates for whatever time remains.
    float regenTime = dt;
    if (regenDelay_ > 0.0f) {
        const float used = std::min(regenDelay_, dt);
        regenDelay_ -= used;
        regenTime -= used;
    }
    if (regenTime > 0.0f) energy_ = std::min(MAX_ENERGY, energy_ + REGEN_PER_SECOND * regenTime);

    if (transitionT_ < 1.0f) {
        transitionT_ = std::min(1.0f, transitionT_ + dt / TRANSITION_TIME);
        blend_ = Lerp(blendFrom_, blendTo_, SmoothStep(transitionT_));
        if (transitionT_ >= 1.0f) blend_ = blendTo_;
    } else {
        blend_ = blendTo_;
    }
}

float RealityShift::transitionKick() const {
    if (transitionT_ >= 1.0f) return 0.0f;
    return std::sin(PI * Clamp01(transitionT_));
}

ShiftFailure RealityShift::checkReady() const {
    if (cooldown_ > 0.0f) return ShiftFailure::Cooldown;
    if (energy_ < SHIFT_COST) return ShiftFailure::NoEnergy;
    return ShiftFailure::None;
}

void RealityShift::commitShift() {
    energy_ = std::max(0.0f, energy_ - SHIFT_COST);
    dimension_ = (dimension_ == Dimension::Normal) ? Dimension::Shadow : Dimension::Normal;
    blendFrom_ = blend_;
    blendTo_ = targetBlend();
    transitionT_ = 0.0f;
    cooldown_ = SHIFT_COOLDOWN;
    regenDelay_ = 0.35f;
    consumeFlash_ = 1.0f;
}

void RealityShift::triggerDenied() {
    deniedFlash_ = 1.0f;
}

void RealityShift::addEnergy(float amount) {
    energy_ = ClampT(energy_ + amount, 0.0f, MAX_ENERGY);
}

} // namespace rr
