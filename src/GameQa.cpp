#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace rr {

// ---------------------------------------------------------------------------------------------------------------
// Screenshot tour (--tour)
// ---------------------------------------------------------------------------------------------------------------

void Game::scheduleShot(const std::string& name) { pendingShot_ = name; }

void Game::capturePendingShot() {
    if (pendingShot_.empty()) return;
    if (opt_.shotDir.empty()) {
        pendingShot_.clear();
        return;
    }
    // Read back the internal 1280x720 render target (the exact game frame) rather than scraping the
    // desktop: that keeps screenshots pixel-accurate regardless of window size, position or DPI scaling.
    bool ok = false;
    if (targetReady_) {
        Image img = LoadImageFromTexture(target_.texture);
        if (img.data != nullptr) {
            ImageFlipVertical(&img);
            const std::string path = (std::filesystem::path(opt_.shotDir) / (pendingShot_ + ".png")).string();
            ok = ExportImage(img, path.c_str());
            UnloadImage(img);
        }
    }
    TraceLog(LOG_INFO, "TOUR: screenshot '%s' %s", pendingShot_.c_str(), ok ? "saved" : "FAILED");
    std::printf("[TOUR] shot %s %s\n", pendingShot_.c_str(), ok ? "saved" : "FAILED");
    std::fflush(stdout);
    pendingShot_.clear();
}

void Game::setupTour() {
    tourStep_ = 0;
    tourTimer_ = 1.5f;
    tourRunTime_ = 0.0f;
    tourFlags_ = 0;
    tourShifted_ = false;
    tourNearState_ = 0;
    tourDodgeDir_ = 0;
    tourDodgeTimer_ = 0.0f;
    pendingShot_.clear();
    state_ = State::Home;
    ui_.beginScreen(ScreenId::Home);
    audio_.setMusic(MusicTrack::Menu);
    fadePhase_ = 0;
    fadeAlpha_ = 0.0f;
    pending_ = nullptr;
}

void Game::updateTour(float dt) {
    auto stepShot = [&](const char* name, int bit) {
        if (tourTimer_ <= 0.28f && (tourFlags_ & (1 << bit)) == 0) {
            scheduleShot(name);
            tourFlags_ |= (1 << bit);
        }
    };

    switch (tourStep_) {
        case 0:
            stepShot("00_home", 11);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::MainMenu);
                tourStep_ = 1;
                tourTimer_ = 1.0f;
            }
            break;
        case 1:
            stepShot("01_main_menu", 0);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::Characters);
                tourStep_ = 2;
                tourTimer_ = 1.0f;
            }
            break;
        case 2:
            stepShot("02_characters", 1);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::Missions);
                tourStep_ = 3;
                tourTimer_ = 1.0f;
            }
            break;
        case 3:
            stepShot("03_missions", 2);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::Records);
                tourStep_ = 4;
                tourTimer_ = 1.0f;
            }
            break;
        case 4:
            stepShot("04_records", 3);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::Settings);
                tourStep_ = 5;
                tourTimer_ = 1.0f;
            }
            break;
        case 5:
            stepShot("05_settings", 4);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::HowTo);
                tourStep_ = 6;
                tourTimer_ = 1.0f;
            }
            break;
        case 6:
            stepShot("06_how_to", 5);
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                enterState(State::MainMenu);
                tourStep_ = 7;
                tourTimer_ = 0.8f;
            }
            break;
        case 7:
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.0f) {
                // First-run guided tutorial: capture the contextual "obstacle ahead" prompt and the completion
                // banner, then restart and move on to the regular gameplay captures.
                fadePhase_ = 0;
                fadeAlpha_ = 0.0f;
                pending_ = nullptr;
                tourFlags_ = 0;
                tourRunTime_ = 0.0f;
                pendingShot_.clear();
                forceTutorial_ = true;
                startRun();
                tourStep_ = 20;
                tourTimer_ = 0.0f;
            }
            break;
        case 20:
            tourRunTime_ += dt;
            if (!(tourFlags_ & (1 << 9)) && tourRunTime_ >= 1.95f && pendingShot_.empty()) {
                scheduleShot("07_tutorial");
                tourFlags_ |= (1 << 9);
            }
            // The bot clears the lesson sequence (tour mode is invulnerable), so the completion banner appears
            // once the final lesson is cleared. The banner fades in over ~0.35 s and counts down from 3.4 s, so
            // capture it once it is fully opaque, then start the normal run.
            if (!(tourFlags_ & (1 << 12)) && tutorialCompleteTimer_ > 0.0f && tutorialCompleteTimer_ <= 3.05f &&
                pendingShot_.empty()) {
                scheduleShot("08_tutorial_complete");
                tourFlags_ |= (1 << 12);
            }
            if ((tourFlags_ & (1 << 12)) && pendingShot_.empty()) {
                fadePhase_ = 0;
                fadeAlpha_ = 0.0f;
                pending_ = nullptr;
                tourFlags_ = 0;
                tourRunTime_ = 0.0f;
                pendingShot_.clear();
                forceTutorial_ = false;
                startRun();
                tourStep_ = 10;
                tourTimer_ = 0.0f;
            } else if (tourRunTime_ >= 18.0f && pendingShot_.empty()) {
                // Safety valve: never leave the tour stuck if the tutorial somehow cannot complete.
                fadePhase_ = 0;
                fadeAlpha_ = 0.0f;
                pending_ = nullptr;
                tourFlags_ = 0;
                tourRunTime_ = 0.0f;
                pendingShot_.clear();
                forceTutorial_ = false;
                startRun();
                tourStep_ = 10;
                tourTimer_ = 0.0f;
            }
            break;
        case 10:
        case 12: {
            // Live gameplay driven by the bot; Game::update runs the simulation after this.
            tourRunTime_ += dt;
            const int F = tourFlags_;
            if (!(F & 1) && tourRunTime_ >= 1.25f && pendingShot_.empty()) {
                scheduleShot("09_run_normal");
                tourFlags_ |= 1;
            }
            if (!(F & (1 << 6)) && tourRunTime_ >= 2.35f && shift_.checkReady() == ShiftFailure::None && pendingShot_.empty()) {
                tryShift();
                tourFlags_ |= (1 << 6);
            }
            if ((tourFlags_ & (1 << 6)) && !(F & (1 << 1)) && shift_.transitionKick() > 0.42f && pendingShot_.empty()) {
                scheduleShot("10_run_shift");
                tourFlags_ |= (1 << 1);
            }
            if ((tourFlags_ & (1 << 6)) && !(F & (1 << 2)) && shift_.blend() > 0.985f && tourRunTime_ >= 3.85f &&
                pendingShot_.empty()) {
                scheduleShot("11_run_shadow");
                tourFlags_ |= (1 << 2);
            }
            // --- scripted near miss ---
            // The bot avoids hazards early, so some seeds reach the pause without a combo. In that case the tour
            // reserves the next clean threat in its runway, holds the lane, and clears it at the last safe
            // moment: jump for a barrier, slide for a beam, or a just-in-time lane change for a monolith.
            const float sp = std::max(1.0f, speed_);
            const float px = player_.worldX();
            auto laneClear = [&](int lane) {
                float best = 1e9f;
                for (const Obstacle& o : world_.obstacles()) {
                    if (o.resolved || !o.activeIn(shift_.dimensionBit()) || o.lane != lane) continue;
                    const float dx = o.x - px;
                    if (dx > -55.0f) best = std::min(best, dx);
                }
                return best;
            };
            auto bestLaneFor = [&](float& clear) {
                int best = player_.targetLane();
                clear = laneClear(best);
                for (int l = 0; l < LANE_COUNT; ++l) {
                    const float c = laneClear(l);
                    if (c > clear + 1.0f) { clear = c; best = l; }
                }
                return best;
            };

            const bool wantNear = (tourFlags_ & (1 << 5)) == 0;
            // Shadow can be sparse in hazards this early, so if no near miss has happened once the Shadow shot is
            // in, the tour shifts back to Normal: the scripted dodge below then has threats to work with.
            if (wantNear && (tourFlags_ & (1 << 2)) && !(tourFlags_ & (1 << 7)) && combo_ == 0 &&
                tourRunTime_ >= 3.95f && tourRunTime_ < 9.0f && pendingShot_.empty() && tourNearState_ == 0 &&
                tourDodgeTimer_ <= 0.0f && shift_.checkReady() == ShiftFailure::None) {
                tryShift();
                tourFlags_ |= (1 << 7);
            }
            const int curDim = shift_.dimensionBit();
            if (wantNear && tourRunTime_ >= 3.9f && tourRunTime_ < 9.6f) {
                if (tourNearState_ == 0 && tourDodgeTimer_ <= 0.0f && combo_ == 0 && tourLaneWish_ < 0 &&
                    tourJumpHold_ <= 0.0f && tourSlideHold_ <= 0.0f && !player_.dashing() && !player_.laneMoving() &&
                    player_.grounded() && !player_.sliding()) {
                    // Only the nearest hazard in our runway can be reserved; it must be a lone, single-action threat.
                    const int cur = player_.targetLane();
                    const Obstacle* first = nullptr;
                    float firstDx = 1e9f;
                    for (const Obstacle& o : world_.obstacles()) {
                        if (o.resolved || !o.activeIn(curDim) || o.lane != cur) continue;
                        const float d = o.x - px;
                        if (d < -46.0f || d >= firstDx) continue;
                        firstDx = d;
                        first = &o;
                    }
                    if (first && firstDx >= sp * 0.55f + 30.0f && firstDx <= sp * 1.05f + 80.0f) {
                        bool conflict = false;
                        for (const Obstacle& n : world_.obstacles()) {
                            if (&n == first || n.resolved || !n.activeIn(curDim) || n.lane != cur) continue;
                            if (std::fabs(n.x - first->x) < 96.0f) { conflict = true; break; }
                        }
                        bool canClear = !conflict;
                        if (canClear && first->type == ObstacleType::Monolith) {
                            canClear = false; // needs an open neighbouring runway for the last-moment dodge
                            for (int dir = -1; dir <= 1 && !canClear; dir += 2) {
                                const int lane = cur + dir;
                                if (lane < 0 || lane >= LANE_COUNT) continue;
                                if (laneClear(lane) >= sp * 0.55f + 80.0f) canClear = true;
                            }
                        }
                        if (canClear) {
                            tourNearState_ = 1;
                            tourNearLane_ = cur;
                            tourNearType_ = static_cast<int>(first->type);
                        }
                    }
                }
                if (tourNearState_ == 1) {
                    // Obstacles scroll, so re-find the reserved hazard by runway + type each frame.
                    const Obstacle* target = nullptr;
                    float tDx = 1e9f;
                    for (const Obstacle& o : world_.obstacles()) {
                        if (o.resolved || !o.activeIn(curDim) || o.lane != tourNearLane_ ||
                            static_cast<int>(o.type) != tourNearType_)
                            continue;
                        const float d = o.x - px;
                        if (d < -46.0f || d >= tDx) continue;
                        tDx = d;
                        target = &o;
                    }
                    if (!target || tDx < -40.0f) {
                        tourNearState_ = 0; // threat gone (should not happen): hand control back to the bot
                    } else if (tourNearType_ == static_cast<int>(ObstacleType::LowBarrier)) {
                        if (tDx <= sp * 0.14f + 24.0f) {
                            tourJumpRequest_ = true;
                            tourNearState_ = 0;
                        }
                    } else if (tourNearType_ == static_cast<int>(ObstacleType::Monolith)) {
                        if (tDx <= sp * 0.20f + 24.0f) {
                            int dir = 0;
                            if (tourNearLane_ < LANE_COUNT - 1 && laneClear(tourNearLane_ + 1) >= sp * 0.45f + 55.0f) dir = 1;
                            else if (tourNearLane_ > 0 && laneClear(tourNearLane_ - 1) >= sp * 0.45f + 55.0f) dir = -1;
                            if (dir != 0) {
                                tourDodgeDir_ = dir;
                                tourDodgeTimer_ = 0.55f;
                            }
                            tourNearState_ = 0;
                        }
                    } else { // LaserGate / HoverSentry: slide under it late
                        if (tDx <= sp * 0.16f + 24.0f) {
                            tourSlideRequest_ = true;
                            tourNearState_ = 0;
                        }
                    }
                }
            } else {
                tourNearState_ = 0; // not needed (yet, or any more): never leave the runway held
                if (tourRunTime_ >= 9.6f) tourDodgeTimer_ = 0.0f;
            }

            // --- scripted jump + slide for the tour ---
            // Pick the runway with the longest hazard-free run ahead; change lanes if needed, then pose once the
            // chosen runway stays clear for the whole pose plus a reaction margin. tourLaneWish_ pins the runway
            // only while the pose is being set up / held; the wish is dropped as soon as the shot is scheduled.
            if ((tourFlags_ & (1 << 2)) && !(F & (1 << 3)) && tourRunTime_ < 9.8f &&
                shift_.transitionKick() <= 0.02f && tourNearState_ == 0 && tourDodgeTimer_ <= 0.0f) {
                float c = 0.0f;
                const int lane = bestLaneFor(c);
                const float need = sp * 0.70f + 45.0f;
                const bool idle = player_.grounded() && !player_.sliding() && !player_.dashing();
                if (player_.laneMoving()) {
                    // crossing toward the chosen runway; keep waiting
                } else if (lane != player_.targetLane()) {
                    if (tourJumpHold_ <= 0.0f && tourSlideHold_ <= 0.0f && c >= need + sp * 0.22f) tourLaneWish_ = lane;
                    else if (tourJumpHold_ <= 0.0f) tourLaneWish_ = -1;
                } else if (idle && tourJumpHold_ <= 0.0f && tourSlideHold_ <= 0.0f && c >= need) {
                    tourLaneWish_ = lane;
                    tourJumpRequest_ = true;
                } else if (tourJumpHold_ <= 0.0f) {
                    tourLaneWish_ = -1; // wait for the bot to clear the runway; never pin it while a hazard approaches
                }
            }
            if (!(F & (1 << 5)) && combo_ >= 1 && pendingShot_.empty() && tourRunTime_ >= 4.0f) {
                scheduleShot("14_run_nearmiss");
                tourFlags_ |= (1 << 5);
            }
            if (!(F & (1 << 3)) && !player_.grounded() && player_.jumpOffset() > 64.0f && pendingShot_.empty()) {
                scheduleShot("12_run_jump");
                tourFlags_ |= (1 << 3);
                tourLaneWish_ = -1;
            }
            if ((tourFlags_ & (1 << 3)) && !(F & (1 << 4)) && tourRunTime_ < 9.8f &&
                shift_.transitionKick() <= 0.02f && tourNearState_ == 0 && tourDodgeTimer_ <= 0.0f) {
                float c = 0.0f;
                const int lane = bestLaneFor(c);
                const float need = sp * 0.66f + 45.0f;
                const bool idle = player_.grounded() && !player_.sliding() && !player_.dashing();
                if (player_.laneMoving() || tourJumpHold_ > 0.0f) {
                    // crossing or still finishing the jump; wait
                } else if (lane != player_.targetLane()) {
                    if (tourSlideHold_ <= 0.0f && c >= need + sp * 0.22f) tourLaneWish_ = lane;
                    else if (tourSlideHold_ <= 0.0f) tourLaneWish_ = -1;
                } else if (idle && tourSlideHold_ <= 0.0f && c >= need) {
                    tourLaneWish_ = lane;
                    tourSlideRequest_ = true;
                } else if (tourSlideHold_ <= 0.0f) {
                    tourLaneWish_ = -1;
                }
            }
            if ((tourFlags_ & (1 << 3)) && !(F & (1 << 4)) && player_.sliding() && pendingShot_.empty()) {
                scheduleShot("13_run_slide");
                tourFlags_ |= (1 << 4);
                tourLaneWish_ = -1;
            }

            if (state_ == State::GameOver) {
                // Safety net: the run ended before the scripted pause (should not happen in tour mode).
                tourLaneWish_ = -1;
                tourStep_ = 13;
                tourTimer_ = 0.0f;
                break;
            }
            if (tourStep_ == 10) {
                const bool gotActions = (tourFlags_ & (1 << 3)) && (tourFlags_ & (1 << 4));
                const bool gotNear = (tourFlags_ & (1 << 5)) != 0;
                if (tourRunTime_ >= 7.6f && ((gotActions && gotNear) || tourRunTime_ >= 11.5f) &&
                    pendingShot_.empty()) {
                    tourLaneWish_ = -1;
                    tourNearState_ = 0;
                    tourDodgeTimer_ = 0.0f;
                    state_ = State::Paused;
                    ui_.beginScreen(ScreenId::Paused);
                    audio_.play(Sfx::Click);
                    tourStep_ = 11;
                    tourTimer_ = 1.0f;
                }
            } else {
                const bool gotActions = (tourFlags_ & (1 << 3)) && (tourFlags_ & (1 << 4));
                if ((tourRunTime_ >= 10.6f && gotActions) || tourRunTime_ >= 12.4f) {
                    if (pendingShot_.empty()) {
                        tourLaneWish_ = -1;
                        if (!dead_) triggerDeath();
                        tourStep_ = 13;
                        tourTimer_ = 0.0f;
                    }
                }
            }
            break;
        }
        case 11: {
            tourTimer_ -= dt;
            if (tourTimer_ <= 0.32f && !(tourFlags_ & (1 << 8))) {
                scheduleShot("15_pause");
                tourFlags_ |= (1 << 8);
            }
            if (tourTimer_ <= 0.0f && pendingShot_.empty()) {
                state_ = State::Playing;
                ui_.beginScreen(ScreenId::Playing);
                audio_.setMusic(shift_.dimension() == Dimension::Normal ? MusicTrack::Normal : MusicTrack::Shadow);
                tourStep_ = 12;
            }
            break;
        }
        case 13: {
            if (state_ == State::GameOver) {
                tourTimer_ += dt;
                if (tourTimer_ >= 1.3f && !(tourFlags_ & (1 << 10)) && pendingShot_.empty()) {
                    scheduleShot("16_gameover");
                    tourFlags_ |= (1 << 10);
                }
                if (tourTimer_ >= 1.6f && pendingShot_.empty()) {
                    flushSave();
                    done_ = true;
                }
            }
            break;
        }
        default:
            break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Unattended autoplay soak (--autoplay)
// ---------------------------------------------------------------------------------------------------------------

void Game::updateAutoplay(float dt) {
    if (!opt_.autoplay) return;

    if (state_ == State::Playing) {
        autoTime_ += dt;
        autoLogTimer_ -= dt;
        if (!dead_) {
            const int e = ClampT(envIndex_, 0, ENV_COUNT - 1);
            autoEnvsSeen_ |= (1 << e);
        }
        const int fps = GetFPS();
        autoFpsAccum_ += fps;
        autoFpsSamples_++;
        if (fps > 0) autoMinFps_ = std::min(autoMinFps_, static_cast<float>(fps));
        if (autoLogTimer_ <= 0.0f) {
            autoLogTimer_ = 5.0f;
            logAutoplayProgress(false);
        }
        if (autoTime_ >= opt_.runSeconds) {
            logAutoplayProgress(true);
            flushSave();
            done_ = true;
        }
        return;
    }

    if (state_ == State::GameOver) {
        autoTime_ += dt;
        const int fps = GetFPS();
        autoFpsAccum_ += fps;
        autoFpsSamples_++;
        if (fps > 0) autoMinFps_ = std::min(autoMinFps_, static_cast<float>(fps));
        autoRestartTimer_ -= dt;
        if (autoTime_ >= opt_.runSeconds) {
            logAutoplayProgress(true);
            flushSave();
            done_ = true;
            return;
        }
        if (autoRestartTimer_ <= 0.0f) {
            autoRestartTimer_ = 1e9f; // re-armed when the next run ends
            requestNewRun();
        }
    }
}

void Game::onAutoplayRunEnded() {
    if (!opt_.autoplay) return;
    ++autoRuns_;
    ++autoDeaths_;
    autoTotalCoins_ += stats_.coins;
    autoTotalNearMisses_ += stats_.nearMisses;
    autoTotalShifts_ += stats_.shifts;
    autoTotalPowerups_ += stats_.powerups;
    autoTotalPrisms_ += stats_.prisms;
    autoTotalDistance_ += stats_.distanceMeters;
    autoMaxDistance_ = std::max(autoMaxDistance_, stats_.distanceMeters);
    autoBestScore_ = std::max(autoBestScore_, stats_.score);
    autoMaxCombo_ = std::max(autoMaxCombo_, stats_.maxCombo);
    autoRestartTimer_ = 0.85f;

    std::printf("[AUTOPLAY] run %d ended: score=%d dist=%.0fm time=%.1fs coins=%d nearMisses=%d maxCombo=%d shifts=%d "
                "prisms=%d powerups=%d\n",
                autoRuns_, stats_.score, stats_.distanceMeters, stats_.time, stats_.coins, stats_.nearMisses,
                stats_.maxCombo, stats_.shifts, stats_.prisms, stats_.powerups);
    std::fflush(stdout);
}

void Game::logAutoplayProgress(bool finalSummary) {
    if (!opt_.autoplay) return;
    int envCount = 0;
    for (int i = 0; i < ENV_COUNT; ++i)
        if (autoEnvsSeen_ & (1 << i)) ++envCount;
    const float avgFps = autoFpsSamples_ > 0 ? static_cast<float>(autoFpsAccum_ / autoFpsSamples_) : 0.0f;
    const float minFps = autoFpsSamples_ > 0 ? autoMinFps_ : 0.0f;
    std::printf("[AUTOPLAY] %s wall=%.1fs runs=%d deaths=%d coins=%d nearMisses=%d shifts=%d prisms=%d powerups=%d "
                "totalDist=%.0fm longest=%.0fm bestScore=%d maxCombo=%d envs=%d/%d avgFps=%.1f minFps=%.1f\n",
                finalSummary ? "SUMMARY" : "PROGRESS", autoTime_, autoRuns_, autoDeaths_, autoTotalCoins_,
                autoTotalNearMisses_, autoTotalShifts_, autoTotalPrisms_, autoTotalPowerups_, autoTotalDistance_,
                autoMaxDistance_, autoBestScore_, autoMaxCombo_, envCount, ENV_COUNT, avgFps, minFps);
    std::fflush(stdout);
}

// ---------------------------------------------------------------------------------------------------------------
// Guided tutorial end-to-end check (--tutorial-test): the ordinary bot plays the lesson sequence without
// invulnerability. Exit code 0 means every lesson was cleared and the completion state was persisted.
// ---------------------------------------------------------------------------------------------------------------

void Game::updateTutorialTest(float dt) {
    if (!opt_.tutorialTest || done_) return;
    tutorialTestTime_ += dt;

    if (tutorialActive_ && tutorialStep_ != tutorialTestLastStep_) {
        tutorialTestLastStep_ = tutorialStep_;
        std::printf("[TUTORIAL-TEST] lesson %d active at t=%.2f s (dist=%.0f m)\n", tutorialStep_ + 1, tutorialTestTime_,
                    stats_.distanceMeters);
        std::fflush(stdout);
    }
    if (dead_) {
        std::printf("[TUTORIAL-TEST] FAIL: runner died at t=%.2f s during lesson %d (dist=%.0f m)\n", tutorialTestTime_,
                    tutorialStep_ + 1, stats_.distanceMeters);
        std::fflush(stdout);
        tutorialTestFailed_ = true;
        qaExitCode_ = 1;
        done_ = true;
        return;
    }
    if (!tutorialActive_ && tutorialCompleteTimer_ > 0.0f) {
        const bool flagOk = save_.tutorialDone;
        flushSave();
        std::printf("[TUTORIAL-TEST] PASS: tutorial completed at t=%.2f s, dist=%.0f m, coins=%d, tutorialDone=%d\n",
                    tutorialTestTime_, stats_.distanceMeters, stats_.coins, flagOk ? 1 : 0);
        std::fflush(stdout);
        if (!flagOk) {
            tutorialTestFailed_ = true;
            qaExitCode_ = 1;
        }
        done_ = true;
        return;
    }
    if (tutorialTestTime_ >= 40.0f) {
        std::printf("[TUTORIAL-TEST] FAIL: timed out at t=%.2f s (lesson %d, tutorialActive=%d, dead=%d)\n",
                    tutorialTestTime_, tutorialStep_ + 1, tutorialActive_ ? 1 : 0, dead_ ? 1 : 0);
        std::fflush(stdout);
        tutorialTestFailed_ = true;
        qaExitCode_ = 1;
        done_ = true;
    }
}

} // namespace rr
