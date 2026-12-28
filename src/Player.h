#pragma once
#include "CharacterArt.h"
#include "Utils.h"

namespace rr {

struct PlayerInput {
    bool jumpPressed = false;
    bool jumpHeld = false;
    bool slidePressed = false;
    bool slideHeld = false;
    bool dashPressed = false;
    int laneDelta = 0;
};

struct PlayerEvents {
    bool jumped = false;
    bool landed = false;
    bool slideStarted = false;
    bool dashStarted = false;
    bool laneChanged = false;
};

// Responsive runner controller: lane interpolation, buffered/coyote jumps, variable jump height,
// held slides, fast-fall, and a short invulnerable dash on a cooldown.
class Player {
public:
    Player();

    void reset();
    PlayerEvents update(float dt, const PlayerInput& input, float worldSpeed);
    PlayerEvents updateWithEvents(float dt, const PlayerInput& input, float worldSpeed) { return update(dt, input, worldSpeed); }

    void draw(const AssetManager& assets, const CharacterDef& character, const RunnerVisuals& visuals,
              float dimBlend, float time) const;

    // --- state queries ---
    float lanePosition() const { return lanePos_; }
    int currentLane() const;
    int previousLane() const { return previousLane_; }
    int targetLane() const { return targetLane_; }
    float laneSwitchTimer() const { return laneSwitchTimer_; }
    bool laneMoving() const { return laneT_ < 1.0f; }
    bool grounded() const { return grounded_; }
    bool sliding() const { return sliding_; }
    bool dashing() const { return dashing_; }
    bool invulnerable() const { return dashing_ || invulnExtra_ > 0.0f; }
    bool dashReady() const { return dashCooldown_ <= 0.0f && !dashing_; }
    float dashCooldownFraction() const { return Clamp01(dashCooldown_ / DASH_COOLDOWN); }
    float jumpOffset() const { return jumpOffset_; }
    float velocityY() const { return velY_; }
    float worldX() const;
    float groundLineY() const;
    float scale() const;
    float jumpOffsetPx() const { return jumpOffset_ * scale(); }
    float dashOffset() const { return dashOffset_; }
    Vector2 feet() const;
    Vector2 center() const;
    Rectangle hitbox() const;
    int pose() const;
    float runPhase() const { return runPhase_; }

    void grantInvulnerability(float seconds) { invulnExtra_ = std::max(invulnExtra_, seconds); }
    // Testing hooks
    void debugPlace(float lanePos, float jumpOffset, bool grounded);

    static constexpr float LANE_MOVE_TIME = 0.115f;
    static constexpr float JUMP_VELOCITY = 980.0f;
    static constexpr float GRAVITY = 3600.0f;
    static constexpr float JUMP_CUT_VELOCITY = 520.0f;
    static constexpr float DASH_DURATION = 0.26f;
    static constexpr float DASH_DISTANCE = 168.0f;
    static constexpr float DASH_COOLDOWN = 1.65f;
    static constexpr float SLIDE_HEIGHT = 34.0f;
    static constexpr float STAND_HEIGHT = 68.0f;
    static constexpr float HITBOX_WIDTH = 30.0f;

private:
    float lanePos_ = 0.0f;
    float laneFrom_ = 0.0f;
    int targetLane_ = 0;
    int previousLane_ = 0;
    float laneT_ = 1.0f;
    float laneSwitchTimer_ = 10.0f;

    float jumpOffset_ = 0.0f;
    float velY_ = 0.0f;
    bool grounded_ = true;
    float coyoteTimer_ = 0.0f;
    float jumpBuffer_ = 0.0f;
    bool jumpHeld_ = false;
    bool fastFall_ = false;

    bool sliding_ = false;
    float slideTimer_ = 0.0f;

    bool dashing_ = false;
    float dashTimer_ = 0.0f;
    float dashOffset_ = 0.0f;
    float dashCooldown_ = 0.0f;
    bool returning_ = false;
    float invulnExtra_ = 0.0f;

    float animTime_ = 0.0f;
    float runPhase_ = 0.0f;
    float landSquash_ = 0.0f;
};

} // namespace rr
