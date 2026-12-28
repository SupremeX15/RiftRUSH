#include "PowerUp.h"
#include "Utils.h"

namespace rr {

PowerUpManager::PowerUpManager() { reset(); }

void PowerUpManager::reset() {
    timers_.fill(0.0f);
    shieldActive_ = false;
    shieldPulse_ = 0.0f;
}

float PowerUpManager::BaseDuration(PowerUpType type) {
    switch (type) {
        case PowerUpType::Magnet: return 8.0f;
        case PowerUpType::Shield: return 0.0f;         // lasts until one hit is absorbed
        case PowerUpType::SpeedBoost: return 5.5f;
        case PowerUpType::EnergyRecharge: return 0.0f; // instant
        case PowerUpType::ScoreMultiplier: return 10.0f;
        default: return 0.0f;
    }
}

void PowerUpManager::activate(PowerUpType type) {
    switch (type) {
        case PowerUpType::Shield:
            shieldActive_ = true;
            shieldPulse_ = 1.0f;
            break;
        case PowerUpType::EnergyRecharge:
            break; // handled by the game's energy system
        default: {
            const size_t idx = static_cast<size_t>(type);
            if (idx < timers_.size()) timers_[idx] = std::max(timers_[idx], BaseDuration(type));
            break;
        }
    }
}

void PowerUpManager::update(float dt) {
    for (float& t : timers_) t = std::max(0.0f, t - dt);
    shieldPulse_ = std::max(0.0f, shieldPulse_ - dt * 2.2f);
}

bool PowerUpManager::consumeShield() {
    if (!shieldActive_) return false;
    shieldActive_ = false;
    shieldPulse_ = 1.0f;
    return true;
}

float PowerUpManager::timer(PowerUpType type) const {
    const size_t idx = static_cast<size_t>(type);
    if (idx >= timers_.size()) return 0.0f;
    if (type == PowerUpType::Shield) return shieldActive_ ? 1.0f : 0.0f;
    return timers_[idx];
}

float PowerUpManager::duration(PowerUpType type) const {
    if (type == PowerUpType::Shield) return 1.0f;
    return BaseDuration(type);
}

float PowerUpManager::fraction(PowerUpType type) const {
    const float d = duration(type);
    return d > 0.0f ? Clamp01(timer(type) / d) : 0.0f;
}

} // namespace rr
