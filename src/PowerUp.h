#pragma once
#include "Types.h"
#include <algorithm>
#include <array>

namespace rr {

// Owns active temporary abilities and the one-hit shield.
class PowerUpManager {
public:
    PowerUpManager();
    void reset();
    void activate(PowerUpType type);
    void update(float dt);

    bool hasShield() const { return shieldActive_; }
    bool consumeShield(); // returns true if a shield absorbed the hit
    bool magnetActive() const { return timer(PowerUpType::Magnet) > 0.0f; }
    bool speedActive() const { return timer(PowerUpType::SpeedBoost) > 0.0f; }
    bool multiplierActive() const { return timer(PowerUpType::ScoreMultiplier) > 0.0f; }
    int scoreMultiplier() const { return multiplierActive() ? 2 : 1; }
    float speedMultiplier() const { return speedActive() ? 1.30f : 1.0f; }

    float timer(PowerUpType type) const;
    float fraction(PowerUpType type) const;
    float duration(PowerUpType type) const;
    float shieldPulse() const { return shieldPulse_; }
    void addShieldPulse(float v) { shieldPulse_ = std::max(shieldPulse_, v); }

    static float BaseDuration(PowerUpType type);

private:
    std::array<float, static_cast<size_t>(PowerUpType::Count)> timers_{};
    bool shieldActive_ = false;
    float shieldPulse_ = 0.0f;
};

} // namespace rr
