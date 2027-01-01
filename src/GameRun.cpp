#include "Game.h"
#include "CollisionSystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

namespace rr {

namespace {

constexpr float COMBO_WINDOW = 3.2f;
constexpr float MAGNET_RANGE = 300.0f;
constexpr float DEATH_SEQUENCE_TIME = 1.05f;
constexpr float TARGET_DISTANCE_FOR_MAX_DIFFICULTY = 1500.0f;

// Guided first-run tutorial: five hand-placed lessons spaced ~1000 px apart on the opening runway.
constexpr int TUTORIAL_STEPS = 5;
constexpr float TUTORIAL_PROMPT_DISTANCE = 820.0f; // hazard is ~1.3 s ahead when its prompt appears
constexpr float TUTORIAL_X_JUMP = 1850.0f;
constexpr float TUTORIAL_X_SLIDE = 2900.0f;
constexpr float TUTORIAL_X_LANE = 3950.0f;
constexpr float TUTORIAL_X_SHIFT = 5000.0f;
constexpr float TUTORIAL_X_DASH = 6050.0f;

struct BotEvent {
    float x = 0.0f;
    bool blocking = false;
    bool needJump = false;
    bool needSlide = false;
};

float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }

} // namespace

// ---------------------------------------------------------------------------------------------------------------
// Run lifecycle
// ---------------------------------------------------------------------------------------------------------------

void Game::startRun() {
    powerups_.reset();
    shift_.reset();
    player_.reset();
    particles_.reset();

    // First-ever run (or an explicit Replay Tutorial): drive the hand-authored lesson sequence.
    const bool tutorialWanted =
        forceTutorial_ || (!save_.tutorialDone && !opt_.tour && !opt_.autoplay && !opt_.tutorialTest);
    forceTutorial_ = false;

    // Deterministic seeds for QA drivers; varied seeds for human sessions.
    unsigned int seed = opt_.seed;
    if (opt_.tour || opt_.autoplay || opt_.tutorialTest) {
        seed = opt_.seed + static_cast<unsigned int>(sessionRuns_) * 7919u;
    } else {
        seed = static_cast<unsigned int>(std::random_device{}()) ^ (static_cast<unsigned int>(sessionRuns_) * 2654435761u) ^
               static_cast<unsigned int>(GetTime() * 1000.0);
    }
    world_.reset(seed);
    shakeSeed_ = seed | 1u;
    ++sessionRuns_;

    stats_ = RunStats{};
    speed_ = BASE_SPEED;
    difficulty_ = 0.0f;
    worldScroll_ = 0.0f;
    worldTime_ = 0.0f;
    scoreF_ = 0.0f;
    combo_ = 0;
    comboTimer_ = 0.0f;
    envIndex_ = 0;
    prevEnvIndex_ = 0;
    envFade_ = 1.0f;
    envPoolCount_ = std::max(1, SaveSystem::unlockedEnvironmentCount(save_));
    envProgress_ = 0.0f;
    tutorialActive_ = tutorialWanted;
    tutorialStep_ = 0;
    tutorialLaneWallSpawned_ = false;
    tutorialShiftWallConfigured_ = false;
    tutorialSuccessTimer_ = 0.0f;
    tutorialCompleteTimer_ = 0.0f;
    tutorialPromptVisible_ = false;
    tutorialMarkerOn_ = false;
    hintTimer_ = tutorialActive_ ? 0.0f : 6.0f;
    dead_ = false;
    deathTimer_ = 0.0f;
    trauma_ = 0.0f;
    hurtFlash_ = 0.0f;
    trailTimer_ = 0.0f;
    moteTimer_ = 0.0f;
    godMode_ = opt_.god || opt_.tour; // the screenshot tour cannot afford an early bot death; it triggers its own
    gameOverInfo_ = GameOverInfo();

    botEnabled_ = opt_.autoplay || opt_.tour || opt_.tutorialTest;
    botJumpHold_ = 0.0f;
    botSlideHold_ = 0.0f;
    botShiftTimer_ = 2.6f;
    botShiftRequest_ = false;
    tourJumpRequest_ = false;
    tourJumpHold_ = 0.0f;
    tourSlideRequest_ = false;
    tourSlideHold_ = 0.0f;
    tourLaneWish_ = -1;
    tourNearState_ = 0;
    tourDodgeDir_ = 0;
    tourDodgeTimer_ = 0.0f;

    if (tutorialActive_) setupTutorialWorld();

    state_ = State::Playing;
    ui_.beginScreen(ScreenId::Playing);
    audio_.setMusic(MusicTrack::Normal);
}

void Game::setupTutorialWorld() {
    world_.beginTutorial();
    // Step 1 (jump) / step 2 (slide): every runway is blocked so the prompted action is always required.
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        world_.addTutorialObstacle(ObstacleType::LowBarrier, TUTORIAL_X_JUMP, lane, DIM_BOTH, 1);
        world_.addTutorialObstacle(ObstacleType::LaserGate, TUTORIAL_X_SLIDE, lane, DIM_BOTH, 2);
        // Step 4 (reality shift): a wall spanning every runway; its active dimension is fixed to the
        // runner's current reality when the step begins, so shifting Reality always phases through it.
        world_.addTutorialObstacle(ObstacleType::Monolith, TUTORIAL_X_SHIFT, lane, DIM_NORMAL, 4);
    }
    // Step 3 (change runway) is injected live by updateTutorial() in whichever runway the runner occupies.
    // Step 5 (dash) has no hazard: a bonus coin line at TUTORIAL_X_DASH invites a Phase Dash.

    // Jump arc over the first barrier, on the starting runway.
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_JUMP - 46.0f, 0, DIM_BOTH, 64.0f);
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_JUMP, 0, DIM_BOTH, 112.0f);
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_JUMP + 46.0f, 0, DIM_BOTH, 64.0f);
    world_.addTutorialPickup(PickupType::EnergyFragment, TUTORIAL_X_JUMP + 260.0f, 0, DIM_BOTH);
    // Low coins through the slide.
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_SLIDE - 70.0f, 0, DIM_BOTH, 20.0f);
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_SLIDE, 0, DIM_BOTH, 20.0f);
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_SLIDE + 70.0f, 0, DIM_BOTH, 20.0f);
    // Coins on the middle runway after the monolith, inviting the lane change.
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_LANE - 60.0f, 1, DIM_BOTH);
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_LANE, 1, DIM_BOTH);
    world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_LANE + 60.0f, 1, DIM_BOTH);
    // Shadow prisms behind the rift wall, visible only after shifting Reality.
    world_.addTutorialPickup(PickupType::ShadowPrism, TUTORIAL_X_SHIFT + 110.0f, 1, DIM_SHADOW);
    world_.addTutorialPickup(PickupType::ShadowPrism, TUTORIAL_X_SHIFT + 175.0f, 1, DIM_SHADOW);
    world_.addTutorialPickup(PickupType::ShadowPrism, TUTORIAL_X_SHIFT + 240.0f, 1, DIM_SHADOW);
    // Dash bonus coins across every runway.
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_DASH - 56.0f, lane, DIM_BOTH, 58.0f);
        world_.addTutorialPickup(PickupType::Coin, TUTORIAL_X_DASH + 56.0f, lane, DIM_BOTH, 58.0f);
    }
}

void Game::updateTutorial(float dt, bool dashStarted) {
    tutorialSuccessTimer_ = std::max(0.0f, tutorialSuccessTimer_ - dt);
    tutorialCompleteTimer_ = std::max(0.0f, tutorialCompleteTimer_ - dt);
    tutorialMarkerOn_ = false;
    if (!tutorialActive_) return;

    // Runway-anchored X (ignores the temporary Phase Dash forward offset).
    const float px = player_.worldX() - player_.dashOffset();

    // ---- live setup for steps whose hazard depends on the runner's state ----
    if (tutorialStep_ == 2 && !tutorialLaneWallSpawned_) {
        tutorialLaneWallSpawned_ = true;
        const float wallLead = (TUTORIAL_X_LANE - TUTORIAL_X_SLIDE) + 50.0f;
        world_.addTutorialObstacle(ObstacleType::Monolith, px + wallLead, player_.targetLane(), DIM_BOTH, 3);
    }
    if (tutorialStep_ == 3 && !tutorialShiftWallConfigured_) {
        tutorialShiftWallConfigured_ = true;
        const int mask = shift_.dimensionBit();
        for (Obstacle& o : world_.obstacles())
            if (o.tag == 4) o.dimMask = mask;
    }
    if (tutorialStep_ >= TUTORIAL_STEPS) {
        finishTutorial(false);
        return;
    }

    const int step = tutorialStep_;
    if (step == TUTORIAL_STEPS - 1) {
        // Step 5: dash through a safe bonus coin line. No hazard - dashing when prompted (or simply
        // reaching the line) clears the tutorial.
        const float targetX = TUTORIAL_X_DASH - stats_.distanceMeters / METERS_PER_PIXEL;
        const float dx = targetX - px;
        tutorialPromptVisible_ = (dx > -40.0f && dx <= TUTORIAL_PROMPT_DISTANCE);
        if (tutorialPromptVisible_) {
            tutorialMarkerOn_ = true;
            tutorialMarkerX_ = targetX;
            const int lane = ClampT(player_.currentLane(), 0, LANE_COUNT - 1);
            tutorialMarkerY_ = LANE_GROUND[lane] - 136.0f * LANE_SCALE[lane];
        }
        if ((dashStarted && tutorialPromptVisible_) || dx < -40.0f) {
            tutorialSuccessTimer_ = 0.85f;
            audio_.play(Sfx::ComboUp, 0.9f);
            ++tutorialStep_;
            tutorialPromptVisible_ = false;
            tutorialMarkerOn_ = false;
            finishTutorial(false);
        }
        return;
    }

    const int tag = step + 1;
    bool any = false;
    bool passed = true;
    float nearestDx = 1e9f;
    int nearestLane = 0;
    for (const Obstacle& o : world_.obstacles()) {
        if (o.tag != tag) continue;
        any = true;
        const float dx = o.x - px;
        if (dx > -40.0f) {
            passed = false;
            if (dx > 0.0f && dx < nearestDx) {
                nearestDx = dx;
                nearestLane = o.lane;
            }
        }
    }
    if (!any) passed = true;

    tutorialPromptVisible_ = !passed && nearestDx <= TUTORIAL_PROMPT_DISTANCE;
    if (tutorialPromptVisible_) {
        tutorialMarkerOn_ = true;
        tutorialMarkerX_ = px + nearestDx;
        const int lane = ClampT(nearestLane, 0, LANE_COUNT - 1);
        tutorialMarkerY_ = LANE_GROUND[lane] - 148.0f * LANE_SCALE[lane];
    }
    if (passed) {
        tutorialSuccessTimer_ = 0.85f;
        audio_.play(Sfx::ComboUp, 0.9f);
        ++tutorialStep_;
        tutorialPromptVisible_ = false;
        tutorialMarkerOn_ = false;
        if (tutorialStep_ >= TUTORIAL_STEPS) finishTutorial(false);
    }
}

void Game::finishTutorial(bool skipped) {
    if (!tutorialActive_) return;
    tutorialActive_ = false;
    tutorialPromptVisible_ = false;
    tutorialMarkerOn_ = false;
    tutorialSuccessTimer_ = 0.0f;
    world_.endTutorial();
    if (!skipped) {
        tutorialCompleteTimer_ = 3.4f;
        audio_.play(Sfx::Achievement);
    }
    if (!save_.tutorialDone) {
        save_.tutorialDone = true;
        saveDirty_ = true;
        saveDelay_ = 0.15f;
    }
}

void Game::readPlayerInput(PlayerInput& in) {
    in = PlayerInput{};
    in.jumpPressed = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_SPACE);
    in.jumpHeld = IsKeyDown(KEY_W) || IsKeyDown(KEY_UP) || IsKeyDown(KEY_SPACE);
    in.slidePressed = IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN);
    in.slideHeld = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
    in.dashPressed = IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT);
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) in.laneDelta = -1;
    else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) in.laneDelta = 1;
}

// ---------------------------------------------------------------------------------------------------------------
// Autoplay / tour bot: lane planning + jump/slide timing + safe Reality Shifts
// ---------------------------------------------------------------------------------------------------------------

void Game::updateBot(float dt, PlayerInput& in) {
    in = PlayerInput{};
    botJumpHold_ = std::max(0.0f, botJumpHold_ - dt);
    botSlideHold_ = std::max(0.0f, botSlideHold_ - dt);
    if (dead_) return;

    const int dimBit = shift_.dimensionBit();
    const float px = player_.worldX();
    const float speed = std::max(1.0f, speed_);
    const float horizon = speed * 1.45f + 320.0f;
    const int cur = player_.currentLane();
    const int tgt = player_.targetLane();

    // ---- 1. optional safe Reality Shift ----
    botShiftTimer_ -= dt;
    botShiftRequest_ = false;
    if (botShiftTimer_ <= 0.0f && shift_.checkReady() == ShiftFailure::None && shift_.energy() >= 34.0f) {
        const int otherBit = (dimBit == DIM_NORMAL) ? DIM_SHADOW : DIM_NORMAL;
        bool safe = true;
        for (const Obstacle& o : world_.obstacles()) {
            if (!o.activeIn(otherBit) || o.resolved) continue;
            if (o.lane != cur && o.lane != tgt) continue;
            if (o.x > px - 120.0f && o.x < px + speed * 0.62f + 70.0f) {
                safe = false;
                break;
            }
        }
        if (safe) {
            botShiftRequest_ = true;
            botShiftTimer_ = 4.0f + 2.2f * Hash01(static_cast<unsigned int>(worldTime_ * 911.0f) + 17u);
        } else {
            botShiftTimer_ = 0.3f;
        }
    }

    // ---- 2. build per-lane threat events ----
    std::array<std::vector<BotEvent>, LANE_COUNT> ev;
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        std::vector<BotEvent>& out = ev[static_cast<size_t>(lane)];
        for (const Obstacle& o : world_.obstacles()) {
            if (o.lane != lane || !o.activeIn(dimBit) || o.resolved) continue;
            if (o.x < px - 52.0f || o.x > px + horizon) continue;
            BotEvent* found = nullptr;
            for (BotEvent& e : out) {
                if (std::fabs(e.x - o.x) < 80.0f) {
                    found = &e;
                    break;
                }
            }
            if (!found) {
                out.push_back(BotEvent{});
                found = &out.back();
                found->x = o.x;
            }
            switch (o.type) {
                case ObstacleType::LowBarrier: found->needJump = true; break;
                case ObstacleType::LaserGate:
                case ObstacleType::HoverSentry: found->needSlide = true; break;
                case ObstacleType::Monolith: found->blocking = true; break;
            }
        }
        for (BotEvent& e : out) {
            if (e.needJump && e.needSlide) e.blocking = true;
        }
        std::sort(out.begin(), out.end(), [](const BotEvent& a, const BotEvent& b) { return a.x < b.x; });
    }

    auto blockTime = [&](int lane) {
        for (const BotEvent& e : ev[static_cast<size_t>(lane)])
            if (e.blocking) return (e.x - px) / speed;
        return 99.0f;
    };
    auto firstTime = [&](int lane) {
        const auto& v = ev[static_cast<size_t>(lane)];
        return v.empty() ? 99.0f : (v.front().x - px) / speed;
    };

    // ---- 3. lane choice ----
    const float leaveWindow = 0.09f + 72.0f / speed;   // stay clear of the lane we are leaving while crossing
    const float arriveWindow = 0.15f + 76.0f / speed;  // target lane should be quiet on arrival
    const float tBlock = blockTime(tgt);
    if (!player_.laneMoving() && tBlock < 0.85f && firstTime(tgt) > leaveWindow) {
        int bestLane = tgt;
        float bestBlock = tBlock;
        for (int d = -1; d <= 1; d += 2) {
            const int l = tgt + d;
            if (l < 0 || l >= LANE_COUNT) continue;
            const float b = blockTime(l);
            const float f = firstTime(l);
            if (f < arriveWindow) continue;
            if (b > bestBlock + 0.20f) {
                bestBlock = b;
                bestLane = l;
            }
        }
        if (bestLane != tgt) in.laneDelta = (bestLane > tgt) ? 1 : -1;
    }

    // ---- 4. vertical actions for the lane we currently occupy ----
    bool wantJump = false;
    bool holdSlide = false;
    bool wantSlide = false;
    bool emergencyDash = false;
    bool fastFallNeeded = false;

    const float h = player_.jumpOffset();
    const float vy = player_.velocityY();
    const bool grounded = player_.grounded();

    for (const BotEvent& e : ev[static_cast<size_t>(cur)]) {
        const float dx = e.x - px;
        if (dx > speed * 0.62f) break;
        if (e.blocking) {
            if (dx > 0.0f && dx < speed * 0.075f + 34.0f) emergencyDash = true;
            continue;
        }
        if (e.needJump) {
            if (grounded) {
                if (dx > 4.0f && dx <= speed * 0.30f + 24.0f) wantJump = true;
            } else if (dx > 0.0f && dx < speed * 0.62f + 30.0f) {
                // Time until the hazard reaches the runner's collision span.
                const float tStart = std::max(0.0f, (dx - 46.0f) / speed);
                const float tNormal = (vy + std::sqrt(std::max(0.0f, vy * vy + 2.0f * Player::GRAVITY * h))) / Player::GRAVITY;
                // Will we still be above the barrier throughout the pass?
                const float tEnd = (dx + 46.0f) / speed;
                const float g = Player::GRAVITY;
                auto heightAt = [&](float t) { return h + vy * t - 0.5f * g * t * t; };
                const bool clearsWhileAirborne = (h > 46.0f || tStart > 0.0f) && heightAt(tStart) > 42.0f &&
                                                 heightAt(std::max(tStart, tEnd)) > 42.0f && tNormal > tEnd;
                if (!clearsWhileAirborne) {
                    // Fast-fall so we can jump again in time.
                    const float tFF = (vy + std::sqrt(std::max(0.0f, vy * vy + 2.0f * g * 2.35f * h))) / (g * 2.35f);
                    if (tFF + 0.05f <= tStart + 0.012f) {
                        fastFallNeeded = true;
                        if (tFF < 0.11f) wantJump = true; // buffered jump fires on touchdown
                    } else {
                        // Even a fast-fall gets us down too late: jump early on touchdown via buffer.
                        fastFallNeeded = true;
                        if (tFF < 0.13f) wantJump = true;
                        if (dx < speed * 0.10f + 30.0f) emergencyDash = true;
                    }
                }
            }
        }
        if (e.needSlide) {
            if (dx > 0.0f && dx <= speed * 0.30f + 30.0f) holdSlide = true;
            if (grounded && dx > 4.0f && dx <= speed * 0.17f + 22.0f) wantSlide = true;
        }
    }

    if (wantJump) {
        in.jumpPressed = true;
        botJumpHold_ = 0.30f;
    }
    if (holdSlide || fastFallNeeded) {
        in.slideHeld = true;
    }
    if (wantSlide && grounded && !player_.sliding()) {
        in.slidePressed = true;
    }
    if (botJumpHold_ > 0.0f) in.jumpHeld = true;
    if (emergencyDash && player_.dashReady() && !player_.invulnerable() && !wantJump) {
        in.dashPressed = true;
    }
}

void Game::handlePlayerEvents(const PlayerEvents& ev) {
    const CharacterDef& ch = Characters()[static_cast<size_t>(ClampT(save_.selectedCharacter, 0, CHARACTER_COUNT - 1))];
    const int lane = player_.currentLane();
    const Vector2 feet = player_.feet();
    const float groundY = LANE_GROUND[lane];
    const float s = LANE_SCALE[lane];

    if (ev.jumped) {
        audio_.play(Sfx::Jump);
        particles_.emitBurst({feet.x, groundY}, 8, LerpColor(ch.primary, Pal::White, 0.35f), 60.0f, 220.0f, 0.18f, 0.38f, 14.0f * s, 420.0f,
                             ParticleTex::Mote, 2.2f, 0.25f, false, 0.0f);
    }
    if (ev.landed) {
        audio_.play(Sfx::Land);
        particles_.emitBurst({feet.x, groundY}, 7, LerpColor(ch.primary, Pal::White, 0.2f), 50.0f, 190.0f, 0.16f, 0.34f, 13.0f * s, 300.0f,
                             ParticleTex::Mote, 2.4f, 0.2f, false, 0.0f);
        trauma_ = std::max(trauma_, 0.035f);
    }
    if (ev.slideStarted) {
        audio_.play(Sfx::Slide);
        particles_.emitDirectional({feet.x - 12.0f * s, groundY - 6.0f * s}, {-1.0f, -0.25f}, 9, LerpColor(ch.primary, Pal::White, 0.3f),
                                   90.0f, 320.0f, 0.16f, 0.36f, 15.0f * s, 0.45f, ParticleTex::Streak, false);
    }
    if (ev.dashStarted) {
        audio_.play(Sfx::Dash);
        trauma_ = std::max(trauma_, 0.20f);
        const Vector2 c = player_.center();
        particles_.emitRing(c, ch.trail, 26.0f, 160.0f, 0.3f, true);
        particles_.emitDirectional(c, {1.0f, 0.0f}, 14, ch.primary, 240.0f, 720.0f, 0.14f, 0.34f, 22.0f, 0.32f, ParticleTex::Streak, true);
        particles_.emitBurst(c, 10, LerpColor(ch.primary, Pal::White, 0.4f), 80.0f, 340.0f, 0.16f, 0.36f, 12.0f, 0.0f, ParticleTex::Spark, 2.0f,
                             1.0f, true, 6.0f);
    }
    if (ev.laneChanged) {
        audio_.play(Sfx::Hover, 0.72f);
        particles_.emitBurst({feet.x, groundY}, 5, LerpColor(ch.primary, Pal::White, 0.25f), 40.0f, 160.0f, 0.14f, 0.28f, 11.0f * s, 180.0f,
                             ParticleTex::Mote, 2.5f, 0.2f, false, 0.0f);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Reality Shift
// ---------------------------------------------------------------------------------------------------------------

void Game::tryShift() {
    if (dead_) return;
    if (shift_.checkReady() != ShiftFailure::None) {
        shift_.triggerDenied();
        audio_.play(Sfx::ShiftDenied);
        trauma_ = std::max(trauma_, 0.07f);
        return;
    }
    const int fromDim = shift_.dimensionIndex();
    shift_.commitShift();
    const int toDim = shift_.dimensionIndex();

    stats_.shifts++;
    audio_.play(Sfx::Shift);
    audio_.setMusic(toDim == 0 ? MusicTrack::Normal : MusicTrack::Shadow);
    trauma_ = std::max(trauma_, 0.38f);

    const Color cyan{62, 230, 255, 255};
    const Color rose{255, 86, 150, 255};
    const Color fromCol = fromDim == 0 ? cyan : rose;
    const Color toCol = toDim == 0 ? cyan : rose;
    Color cols[2] = {fromCol, toCol};

    const Vector2 c = player_.center();
    particles_.emitShiftBurst(c, cols, 64);
    particles_.emitRing(c, toCol, 36.0f, 430.0f, 0.55f, false);
    particles_.emitRing(c, fromCol, 80.0f, 560.0f, 0.44f, true);
    particles_.emitRing(c, toCol, 20.0f, 260.0f, 0.3f, true);
    particles_.addFloatText({c.x, c.y - 96.0f}, toDim == 1 ? "SHADOW REALM" : "NORMAL REALM", toCol, 30.0f, 1.05f);

    // A short grace period prevents an instant hit from a hazard that only exists in the destination dimension.
    player_.grantInvulnerability(0.36f);
}

// ---------------------------------------------------------------------------------------------------------------
// Pickups
// ---------------------------------------------------------------------------------------------------------------

void Game::collectPickup(Pickup& p) {
    const Color cyanColor{62, 230, 255, 255};
    const Vector2 pos = PickupPosition(p);
    const Vector2 pc = player_.center();
    const int mult = powerups_.scoreMultiplier();

    switch (p.type) {
        case PickupType::Coin: {
            stats_.coins++;
            addScore(15.0f);
            comboTimer_ = std::max(comboTimer_, 0.0f);
            const int mod = stats_.coins % 6;
            audio_.play(Sfx::Coin, 1.0f + 0.055f * static_cast<float>(mod));
            particles_.emitCoinBurst(pos, Pal::Gold, 7);
            particles_.addFloatText({pos.x, pos.y - 18.0f}, "+" + std::to_string(15 * mult), Pal::Gold, 19.0f, 0.55f);
            break;
        }
        case PickupType::EnergyFragment: {
            stats_.energyFragments++;
            shift_.addEnergy(18.0f);
            addScore(10.0f);
            audio_.play(Sfx::Energy);
            particles_.emitBurst(pos, 14, cyanColor, 90.0f, 420.0f, 0.2f, 0.48f, 15.0f, 0.0f, ParticleTex::Spark, 1.8f, 1.0f, true, 5.0f);
            particles_.emitRing(pos, cyanColor, 14.0f, 86.0f, 0.3f, true);
            particles_.addFloatText({pos.x, pos.y - 22.0f}, "+18 ENERGY", cyanColor, 21.0f, 0.7f);
            break;
        }
        case PickupType::ShadowPrism: {
            stats_.prisms++;
            shift_.addEnergy(10.0f);
            addScore(150.0f);
            audio_.play(Sfx::Prism);
            trauma_ = std::max(trauma_, 0.1f);
            const Color mag{255, 86, 205, 255};
            particles_.emitBurst(pos, 24, mag, 110.0f, 520.0f, 0.25f, 0.65f, 16.0f, 0.0f, ParticleTex::Spark, 1.7f, 1.0f, true, 6.0f);
            particles_.emitBurst(pos, 10, Pal::Violet, 70.0f, 300.0f, 0.3f, 0.7f, 16.0f, 0.0f, ParticleTex::Glow, 1.6f, 1.0f, true, 0.0f);
            particles_.emitRing(pos, mag, 20.0f, 150.0f, 0.4f, true);
            particles_.addFloatText({pos.x, pos.y - 26.0f}, "+" + std::to_string(150 * mult) + " PRISM", mag, 26.0f, 0.9f);
            break;
        }
        case PickupType::PowerUp: {
            stats_.powerups++;
            powerups_.activate(p.power);
            if (p.power == PowerUpType::EnergyRecharge) shift_.addEnergy(RealityShift::MAX_ENERGY);
            if (p.power == PowerUpType::Shield) powerups_.addShieldPulse(1.0f);
            addScore(50.0f);
            audio_.play(Sfx::PowerUp);
            const PowerUpIconInfo info = PowerUpInfo(p.power);
            trauma_ = std::max(trauma_, 0.16f);
            particles_.emitBurst(pos, 26, info.color, 120.0f, 560.0f, 0.25f, 0.6f, 17.0f, 0.0f, ParticleTex::Spark, 1.7f, 1.0f, true, 7.0f);
            particles_.emitRing(pos, info.color, 24.0f, 220.0f, 0.42f, true);
            particles_.emitRing(pc, info.color, 30.0f, 180.0f, 0.36f, false);
            particles_.addFloatText({pc.x, pc.y - 92.0f}, std::string(info.name) + (p.power == PowerUpType::EnergyRecharge ? " // FULL" : ""),
                                    info.color, 28.0f, 1.1f);
            if (p.power == PowerUpType::SpeedBoost) {
                particles_.emitDirectional(pc, {-1.0f, 0.0f}, 16, info.color, 240.0f, 720.0f, 0.2f, 0.4f, 20.0f, 0.3f, ParticleTex::Streak, true);
            }
            break;
        }
    }
    // Retire the pickup; the generator erases it on its next update.
    p.x = -1000.0f;
    p.magnetized = false;
    p.y = 0.0f;
}

void Game::processPickups(float dt) {
    const int dimBit = shift_.dimensionBit();
    const Vector2 pc = player_.center();
    const float px = player_.worldX();
    const bool magnet = powerups_.magnetActive();

    for (Pickup& p : world_.pickups()) {
        if (p.x < -150.0f) continue; // already collected this frame
        if (!p.activeIn(dimBit)) {
            // A magnetized pickup is dropped if the runner leaves its dimension before it arrives.
            if (p.magnetized && p.x > px) p.magnetized = false;
            if (!p.magnetized) continue;
        }
        if (!p.magnetized && magnet && p.type != PickupType::PowerUp) {
            const Vector2 pos = PickupPosition(p);
            const float dx = pos.x - pc.x;
            const float dy = pos.y - pc.y;
            if (dx > -24.0f && dx < MAGNET_RANGE && dx * dx + dy * dy < MAGNET_RANGE * MAGNET_RANGE) {
                p.magnetized = true;
                p.y = pos.y;
            }
        }
        if (p.magnetized) {
            const float dx = pc.x - p.x;
            const float dy = pc.y - p.y;
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (dist > 0.5f) {
                const float pull = 820.0f + 2400.0f * Clamp01(1.0f - dist / MAGNET_RANGE);
                const float step = std::min(dist, pull * dt);
                p.x += dx / dist * step;
                p.y += dy / dist * step;
            }
        }
        const Vector2 pos = PickupPosition(p);
        const float r = PickupRadius(p);
        const float grabR = p.magnetized ? 30.0f : 40.0f;
        if (CollisionSystem::CirclesOverlap(pos, r, pc, grabR)) collectPickup(p);
    }
    // Keep the counter authoritative for anything that displays it mid-frame.
    stats_.score = static_cast<int>(scoreF_);
}

// ---------------------------------------------------------------------------------------------------------------
// Obstacles: collisions, shields, near misses
// ---------------------------------------------------------------------------------------------------------------

void Game::registerNearMiss(const Obstacle& o) {
    ++combo_;
    comboTimer_ = COMBO_WINDOW;
    stats_.nearMisses++;
    stats_.maxCombo = std::max(stats_.maxCombo, combo_);
    const int mult = comboMultiplier();
    const int points = 40 * mult;
    addScore(static_cast<float>(points));
    audio_.play(Sfx::NearMiss, 0.94f + 0.035f * static_cast<float>(std::min(combo_, 8)));
    if (combo_ > 1) audio_.play(Sfx::ComboUp, 0.9f + 0.05f * static_cast<float>(std::min(combo_, 8)));
    trauma_ = std::max(trauma_, 0.045f + 0.018f * static_cast<float>(std::min(combo_, 6)));

    const int lane = ClampT(player_.currentLane(), 0, LANE_COUNT - 1);
    const float y = LANE_GROUND[lane] - 84.0f * LANE_SCALE[lane];
    const Vector2 ringPos{player_.worldX(), y};
    const Color gold = Pal::Gold;
    particles_.emitRing(ringPos, gold, 26.0f, 110.0f + 8.0f * static_cast<float>(std::min(combo_, 8)), 0.32f, true);
    if (combo_ >= 2) {
        particles_.emitBurst(ringPos, 8 + std::min(combo_, 6), gold, 90.0f, 320.0f, 0.2f, 0.42f, 11.0f, 0.0f, ParticleTex::Spark, 2.0f, 1.0f, true, 5.0f);
    }
    const std::string txt = mult > 1 ? ("+" + std::to_string(points) + "  x" + std::to_string(mult))
                                     : ("+" + std::to_string(points) + "  NEAR MISS");
    particles_.addFloatText({o.x + 8.0f, y - 6.0f}, txt, mult > 1 ? Pal::Gold : Pal::White, 24.0f + 2.0f * static_cast<float>(std::min(combo_, 4)), 0.85f);
    (void)o;
}

void Game::processObstacles(float dt) {
    (void)dt;
    const int dimBit = shift_.dimensionBit();
    const Rectangle pbox = player_.hitbox();
    const float px = player_.worldX();
    const int curLane = player_.currentLane();
    const int prevLane = player_.previousLane();

    for (Obstacle& o : world_.obstacles()) {
        if (o.resolved) continue;
        if (!o.activeIn(dimBit)) continue; // hazards from the other dimension cannot touch the runner
        // Lane-based collision: the runner only collides with hazards on the runway they currently occupy.
        // Hitboxes are anchored in each runway's own perspective, so a hazard on the runway being left can
        // never clip a runner who has already crossed into the next lane (no off-lane "ghost" hits).
        const bool inMyLane = (o.lane == curLane);

        if (inMyLane && CollisionSystem::RectsOverlap(pbox, ObstacleHitbox(o))) {
            if (godMode_ || player_.invulnerable()) continue;
            if (powerups_.consumeShield()) {
                o.resolved = true;
                stats_.obstaclesDodged++;
                audio_.play(Sfx::ShieldBreak);
                trauma_ = std::max(trauma_, 0.34f);
                hurtFlash_ = std::max(hurtFlash_, 0.32f);
                const Color sc = PowerUpInfo(PowerUpType::Shield).color;
                const Vector2 c = player_.center();
                particles_.emitRing(c, sc, 28.0f, 200.0f, 0.44f, true);
                particles_.emitBurst(c, 28, sc, 130.0f, 560.0f, 0.24f, 0.62f, 16.0f, 280.0f, ParticleTex::Spark, 2.0f, 0.7f, true, 8.0f);
                particles_.emitBurst(c, 14, Pal::White, 80.0f, 360.0f, 0.2f, 0.45f, 14.0f, 0.0f, ParticleTex::Glow, 2.4f, 1.0f, true, 0.0f);
                particles_.addFloatText({c.x, c.y - 84.0f}, "SHIELD BROKEN", sc, 27.0f, 1.05f);
                player_.grantInvulnerability(0.65f);
                continue;
            }
            o.resolved = true;
            if (opt_.autoplay || opt_.tour) {
                std::printf("[DEATH] type=%d lane=%d x=%.1f dim=%d playerLane=%d px=%.1f h=%.1f vy=%.0f grounded=%d sliding=%d dashing=%d dashCd=%.2f shiftDim=%d t=%.2f dist=%.0f speed=%.0f\n",
                            static_cast<int>(o.type), o.lane, o.x, dimBit, curLane, px, player_.jumpOffset(), player_.velocityY(),
                            player_.grounded() ? 1 : 0, player_.sliding() ? 1 : 0, player_.dashing() ? 1 : 0,
                            player_.dashCooldownFraction(), shift_.dimensionIndex(), stats_.time, stats_.distanceMeters, speed_);
                for (const Obstacle& n : world_.obstacles()) {
                    if (std::fabs(n.x - o.x) < 700.0f && n.activeIn(dimBit) && !n.resolved) {
                        std::printf("        near type=%d lane=%d x=%.1f mask=%d\n", static_cast<int>(n.type), n.lane, n.x - px, n.dimMask);
                    }
                }
                std::fflush(stdout);
            }
            triggerDeath();
            return;
        }

        // Once the hazard has slipped behind the runner it no longer threatens this run: evaluate a near miss.
        // Vertical dodges happen in the current lane; lane dodges are credited when the runner stepped out of
        // the hazard's lane just in time.
        if (o.x < px - 30.0f) {
            o.resolved = true;
            stats_.obstaclesDodged++;
            if (!player_.invulnerable()) {
                const bool laneDodge = (o.lane == prevLane) && (prevLane != curLane) && (player_.laneSwitchTimer() < 0.60f);
                if (inMyLane || laneDodge) registerNearMiss(o);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Death + run summary
// ---------------------------------------------------------------------------------------------------------------

void Game::triggerDeath() {
    if (dead_) return;
    dead_ = true;
    deathTimer_ = 0.0f;
    trauma_ = 1.0f;
    hurtFlash_ = 1.0f;
    audio_.play(Sfx::Hit);
    audio_.play(Sfx::GameOver);

    const CharacterDef& ch = Characters()[static_cast<size_t>(ClampT(save_.selectedCharacter, 0, CHARACTER_COUNT - 1))];
    const Vector2 c = player_.center();
    particles_.emitBurst(c, 48, ch.primary, 140.0f, 760.0f, 0.35f, 0.95f, 18.0f, 620.0f, ParticleTex::Spark, 1.4f, 0.7f, true, 9.0f);
    particles_.emitBurst(c, 30, Pal::White, 100.0f, 520.0f, 0.25f, 0.7f, 14.0f, 480.0f, ParticleTex::Glow, 1.8f, 0.7f, true, 0.0f);
    particles_.emitBurst(c, 18, ch.trail, 80.0f, 420.0f, 0.4f, 0.9f, 12.0f, 380.0f, ParticleTex::Mote, 1.6f, 0.8f, true, 3.0f);
    particles_.emitRing(c, Pal::Red, 30.0f, 470.0f, 0.52f, false);
    particles_.emitRing(c, ch.accent, 20.0f, 280.0f, 0.36f, true);
    particles_.addFloatText({c.x, c.y - 76.0f}, "SIGNAL LOST", Pal::Red, 36.0f, 1.25f);
}

void Game::finishRun() {
    if (state_ == State::GameOver) return;

    scoreF_ = std::max(scoreF_, static_cast<float>(stats_.score));
    stats_.score = static_cast<int>(scoreF_);
    stats_.maxCombo = std::max(stats_.maxCombo, combo_);

    const int prevBestScore = save_.bestScore;
    const float prevBestDistance = save_.bestDistance;
    const int prevEnvCount = SaveSystem::unlockedEnvironmentCount(save_);
    const std::array<bool, ACHIEVEMENT_COUNT> achBefore = save_.achievements;
    std::array<bool, MISSION_COUNT> missionBefore{};
    for (int i = 0; i < MISSION_COUNT; ++i) {
        const MissionState& m = save_.missions[static_cast<size_t>(i)];
        missionBefore[static_cast<size_t>(i)] = m.claimed || (m.goal > 0 && m.progress >= m.goal);
    }

    const CharacterDef& ch = Characters()[static_cast<size_t>(ClampT(save_.selectedCharacter, 0, CHARACTER_COUNT - 1))];
    const std::vector<int> newlyUnlocked = SaveSystem::recordRun(save_, stats_, ch);
    const std::string today = SaveSystem::todayKey();
    const std::string prettyDate = today.size() == 8 ? today.substr(0, 4) + "-" + today.substr(4, 2) + "-" + today.substr(6, 2) : today;
    const int envAfter = SaveSystem::unlockedEnvironmentCount(save_);
    envPoolCount_ = std::max(1, envAfter);

    // Persist immediately: progression must survive even if the process is closed on the results screen.
    saveDirty_ = true;
    saveDelay_ = 0.0f;
    flushSave();

    GameOverInfo info;
    info.stats = stats_;
    info.previousBestScore = prevBestScore;
    info.newBestScore = stats_.score > prevBestScore && stats_.score > 0;
    info.newBestDistance = stats_.distanceMeters > prevBestDistance + 0.05f && stats_.distanceMeters > 0.0f;
    info.enteredHighScores = false;
    for (int i = 0; i < HIGHSCORE_COUNT; ++i) {
        const HighScoreEntry& e = save_.highScores[static_cast<size_t>(i)];
        if (stats_.score > 0 && e.score == stats_.score && e.character == ch.name && e.date == prettyDate &&
            std::fabs(e.distance - stats_.distanceMeters) < 0.15f) {
            info.enteredHighScores = true;
            break;
        }
    }

    // Highlights: new achievements first, then environment unlocks, then completed missions.
    for (int a : newlyUnlocked) {
        if (a < 0 || a >= ACHIEVEMENT_COUNT) continue;
        const AchievementDef& def = AchievementDefs()[static_cast<size_t>(a)];
        if (achBefore[static_cast<size_t>(a)]) continue;
        audio_.play(Sfx::Achievement);
        info.highlights.push_back(std::string("ACHIEVEMENT // ") + def.title);
        ui_.pushToast(std::string("ACHIEVEMENT // ") + def.title, def.desc, Pal::Violet, 4.2f);
    }
    if (envAfter > prevEnvCount) {
        const char* envName = Environments()[static_cast<size_t>(ClampT(envAfter - 1, 0, ENV_COUNT - 1))].name;
        info.highlights.push_back(std::string("NEW ENVIRONMENT // ") + envName);
        ui_.pushToast(std::string("NEW ENVIRONMENT // ") + envName, "A new world joins the run rotation", Pal::Cyan, 4.2f);
    }
    for (int i = 0; i < MISSION_COUNT; ++i) {
        const MissionState& m = save_.missions[static_cast<size_t>(i)];
        if (missionBefore[static_cast<size_t>(i)]) continue;
        if (m.goal > 0 && m.progress >= m.goal && !m.claimed) {
            const MissionTemplate& t = MissionTemplates()[static_cast<size_t>(ClampT(m.templateId, 0, static_cast<int>(MissionTemplates().size()) - 1))];
            info.highlights.push_back(std::string("MISSION COMPLETE // ") + t.name);
            ui_.pushToast(std::string("MISSION COMPLETE // ") + t.name, "+" + FormatInt(m.reward) + " coins ready to claim", Pal::Gold, 4.0f);
        }
    }
    // The results panel shows three highlight lines; keep the most important ones.
    if (info.highlights.size() > 3) info.highlights.resize(3);

    gameOverInfo_ = info;
    enterState(State::GameOver);
    onAutoplayRunEnded();
}

// ---------------------------------------------------------------------------------------------------------------
// Per-frame simulation
// ---------------------------------------------------------------------------------------------------------------

void Game::addScore(float points) {
    scoreF_ += points * static_cast<float>(powerups_.scoreMultiplier());
    stats_.score = static_cast<int>(scoreF_);
}

void Game::emitAmbient(float dt) {
    const int eIdx = ClampT(envIndex_, 0, ENV_COUNT - 1);
    const EnvDef& env = Environments()[static_cast<size_t>(eIdx)];
    const float blend = shift_.blend();
    const int lane = ClampT(player_.currentLane(), 0, LANE_COUNT - 1);
    const CharacterDef& ch = Characters()[static_cast<size_t>(ClampT(save_.selectedCharacter, 0, CHARACTER_COUNT - 1))];

    // Runner trail
    trailTimer_ -= dt;
    const bool boosted = powerups_.speedActive() || player_.dashing();
    if (trailTimer_ <= 0.0f && !dead_) {
        trailTimer_ = boosted ? 0.018f : 0.045f;
        const Vector2 feet = player_.feet();
        const Vector2 pos{feet.x - 14.0f * LANE_SCALE[lane], feet.y - (player_.sliding() ? 16.0f : 40.0f) * LANE_SCALE[lane]};
        const Color tc = LerpColor(ch.trail, LerpColor(env.accentN, env.accentS, blend), 0.25f);
        particles_.emitTrail(pos, tc, (boosted ? 22.0f : 15.0f) * LANE_SCALE[lane], boosted ? 0.36f : 0.28f);
    }

    // Drifting ambience motes tinted by the active world
    moteTimer_ -= dt;
    if (moteTimer_ <= 0.0f) {
        moteTimer_ = 0.055f;
        const float x = 160.0f + Rand01() * 1280.0f;
        const float y = 70.0f + Rand01() * 560.0f;
        const Color base = Rand01() < 0.55f ? LerpColor(env.accentN, env.accentS, blend) : LerpColor(env.accent2N, env.accent2S, blend);
        const float sp = 120.0f + speed_ * (0.35f + 0.35f * Rand01());
        const float sz = 9.0f + 14.0f * Rand01();
        const float life = 1.8f + 1.6f * Rand01();
        particles_.emitDirectional({x, y}, {-1.0f, (Rand01() - 0.5f) * 0.25f}, 1, base, sp, sp * 1.15f, life, life * 1.25f, sz, 0.12f,
                                   Rand01() < 0.4f ? ParticleTex::Mote : ParticleTex::Glow, false);
    }

    // High-speed streaks
    if (speed_ > Lerp(BASE_SPEED, MAX_SPEED, 0.38f) && !dead_) {
        const float chance = powerups_.speedActive() ? 0.55f : 0.28f;
        if (Rand01() < chance) {
            const Color sc = LerpColor(env.accentN, env.accentS, blend);
            particles_.emitSpeedLines(sc, powerups_.speedActive() ? 2 : 1);
        }
    }
}

void Game::updateRun(float dt) {
    if (dead_) {
        deathTimer_ += dt;
        worldTime_ += dt * 0.22f;
        worldScroll_ += speed_ * dt * 0.12f;
        particles_.update(dt);
        trauma_ = std::max(0.0f, trauma_ - dt * 1.6f);
        hurtFlash_ = std::max(0.0f, hurtFlash_ - dt * 1.8f);
        if (deathTimer_ >= DEATH_SEQUENCE_TIME) finishRun();
        return;
    }

    dt = ClampT(dt, 0.0f, 0.05f);
    worldTime_ += dt;
    stats_.time += dt;
    hintTimer_ = std::max(0.0f, hintTimer_ - dt);

    powerups_.update(dt);
    shift_.update(dt);

    // ---- input ----
    PlayerInput in;
    if (botEnabled_) updateBot(dt, in);
    else readPlayerInput(in);

    // The screenshot tour scripts one clean jump and one clean slide so those poses are always captured.
    if (opt_.tour) {
        // Pin the runway chosen for a scripted pose (and steer toward it one lane at a time).
        if (tourLaneWish_ >= 0) {
            if (player_.laneMoving()) {
                in.laneDelta = 0;
            } else if (player_.targetLane() != tourLaneWish_) {
                in.laneDelta = (tourLaneWish_ > player_.targetLane()) ? 1 : -1;
            } else {
                in.laneDelta = 0;
            }
        }
        // Scripted near-miss setup: hold this runway and cancel the bot's evasive inputs until the dodge fires.
        if (tourNearState_ == 1) {
            in.laneDelta = 0;
            in.jumpPressed = false;
            in.jumpHeld = false;
            in.slidePressed = false;
            in.slideHeld = false;
            in.dashPressed = false;
        }
        // A just-in-time lane dodge, with a short lock-out so the bot cannot re-steer before the pass registers.
        if (tourDodgeTimer_ > 0.0f) {
            tourDodgeTimer_ = std::max(0.0f, tourDodgeTimer_ - dt);
            if (tourDodgeDir_ != 0) {
                if (!player_.laneMoving()) in.laneDelta = tourDodgeDir_;
                tourDodgeDir_ = 0;
            } else if (tourDodgeTimer_ > 0.0f) {
                in.laneDelta = 0;
            }
        }
        botShiftRequest_ = false; // the tour performs exactly one scripted Reality Shift
        if (tourJumpRequest_ && player_.grounded() && !player_.sliding()) {
            in.jumpPressed = true;
            in.slidePressed = false;
            in.slideHeld = false;
            tourJumpRequest_ = false;
            tourJumpHold_ = 0.34f;
        }
        if (tourJumpHold_ > 0.0f) {
            in.jumpHeld = true;
            tourJumpHold_ -= dt;
        }
        if (tourSlideRequest_ && player_.grounded() && !player_.sliding()) {
            in.slidePressed = true;
            in.slideHeld = true;
            in.jumpPressed = false;
            in.jumpHeld = false;
            tourSlideRequest_ = false;
            tourSlideHold_ = 0.40f;
        }
        if (tourSlideHold_ > 0.0f) {
            in.slideHeld = true;
            tourSlideHold_ -= dt;
        }
    }

    const bool shiftRequested = botEnabled_ ? botShiftRequest_ : (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_Q));
    botShiftRequest_ = false;
    if (shiftRequested) tryShift();
    if (dead_) return;

    // ---- speed, difficulty, scrolling ----
    difficulty_ = Clamp01(stats_.distanceMeters / TARGET_DISTANCE_FOR_MAX_DIFFICULTY);
    const float targetSpeed = Lerp(BASE_SPEED, MAX_SPEED, difficulty_) * powerups_.speedMultiplier();
    speed_ = Damp(speed_, targetSpeed, 2.4f, dt);
    const float dx = speed_ * dt;
    worldScroll_ += dx;
    stats_.distanceMeters += dx * METERS_PER_PIXEL;
    scoreF_ += dx * 0.05f * static_cast<float>(powerups_.scoreMultiplier());
    stats_.score = static_cast<int>(scoreF_);

    // Environment rotation across unlocked worlds
    envPoolCount_ = std::max(1, SaveSystem::unlockedEnvironmentCount(save_));
    const int section = static_cast<int>(stats_.distanceMeters / ENV_DISTANCE_METERS);
    envProgress_ = std::fmod(stats_.distanceMeters, ENV_DISTANCE_METERS) / ENV_DISTANCE_METERS;
    const int desired = section % envPoolCount_;
    if (desired != envIndex_) {
        prevEnvIndex_ = envIndex_;
        envIndex_ = desired;
        envFade_ = 0.0f;
    }
    if (envFade_ < 1.0f) envFade_ = std::min(1.0f, envFade_ + dt / 2.2f);

    // ---- combo window ----
    if (combo_ > 0) {
        comboTimer_ -= dt;
        if (comboTimer_ <= 0.0f) {
            comboTimer_ = 0.0f;
            combo_ = 0;
        }
    }

    // ---- world + player ----
    world_.update(dt, speed_, difficulty_);
    const PlayerEvents ev = player_.update(dt, in, speed_);
    handlePlayerEvents(ev);

    particles_.update(dt);
    processPickups(dt);
    processObstacles(dt);
    if (dead_) return;
    updateTutorial(dt, ev.dashStarted);
    emitAmbient(dt);

    trauma_ = std::max(0.0f, trauma_ - dt * 1.9f);
    hurtFlash_ = std::max(0.0f, hurtFlash_ - dt * 2.3f);
    stats_.score = static_cast<int>(scoreF_);
}

HUDState Game::buildHud() const {
    HUDState h;
    h.stats = stats_;
    h.stats.score = std::max(stats_.score, static_cast<int>(scoreF_));
    h.bestScore = save_.bestScore;
    h.combo = combo_;
    h.comboFraction = Clamp01(comboTimer_ / COMBO_WINDOW);
    h.energy = shift_.energyFraction();
    h.shiftBlend = shift_.blend();
    h.dimension = shift_.dimensionIndex();
    h.shiftDenied = shift_.deniedFlash();
    h.shiftKick = shift_.transitionKick();
    h.dashCooldown = player_.dashCooldownFraction();
    h.dashing = player_.dashing();
    h.hintTimer = hintTimer_;
    h.envIndex = envIndex_;
    h.prevEnvIndex = prevEnvIndex_;
    h.envFade = envFade_;
    h.envProgress = envProgress_;
    h.powerups = powerups_;
    h.characterIndex = ClampT(save_.selectedCharacter, 0, CHARACTER_COUNT - 1);
    h.tutorialActive = tutorialActive_;
    h.tutorialStep = tutorialStep_;
    h.tutorialStepCount = TUTORIAL_STEPS;
    h.tutorialPrompt = tutorialPromptVisible_;
    h.tutorialSuccess = Clamp01(tutorialSuccessTimer_ / 0.85f);
    h.tutorialComplete = tutorialCompleteTimer_;
    h.tutorialMarker = tutorialMarkerOn_;
    h.tutorialMarkerX = tutorialMarkerX_;
    h.tutorialMarkerY = tutorialMarkerY_;
    return h;
}

} // namespace rr
