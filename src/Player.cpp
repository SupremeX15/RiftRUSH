#include "Player.h"
#include "Utils.h"

namespace rr {

Player::Player() {
    reset();
}

void Player::reset() {
    lanePos_ = 0.0f;
    laneFrom_ = 0.0f;
    targetLane_ = 0;
    previousLane_ = 0;
    laneT_ = 1.0f;
    laneSwitchTimer_ = 10.0f;
    jumpOffset_ = 0.0f;
    velY_ = 0.0f;
    grounded_ = true;
    coyoteTimer_ = 0.0f;
    jumpBuffer_ = 0.0f;
    jumpHeld_ = false;
    fastFall_ = false;
    sliding_ = false;
    slideTimer_ = 0.0f;
    dashing_ = false;
    dashTimer_ = 0.0f;
    dashOffset_ = 0.0f;
    dashCooldown_ = 0.0f;
    returning_ = false;
    invulnExtra_ = 0.0f;
    animTime_ = 0.0f;
    runPhase_ = 0.0f;
    landSquash_ = 0.0f;
}

int Player::currentLane() const {
    if (laneT_ >= 1.0f) return ClampT(targetLane_, 0, LANE_COUNT - 1);
    return ClampT(static_cast<int>(std::floor(lanePos_ + 0.5f)), 0, LANE_COUNT - 1);
}

float Player::worldX() const {
    float base = 0.0f;
    if (lanePos_ <= 1.0f) base = Lerp(LANE_PLAYER_X[0], LANE_PLAYER_X[1], Clamp01(lanePos_));
    else base = Lerp(LANE_PLAYER_X[1], LANE_PLAYER_X[2], Clamp01(lanePos_ - 1.0f));
    return base + dashOffset_;
}

float Player::groundLineY() const {
    if (lanePos_ <= 1.0f) return Lerp(LANE_GROUND[0], LANE_GROUND[1], Clamp01(lanePos_));
    return Lerp(LANE_GROUND[1], LANE_GROUND[2], Clamp01(lanePos_ - 1.0f));
}

float Player::scale() const {
    if (lanePos_ <= 1.0f) return Lerp(LANE_SCALE[0], LANE_SCALE[1], Clamp01(lanePos_));
    return Lerp(LANE_SCALE[1], LANE_SCALE[2], Clamp01(lanePos_ - 1.0f));
}

Vector2 Player::feet() const {
    return {worldX(), groundLineY() - jumpOffsetPx()};
}

Vector2 Player::center() const {
    const Rectangle r = hitbox();
    return {r.x + r.width * 0.5f, r.y + r.height * 0.5f};
}

Rectangle Player::hitbox() const {
    const int lane = currentLane();
    const float s = LANE_SCALE[lane];
    const float h = (sliding_ && grounded_ ? SLIDE_HEIGHT : STAND_HEIGHT) * s;
    const float w = HITBOX_WIDTH * s;
    const float cx = worldX();
    const float bottom = LANE_GROUND[lane] - jumpOffset_ * s;
    return {cx - w * 0.5f, bottom - h, w, h};
}

int Player::pose() const {
    if (sliding_ && grounded_) return static_cast<int>(RunnerPose::Slide);
    if (!grounded_) return static_cast<int>(velY_ > -120.0f ? RunnerPose::Jump : RunnerPose::Fall);
    return static_cast<int>(RunnerPose::Run);
}

PlayerEvents Player::update(float dt, const PlayerInput& in, float worldSpeed) {
    PlayerEvents ev;
    dt = ClampT(dt, 0.0f, 0.05f);
    animTime_ += dt;
    laneSwitchTimer_ += dt;
    dashCooldown_ = std::max(0.0f, dashCooldown_ - dt);
    invulnExtra_ = std::max(0.0f, invulnExtra_ - dt);

    // ---- buffered jump + coyote time ----
    jumpBuffer_ = std::max(0.0f, jumpBuffer_ - dt);
    if (in.jumpPressed) jumpBuffer_ = 0.12f;
    if (grounded_) coyoteTimer_ = 0.09f;
    else coyoteTimer_ = std::max(0.0f, coyoteTimer_ - dt);

    // ---- lane movement (allows re-steering mid-transition) ----
    if (in.laneDelta != 0) {
        const int dir = ClampT(in.laneDelta, -1, 1);
        const int newTarget = ClampT(targetLane_ + dir, 0, LANE_COUNT - 1);
        if (newTarget != targetLane_) {
            previousLane_ = currentLane();
            laneFrom_ = lanePos_;
            targetLane_ = newTarget;
            laneT_ = 0.0f;
            laneSwitchTimer_ = 0.0f;
            ev.laneChanged = true;
        }
    }
    if (laneT_ < 1.0f) {
        laneT_ = std::min(1.0f, laneT_ + dt / LANE_MOVE_TIME);
        lanePos_ = Lerp(laneFrom_, static_cast<float>(targetLane_), SmoothStep(laneT_));
        if (laneT_ >= 1.0f) { lanePos_ = static_cast<float>(targetLane_); }
    }

    // ---- slide state ----
    if (sliding_) {
        slideTimer_ += dt;
        const bool released = slideTimer_ > 0.30f && !in.slideHeld;
        const bool expired = slideTimer_ > 1.30f;
        if (released || expired) sliding_ = false;
    }
    if (in.slidePressed && grounded_ && !sliding_) {
        sliding_ = true;
        slideTimer_ = 0.0f;
        ev.slideStarted = true;
    }
    // Jumping cancels a slide; the buffered jump below triggers immediately.
    if (in.jumpPressed && sliding_) sliding_ = false;

    // ---- dash ----
    if (in.dashPressed && dashCooldown_ <= 0.0f && !dashing_) {
        dashing_ = true;
        returning_ = false;
        dashTimer_ = 0.0f;
        dashCooldown_ = DASH_COOLDOWN;
        ev.dashStarted = true;
    }
    if (dashing_) {
        dashTimer_ += dt;
        const float k = Clamp01(dashTimer_ / DASH_DURATION);
        dashOffset_ = DASH_DISTANCE * EaseOutCubic(k);
        if (k >= 1.0f) {
            dashing_ = false;
            returning_ = true;
            invulnExtra_ = std::max(invulnExtra_, 0.05f);
            dashCooldown_ = std::max(dashCooldown_, DASH_COOLDOWN);
        }
    } else if (returning_) {
        dashOffset_ = Damp(dashOffset_, 0.0f, 11.0f, dt);
        if (dashOffset_ < 0.8f) { dashOffset_ = 0.0f; returning_ = false; }
    }

    // ---- jump start ----
    if (jumpBuffer_ > 0.0f && (grounded_ || coyoteTimer_ > 0.0f)) {
        sliding_ = false;
        grounded_ = false;
        coyoteTimer_ = 0.0f;
        jumpBuffer_ = 0.0f;
        velY_ = JUMP_VELOCITY;
        jumpOffset_ = std::max(jumpOffset_, 0.01f);
        jumpHeld_ = true; // hold state is refreshed below so synthetic single-frame presses still jump
        ev.jumped = true;
    }
    if (!in.jumpHeld && !in.jumpPressed) jumpHeld_ = false;
    else if (in.jumpHeld) jumpHeld_ = true;

    // ---- vertical integration ----
    if (!grounded_) {
        fastFall_ = in.slideHeld;
        if (!jumpHeld_ && velY_ > JUMP_CUT_VELOCITY) velY_ = JUMP_CUT_VELOCITY;
        const float g = GRAVITY * (fastFall_ ? 2.35f : 1.0f);
        velY_ -= g * dt;
        jumpOffset_ += velY_ * dt;
        if (jumpOffset_ <= 0.0f && velY_ < 0.0f) {
            jumpOffset_ = 0.0f;
            velY_ = 0.0f;
            grounded_ = true;
            fastFall_ = false;
            landSquash_ = 1.0f;
            ev.landed = true;
            if (in.slideHeld) {
                sliding_ = true;
                slideTimer_ = 0.0f;
                ev.slideStarted = true;
            }
        }
    }

    // ---- animation phase ----
    if (grounded_ && !sliding_) {
        runPhase_ += dt * (9.5f + Clamp01((worldSpeed - 520.0f) / 660.0f) * 7.0f);
    } else if (grounded_ && sliding_) {
        runPhase_ += dt * 3.5f;
    } else {
        runPhase_ += dt * 5.0f;
    }
    landSquash_ = Damp(landSquash_, 0.0f, 12.0f, dt);
    return ev;
}

void Player::draw(const AssetManager& assets, const CharacterDef& character, const RunnerVisuals& visuals,
                  float dimBlend, float time) const {
    const float s = scale();
    const float gx = worldX();
    const float gy = groundLineY();
    const float jumpPx = jumpOffsetPx();
    const float jumpK = Clamp01(jumpOffset_ / 140.0f);
    const RunnerPose p = static_cast<RunnerPose>(pose());
    const Vector2 feetPos{gx, gy - jumpPx};

    // Ground shadow (stays on the runway, shrinks while airborne).
    Color shadowCol{2, 3, 12, static_cast<unsigned char>(140 - 70 * jumpK)};
    DrawEllipse(static_cast<int>(gx), static_cast<int>(gy + 5.0f), 27.0f * s * (1.0f - 0.35f * jumpK), 7.5f * s * (1.0f - 0.25f * jumpK), shadowCol);

    // Motion ghosts during dash / boost.
    if (dashing_ || visuals.speedActive) {
        DrawRunner(assets, character, {gx - 30.0f * s, feetPos.y}, s, runPhase_, p, dimBlend, 0.17f);
        DrawRunner(assets, character, {gx - 62.0f * s, feetPos.y}, s, runPhase_, p, dimBlend, 0.09f);
        if (dashing_) {
            DrawRunner(assets, character, {gx - 96.0f * s, feetPos.y}, s, runPhase_, p, dimBlend, 0.05f);
        }
    }

    float alpha = 1.0f;
    if (invulnExtra_ > 0.0f && !dashing_) alpha = 0.70f + 0.30f * (0.5f + 0.5f * std::sin(animTime_ * 46.0f));

    DrawRunner(assets, character, feetPos, s, runPhase_, p, dimBlend, alpha);
    DrawRunnerEffects(assets, character, feetPos, s, runPhase_, p, dimBlend, visuals, time);
}

void Player::debugPlace(float lanePos, float jumpOffset, bool grounded) {
    lanePos_ = ClampT(lanePos, 0.0f, 2.0f);
    laneFrom_ = lanePos_;
    targetLane_ = ClampT(static_cast<int>(std::floor(lanePos_ + 0.5f)), 0, 2);
    laneT_ = 1.0f;
    previousLane_ = targetLane_;
    laneSwitchTimer_ = 10.0f;
    jumpOffset_ = std::max(0.0f, jumpOffset);
    grounded_ = grounded;
    velY_ = grounded ? 0.0f : -50.0f;
    sliding_ = false;
    dashing_ = false;
    returning_ = false;
    dashOffset_ = 0.0f;
    dashCooldown_ = 0.0f;
    invulnExtra_ = 0.0f;
    // An airborne placement simulates the start of a fall, so the coyote window is open.
    coyoteTimer_ = 0.09f;
    jumpBuffer_ = 0.0f;
    jumpHeld_ = false;
    fastFall_ = false;
}

} // namespace rr
