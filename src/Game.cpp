#include "Game.h"
#include "CharacterArt.h"
#include "CollisionSystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace rr {

Game::Game() {}

ScreenId Game::ScreenFor(State s) {
    switch (s) {
        case State::Home: return ScreenId::Home;
        case State::MainMenu: return ScreenId::MainMenu;
        case State::Characters: return ScreenId::Characters;
        case State::Missions: return ScreenId::Missions;
        case State::Records: return ScreenId::Records;
        case State::Settings: return ScreenId::Settings;
        case State::HowTo: return ScreenId::HowTo;
        case State::Playing: return ScreenId::Playing;
        case State::Paused: return ScreenId::Paused;
        case State::GameOver: return ScreenId::GameOver;
    }
    return ScreenId::MainMenu;
}

int Game::run(const LaunchOptions& opt) {
    opt_ = opt;
    if (!init()) {
        shutdown();
        return 1;
    }
    while (!done_ && !WindowShouldClose()) {
        update(GetFrameTime());
        render();
    }
    flushSave();
    shutdown();
    return qaExitCode_;
}

bool Game::init() {
    // Unattended QA modes run with a hidden window: nothing ever steals focus, and an occluded window can never
    // stall the unattended run inside SwapBuffers waiting for the desktop compositor.
    const bool hiddenQa = opt_.tour || opt_.autoplay || opt_.tutorialTest;
    unsigned int flags = FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT;
    if (hiddenQa) flags |= FLAG_WINDOW_HIDDEN;
    SetConfigFlags(flags);
    InitWindow(SCREEN_W, SCREEN_H, "RIFT RUSH");
    if (!IsWindowReady()) {
        TraceLog(LOG_ERROR, "RIFT RUSH: failed to create the game window");
        return false;
    }
    windowReady_ = true;
    SetWindowMinSize(960, 540);
    SetExitKey(KEY_NULL);
    if (opt_.uncapped) {
        ClearWindowState(FLAG_VSYNC_HINT);
        SetTargetFPS(0);
    } else if (opt_.tour || opt_.autoplay || opt_.tutorialTest) {
        // Unattended QA runs may be occluded by other windows, and a VSync wait can then stall for good.
        // Pace those modes with the frame timer instead of the display's vertical blank.
        ClearWindowState(FLAG_VSYNC_HINT);
        SetTargetFPS(60);
    } else {
        SetTargetFPS(60);
    }
    destRect_ = computeDestRect();

    target_ = LoadRenderTexture(SCREEN_W, SCREEN_H);
    targetReady_ = target_.id != 0;
    if (targetReady_) SetTextureFilter(target_.texture, TEXTURE_FILTER_BILINEAR);

    InitAudioDevice();

    if (!assets_.load()) {
        TraceLog(LOG_ERROR, "RIFT RUSH: assets could not be loaded");
        return false;
    }
    audio_.load(assets_);

    if (!opt_.saveDir.empty()) saves_ = SaveSystem(opt_.saveDir);
    save_ = saves_.load();
    SaveSystem::refreshMissionsIfNeeded(save_);
    audio_.applySettings(save_.settings);
    if (!hiddenQa && save_.settings.fullscreen && !IsWindowFullscreen()) ToggleFullscreen();

    envPoolCount_ = SaveSystem::unlockedEnvironmentCount(save_);
    envIndex_ = 0;
    prevEnvIndex_ = 0;
    envFade_ = 1.0f;
    godMode_ = opt_.god;
    state_ = State::Home;
    ui_.beginScreen(ScreenId::Home);
    audio_.setMusic(MusicTrack::Menu);

    if (!opt_.shotDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(opt_.shotDir, ec);
    }
    if (opt_.tour || opt_.autoplay) HideCursor();

    autoTime_ = 0.0f;
    autoLogTimer_ = 5.0f;
    autoRestartTimer_ = 0.0f;
    autoRuns_ = autoDeaths_ = 0;
    autoTotalCoins_ = autoTotalNearMisses_ = autoTotalShifts_ = 0;
    autoTotalPowerups_ = autoTotalPrisms_ = 0;
    autoTotalDistance_ = autoMaxDistance_ = 0.0f;
    autoBestScore_ = autoMaxCombo_ = 0;
    autoEnvsSeen_ = 0;
    autoFpsAccum_ = 0.0;
    autoFpsSamples_ = 0;
    autoMinFps_ = 10000.0f;

    if (opt_.tour) {
        setupTour();
    } else if (opt_.autoplay) {
        startRun();
    } else if (opt_.tutorialTest) {
        forceTutorial_ = true;
        startRun();
    }
    TraceLog(LOG_INFO, "RIFT RUSH: ready (assets=%s, sounds=%d, tracks=%d, save=%s)", assets_.root().c_str(),
             audio_.loadedSoundCount(), 3, saves_.savePath().c_str());
    return true;
}

void Game::shutdown() {
    if (!windowReady_ && !assets_.loaded()) return;
    flushSave();
    audio_.unload();
    assets_.unload();
    if (targetReady_) {
        UnloadRenderTexture(target_);
        targetReady_ = false;
    }
    if (windowReady_) {
        if (IsCursorHidden()) ShowCursor();
        if (IsAudioDeviceReady()) CloseAudioDevice();
        if (!WindowShouldClose()) CloseWindow();
        windowReady_ = false;
    }
}

Rectangle Game::computeDestRect() const {
    const float sw = static_cast<float>(GetScreenWidth());
    const float sh = static_cast<float>(GetScreenHeight());
    if (sw <= 1.0f || sh <= 1.0f) return {0, 0, static_cast<float>(SCREEN_W), static_cast<float>(SCREEN_H)};
    const float scale = std::min(sw / SCREEN_W, sh / SCREEN_H);
    const float w = SCREEN_W * scale;
    const float h = SCREEN_H * scale;
    return {(sw - w) * 0.5f, (sh - h) * 0.5f, w, h};
}

Vector2 Game::mapPointer() const {
    const Vector2 m = GetMousePosition();
    const Rectangle d = computeDestRect();
    if (d.width < 1.0f || d.height < 1.0f) return {-1000.0f, -1000.0f};
    return {(m.x - d.x) / d.width * SCREEN_W, (m.y - d.y) / d.height * SCREEN_H};
}

void Game::flushSave() {
    if (!saveDirty_) return;
    if (!saves_.save(save_)) TraceLog(LOG_WARNING, "SAVE: write failed: %s", saves_.lastError().c_str());
    saveDirty_ = false;
    saveDelay_ = 0.0f;
}

void Game::startTransition(std::function<void()> fn) {
    pending_ = std::move(fn);
    fadePhase_ = 1;
}

void Game::goTo(State s) {
    if (fadePhase_ == 1) return;
    flushSave();
    startTransition([this, s]() { enterState(s); });
}

void Game::requestNewRun() {
    if (fadePhase_ == 1) return;
    flushSave();
    startTransition([this]() { startRun(); });
}

void Game::enterState(State s) {
    state_ = s;
    ui_.beginScreen(ScreenFor(s));
    if (s == State::MainMenu || s == State::Home) {
        audio_.setMusic(MusicTrack::Menu);
    } else if (s == State::Paused) {
        audio_.play(Sfx::Click);
    } else if (s == State::GameOver) {
        audio_.setMusic(MusicTrack::Menu);
    }
}

void Game::updateMenus(float dt) {
    menuTime_ += dt;
    menuScroll_ += dt * 150.0f;
    if (menuScroll_ > 200000.0f) menuScroll_ = 0.0f;
}

void Game::handleGlobalKeys() {
    const bool altEnter = (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER);
    if (IsKeyPressed(KEY_F11) || altEnter) {
        save_.settings.fullscreen = !IsWindowFullscreen();
        ToggleFullscreen();
        saveDirty_ = true;
        saveDelay_ = 0.05f;
        return;
    }
    if (fadePhase_ == 1) return;

    switch (state_) {
        case State::Home:
            break;
        case State::MainMenu:
            break;
        case State::Characters:
        case State::Missions:
        case State::Records:
        case State::Settings:
        case State::HowTo:
            if (IsKeyPressed(KEY_ESCAPE)) {
                audio_.play(Sfx::Back);
                goTo(State::MainMenu);
            }
            break;
        case State::Playing:
            if (dead_) break;
            if (tutorialActive_ && IsKeyPressed(KEY_TAB)) {
                finishTutorial(true);
                ui_.pushToast("TUTORIAL SKIPPED", "Replay it any time from Settings", Pal::Muted, 3.2f);
                break;
            }
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
                state_ = State::Paused;
                ui_.beginScreen(ScreenId::Paused);
                audio_.play(Sfx::Click);
            } else if (IsKeyPressed(KEY_R)) {
                requestNewRun();
            }
            break;
        case State::Paused:
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
                state_ = State::Playing;
                ui_.beginScreen(ScreenId::Playing);
                audio_.play(Sfx::Back);
                audio_.setMusic(shift_.dimension() == Dimension::Normal ? MusicTrack::Normal : MusicTrack::Shadow);
            } else if (IsKeyPressed(KEY_R)) {
                requestNewRun();
            } else if (IsKeyPressed(KEY_M)) {
                goTo(State::MainMenu);
            }
            break;
        case State::GameOver:
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_R) ||
                IsKeyPressed(KEY_SPACE)) {
                requestNewRun();
            } else if (IsKeyPressed(KEY_ESCAPE)) {
                audio_.play(Sfx::Back);
                goTo(State::MainMenu);
            }
            break;
    }
}

void Game::handleUiResult(const UiResult& res) {
    if (!res.any() || fadePhase_ == 1) return;

    switch (res.action) {
        case UiAction::EnterMenu:
            // The click sound is played where the input is detected (drawHome).
            goTo(State::MainMenu);
            break;
        case UiAction::Play:
            requestNewRun();
            break;
        case UiAction::OpenCharacters:
            goTo(State::Characters);
            break;
        case UiAction::OpenMissions:
            SaveSystem::refreshMissionsIfNeeded(save_);
            goTo(State::Missions);
            break;
        case UiAction::OpenRecords:
            goTo(State::Records);
            break;
        case UiAction::OpenSettings:
            goTo(State::Settings);
            break;
        case UiAction::OpenHowTo:
            goTo(State::HowTo);
            break;
        case UiAction::Quit:
            flushSave();
            done_ = true;
            break;
        case UiAction::Back:
            audio_.play(Sfx::Back);
            goTo(State::MainMenu);
            break;
        case UiAction::SelectCharacter:
            if (res.index >= 0 && res.index < CHARACTER_COUNT && save_.unlockedChars[static_cast<size_t>(res.index)]) {
                if (save_.selectedCharacter != res.index) {
                    save_.selectedCharacter = res.index;
                    saveDirty_ = true;
                    saveDelay_ = 0.4f;
                    audio_.play(Sfx::Unlock);
                }
            }
            break;
        case UiAction::UnlockCharacter: {
            std::vector<int> extra;
            if (res.index >= 0 && res.index < CHARACTER_COUNT &&
                SaveSystem::unlockCharacter(save_, res.index, &extra)) {
                const CharacterDef& ch = Characters()[static_cast<size_t>(res.index)];
                audio_.play(Sfx::Unlock);
                ui_.pushToast(std::string("RUNNER UNLOCKED // ") + ch.name,
                             std::string(ch.title) + " joins the roster", Pal::Gold, 4.2f);
                for (int a : extra) {
                    if (a < 0 || a >= ACHIEVEMENT_COUNT) continue;
                    audio_.play(Sfx::Achievement);
                    ui_.pushToast(std::string("ACHIEVEMENT // ") + AchievementDefs()[static_cast<size_t>(a)].title,
                                 AchievementDefs()[static_cast<size_t>(a)].desc, Pal::Violet, 4.2f);
                }
                saveDirty_ = true;
                saveDelay_ = 0.3f;
            } else {
                audio_.play(Sfx::ShiftDenied);
            }
            break;
        }
        case UiAction::ClaimMission: {
            int reward = 0;
            if (SaveSystem::claimMission(save_, res.index, &reward)) {
                audio_.play(Sfx::MissionClaim);
                ui_.pushToast("MISSION CLAIMED", "+" + FormatInt(reward) + " coins added to your wallet", Pal::Gold,
                              3.6f);
                saveDirty_ = true;
                saveDelay_ = 0.3f;
            }
            break;
        }
        case UiAction::TogglePause:
            if (state_ == State::Playing && !dead_) {
                state_ = State::Paused;
                ui_.beginScreen(ScreenId::Paused);
                audio_.play(Sfx::Click);
            }
            break;
        case UiAction::Resume:
            if (state_ == State::Paused) {
                state_ = State::Playing;
                ui_.beginScreen(ScreenId::Playing);
                audio_.play(Sfx::Back);
                audio_.setMusic(shift_.dimension() == Dimension::Normal ? MusicTrack::Normal : MusicTrack::Shadow);
            }
            break;
        case UiAction::Restart:
            requestNewRun();
            break;
        case UiAction::MainMenu:
            audio_.play(Sfx::Back);
            goTo(State::MainMenu);
            break;
        case UiAction::SettingsChanged: {
            audio_.applySettings(save_.settings);
            if (save_.settings.fullscreen != IsWindowFullscreen()) ToggleFullscreen();
            saveDirty_ = true;
            saveDelay_ = 0.4f;
            break;
        }
        case UiAction::ToggleFullscreen:
            save_.settings.fullscreen = !IsWindowFullscreen();
            ToggleFullscreen();
            saveDirty_ = true;
            saveDelay_ = 0.1f;
            break;
        case UiAction::ReplayTutorial:
            save_.tutorialDone = false;
            saveDirty_ = true;
            saveDelay_ = 0.2f;
            requestNewRun();
            break;
        case UiAction::None:
            break;
    }
}

void Game::update(float dt) {
    dt = ClampT(dt, 0.0f, 0.1f);
    destRect_ = computeDestRect();
    const Vector2 mouse = GetMousePosition();
    const bool inside = CheckCollisionPointRec(mouse, destRect_);
    pointer_ = mapPointer();
    mouseDownV_ = IsMouseButtonDown(MOUSE_BUTTON_LEFT) && inside;
    mousePressedV_ = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && inside;
    if (opt_.tour) {
        // Scripted screenshots must not show accidental hover highlights from wherever the OS cursor sits.
        pointer_ = {-1000.0f, -1000.0f};
        mouseDownV_ = false;
        mousePressedV_ = false;
    }

    audio_.update(dt, state_ == State::Paused || state_ == State::GameOver);

    handleGlobalKeys();

    // Screen fade / deferred state change.
    if (fadePhase_ == 1) {
        fadeAlpha_ += dt / SCREEN_FADE_TIME;
        if (fadeAlpha_ >= 1.0f) {
            fadeAlpha_ = 1.0f;
            fadePhase_ = 2;
            if (pending_) {
                std::function<void()> fn = std::move(pending_);
                pending_ = nullptr;
                fn();
            }
        }
    } else if (fadePhase_ == 2) {
        fadeAlpha_ -= dt / SCREEN_FADE_TIME;
        if (fadeAlpha_ <= 0.0f) {
            fadeAlpha_ = 0.0f;
            fadePhase_ = 0;
        }
    }

    switch (state_) {
        case State::Home:
        case State::MainMenu:
        case State::Characters:
        case State::Missions:
        case State::Records:
        case State::Settings:
        case State::HowTo:
            updateMenus(dt);
            if (opt_.tour) updateTour(dt);
            break;
        case State::Playing:
            // The tour and autoplay drivers may trigger restarts (fadePhase_ == 1), in which case the
            // ordinary run simulation is paused until the new run has been started.
            if (opt_.tour) updateTour(dt);
            if (opt_.autoplay) updateAutoplay(dt);
            if (fadePhase_ != 1 && state_ == State::Playing) updateRun(dt);
            if (state_ == State::Playing && opt_.tutorialTest) updateTutorialTest(dt);
            break;
        case State::Paused:
            if (opt_.tour) updateTour(dt);
            break;
        case State::GameOver:
            if (opt_.tour) updateTour(dt);
            else if (opt_.autoplay) updateAutoplay(dt);
            break;
    }

    if (saveDirty_) {
        saveDelay_ -= dt;
        if (saveDelay_ <= 0.0f) flushSave();
    }
}

void Game::drawMenuBackground() {
    envPoolCount_ = ClampT(SaveSystem::unlockedEnvironmentCount(save_), 1, ENV_COUNT);
    const float cycle = 17.0f;
    const int idx = static_cast<int>(menuTime_ / cycle) % envPoolCount_;
    const float inCycle = std::fmod(menuTime_, cycle);
    const int prev = (idx + envPoolCount_ - 1) % envPoolCount_;
    const float fade = Clamp01(inCycle / 1.8f);
    const float blend = 0.5f - 0.5f * std::cos(menuTime_ * 0.32f);
    const float speedRatio = 0.42f + 0.08f * std::sin(menuTime_ * 0.4f);

    const EnvDef& env = Environments()[static_cast<size_t>(idx)];
    bg_.draw(assets_, env, idx, prev, fade, blend, menuScroll_, menuTime_, speedRatio);
    bg_.drawOverlay(assets_, blend, menuTime_, 0.0f, 0.0f, speedRatio);
}

void Game::drawRunWorld() {
    const int eIdx = ClampT(envIndex_, 0, ENV_COUNT - 1);
    const EnvDef& env = Environments()[static_cast<size_t>(eIdx)];
    const float blend = shift_.blend();
    const float speedRatio = Clamp01((speed_ - BASE_SPEED) / (MAX_SPEED - BASE_SPEED));
    const int characterIndex = ClampT(save_.selectedCharacter, 0, CHARACTER_COUNT - 1);
    const CharacterDef& ch = Characters()[static_cast<size_t>(characterIndex)];

    bg_.draw(assets_, env, eIdx, ClampT(prevEnvIndex_, 0, ENV_COUNT - 1), envFade_, blend, worldScroll_, worldTime_,
             speedRatio);

    // back-layer particles (behind obstacles and the runner)
    particles_.draw(assets_, false);

    const int playerLane = player_.currentLane();
    const std::vector<Obstacle>& obstacles = world_.obstacles();
    const std::vector<Pickup>& pickups = world_.pickups();

    RunnerVisuals visuals;
    visuals.shieldActive = powerups_.hasShield();
    visuals.magnetActive = powerups_.magnetActive();
    visuals.speedActive = powerups_.speedActive();
    visuals.shieldPulse = powerups_.shieldPulse();
    visuals.invulnTimer = 0.0f;

    // Painter's order: far lane first, near lane last. Within a lane: hazards, the runner, pickups.
    for (int lane = LANE_COUNT - 1; lane >= 0; --lane) {
        for (const Obstacle& o : obstacles) {
            if (o.lane != lane) continue;
            if (o.x < -170.0f || o.x > SPAWN_X + 120.0f) continue;
            const float a = ObstacleVisibility(o.dimMask, blend);
            if (a <= 0.02f) continue;
            DrawObstacle(assets_, o, env, blend, worldTime_, a);
        }

        if (lane == playerLane) {
            player_.draw(assets_, ch, visuals, blend, worldTime_);
        }

        for (const Pickup& p : pickups) {
            if (p.lane != lane) continue;
            if (p.x < -80.0f || p.x > SPAWN_X + 80.0f) continue;
            const float a = PickupVisibility(p.dimMask, blend);
            if (a <= 0.02f) continue;
            DrawPickup(assets_, p, env, blend, worldTime_, a);
        }
    }

    // front-layer particles + floating score texts
    particles_.draw(assets_, true);
    particles_.drawTexts(assets_);

    bg_.drawOverlay(assets_, blend, worldTime_, shift_.transitionKick(), hurtFlash_, speedRatio);
}

void Game::drawFade() {
    if (fadeAlpha_ <= 0.001f) return;
    DrawRectangleRec({0.0f, 0.0f, static_cast<float>(SCREEN_W), static_cast<float>(SCREEN_H)},
                     Color{3, 4, 12, static_cast<unsigned char>(ClampT(fadeAlpha_, 0.0f, 1.0f) * 255.0f)});
}

void Game::drawFpsCounter() {
    if (!save_.settings.showFps && !opt_.autoplay) return;
    const int fps = GetFPS();
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%d FPS", fps);
    const int h = GetScreenHeight();
    DrawRectangle(6, h - 30, 92, 24, Color{0, 0, 0, 150});
    DrawText(buf, 14, h - 26, 18, fps >= 55 ? Color{140, 255, 180, 235} : Color{255, 200, 110, 235});
}

void Game::render() {
    if (!windowReady_) return;

    BeginDrawing();
    ClearBackground(Color{2, 3, 8, 255});

    if (targetReady_) {
        BeginTextureMode(target_);
        ClearBackground(Pal::Ink);

        const bool runView = (state_ == State::Playing || state_ == State::Paused || state_ == State::GameOver);
        if (runView) {
            Camera2D cam{};
            cam.offset = {0.0f, 0.0f};
            cam.target = {0.0f, 0.0f};
            cam.rotation = 0.0f;
            cam.zoom = 1.0f;
            if (trauma_ > 0.005f && save_.settings.screenShake) {
                const float amp = Clamp01(trauma_) * Clamp01(trauma_) * 18.0f;
                shakeSeed_ = shakeSeed_ * 1664525u + 1013904223u;
                const float rx = static_cast<float>((shakeSeed_ >> 9) & 0xFFFF) / 32767.5f - 1.0f;
                shakeSeed_ = shakeSeed_ * 1664525u + 1013904223u;
                const float ry = static_cast<float>((shakeSeed_ >> 9) & 0xFFFF) / 32767.5f - 1.0f;
                cam.offset = {rx * amp, ry * amp};
            }
            BeginMode2D(cam);
            drawRunWorld();
            EndMode2D();
        } else {
            drawMenuBackground();
        }

        ui_.beginFrame(assets_, audio_, pointer_, mouseDownV_, mousePressedV_);
        UiResult res;
        switch (state_) {
            case State::Home: res = ui_.drawHome(save_, menuTime_); break;
            case State::MainMenu: res = ui_.drawMainMenu(save_, menuTime_); break;
            case State::Characters: res = ui_.drawCharacterSelect(save_, menuTime_); break;
            case State::Missions: res = ui_.drawMissions(save_, menuTime_); break;
            case State::Records: res = ui_.drawRecords(save_, menuTime_); break;
            case State::Settings: res = ui_.drawSettings(save_, menuTime_); break;
            case State::HowTo: res = ui_.drawHowToPlay(menuTime_); break;
            case State::Playing: res = ui_.drawHud(save_, buildHud(), worldTime_); break;
            case State::Paused: res = ui_.drawPause(save_, stats_, worldTime_); break;
            case State::GameOver: res = ui_.drawGameOver(save_, gameOverInfo_, worldTime_); break;
        }
        ui_.drawToasts();
        ui_.endFrame(ClampT(GetFrameTime(), 0.0f, 0.1f));
        drawFade();
        EndTextureMode();

        const Rectangle dest = computeDestRect();
        ClearBackground(Color{2, 3, 8, 255});
        DrawTexturePro(target_.texture, {0.0f, 0.0f, static_cast<float>(SCREEN_W), -static_cast<float>(SCREEN_H)},
                       dest, {0.0f, 0.0f}, 0.0f, WHITE);
        drawFpsCounter();
        capturePendingShot();
        EndDrawing();

        handleUiResult(res);
    } else {
        EndDrawing();
    }
}

} // namespace rr
