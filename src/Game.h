#pragma once
#include "AssetManager.h"
#include "AudioManager.h"
#include "Background.h"
#include "Obstacle.h"
#include "ParticleSystem.h"
#include "Pickup.h"
#include "Player.h"
#include "PowerUp.h"
#include "RealityShift.h"
#include "SaveSystem.h"
#include "UIManager.h"
#include "Utils.h"
#include "WorldGenerator.h"
#include <functional>
#include <string>

namespace rr {

struct LaunchOptions {
    bool selfTestOnly = false;
    bool autoplay = false;
    bool tour = false;
    bool tutorialTest = false;
    bool god = false;
    float runSeconds = 25.0f;
    unsigned int seed = 20261228u;
    std::string shotDir;
    std::string saveDir; // optional profile directory override (used by QA drivers)
    bool uncapped = false;
};

class Game {
public:
    Game();
    int run(const LaunchOptions& opt);

private:
    enum class State { Home, MainMenu, Characters, Missions, Records, Settings, HowTo, Playing, Paused, GameOver };
    static ScreenId ScreenFor(State s);

    // ---- lifecycle / infrastructure (Game.cpp) ----
    bool init();
    void shutdown();
    Rectangle computeDestRect() const;
    Vector2 mapPointer() const;
    void update(float dt);
    void render();
    void handleUiResult(const UiResult& res);
    void handleGlobalKeys();
    void flushSave();
    void goTo(State s);
    void requestNewRun();
    void enterState(State s);
    void startTransition(std::function<void()> fn);
    void updateMenus(float dt);
    void drawMenuBackground();
    void drawRunWorld();
    void drawFade();
    void drawFpsCounter();

    // ---- run simulation (GameRun.cpp) ----
    void startRun();
    void updateRun(float dt);
    void updateBot(float dt, PlayerInput& in);
    void readPlayerInput(PlayerInput& in);
    void handlePlayerEvents(const PlayerEvents& ev);
    void tryShift();
    void processPickups(float dt);
    void collectPickup(Pickup& p);
    void processObstacles(float dt);
    void registerNearMiss(const Obstacle& o);
    void triggerDeath();
    void finishRun();
    void setupTutorialWorld();
    void updateTutorial(float dt, bool dashStarted);
    void finishTutorial(bool skipped);
    void emitAmbient(float dt);
    int comboMultiplier() const { return 1 + std::min(combo_, 4); }
    void addScore(float points);
    HUDState buildHud() const;

    // ---- QA drivers (GameQa.cpp) ----
    void updateTour(float dt);
    void setupTour();
    void scheduleShot(const std::string& name);
    void capturePendingShot();
    void updateAutoplay(float dt);
    void onAutoplayRunEnded();
    void logAutoplayProgress(bool finalSummary);
    void updateTutorialTest(float dt);

    // options
    LaunchOptions opt_;
    bool done_ = false;
    bool windowReady_ = false;
    int qaExitCode_ = 0;

    // resources
    AssetManager assets_;
    AudioManager audio_;
    SaveSystem saves_;
    SaveData save_;
    UIManager ui_;
    Background bg_;
    ParticleSystem particles_;
    WorldGenerator world_;
    Player player_;
    PowerUpManager powerups_;
    RealityShift shift_;
    RenderTexture2D target_{};
    bool targetReady_ = false;
    Rectangle destRect_{0, 0, SCREEN_W, SCREEN_H};
    Vector2 pointer_{-1000.0f, -1000.0f};
    bool mouseDownV_ = false;
    bool mousePressedV_ = false;
    bool cursorHidden_ = false;

    // state / transitions
    State state_ = State::MainMenu;
    float fadeAlpha_ = 0.0f;
    int fadePhase_ = 0; // 0 idle, 1 fade out, 2 fade in
    std::function<void()> pending_;
    bool saveDirty_ = false;
    float saveDelay_ = 0.0f;
    unsigned int sessionRuns_ = 0;

    // ambient menu background
    float menuTime_ = 0.0f;
    float menuScroll_ = 0.0f;

    // run state
    RunStats stats_;
    GameOverInfo gameOverInfo_;
    float speed_ = BASE_SPEED;
    float difficulty_ = 0.0f;
    float worldScroll_ = 0.0f;
    float worldTime_ = 0.0f;
    float scoreF_ = 0.0f;
    int combo_ = 0;
    float comboTimer_ = 0.0f;
    int envIndex_ = 0;
    int prevEnvIndex_ = 0;
    float envFade_ = 1.0f;
    int envPoolCount_ = 1;
    float envProgress_ = 0.0f;
    float hintTimer_ = 0.0f;
    // first-run guided tutorial (driven by upcoming hazards)
    bool tutorialActive_ = false;
    int tutorialStep_ = 0;
    bool tutorialLaneWallSpawned_ = false;
    bool tutorialShiftWallConfigured_ = false;
    float tutorialSuccessTimer_ = 0.0f;
    float tutorialCompleteTimer_ = 0.0f;
    bool tutorialPromptVisible_ = false;
    bool tutorialMarkerOn_ = false;
    float tutorialMarkerX_ = 0.0f;
    float tutorialMarkerY_ = 0.0f;
    bool forceTutorial_ = false; // QA: next startRun() must run the guided tutorial
    bool dead_ = false;
    float deathTimer_ = 0.0f;
    float trauma_ = 0.0f;
    float hurtFlash_ = 0.0f;
    unsigned int shakeSeed_ = 1;
    float trailTimer_ = 0.0f;
    float moteTimer_ = 0.0f;
    bool godMode_ = false;

    // bot
    bool botEnabled_ = false;
    float botJumpHold_ = 0.0f;
    float botSlideHold_ = 0.0f;
    float botShiftTimer_ = 4.0f;
    bool botShiftRequest_ = false;

    // QA: tour
    int tourStep_ = 0;
    float tourTimer_ = 0.0f;
    float tourRunTime_ = 0.0f;
    bool tourShifted_ = false;
    int tourFlags_ = 0;
    bool tourJumpRequest_ = false;
    float tourJumpHold_ = 0.0f;
    bool tourSlideRequest_ = false;
    float tourSlideHold_ = 0.0f;
    int tourLaneWish_ = -1;
    int tourNearState_ = 0;   // 1 = holding the runway to script a clean near miss
    int tourNearLane_ = 0;
    int tourNearType_ = 0;
    int tourDodgeDir_ = 0;
    float tourDodgeTimer_ = 0.0f;
    std::string pendingShot_;

    // QA: tutorial-test
    float tutorialTestTime_ = 0.0f;
    int tutorialTestLastStep_ = -1;
    bool tutorialTestFailed_ = false;

    // QA: autoplay
    float autoTime_ = 0.0f;
    float autoLogTimer_ = 0.0f;
    float autoRestartTimer_ = 0.0f;
    int autoRuns_ = 0;
    int autoDeaths_ = 0;
    int autoTotalCoins_ = 0;
    int autoTotalNearMisses_ = 0;
    int autoTotalShifts_ = 0;
    int autoTotalPowerups_ = 0;
    int autoTotalPrisms_ = 0;
    float autoTotalDistance_ = 0.0f;
    float autoMaxDistance_ = 0.0f;
    int autoBestScore_ = 0;
    int autoMaxCombo_ = 0;
    int autoEnvsSeen_ = 0;
    double autoFpsAccum_ = 0.0;
    int autoFpsSamples_ = 0;
    float autoMinFps_ = 10000.0f;
    bool autoRunCounted_ = false;
};

} // namespace rr
