#pragma once
#include "AssetManager.h"
#include "AudioManager.h"
#include "PowerUp.h"
#include "Types.h"
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace rr {

enum class UiAction {
    None,
    EnterMenu,
    Play,
    OpenCharacters,
    OpenMissions,
    OpenRecords,
    OpenSettings,
    OpenHowTo,
    Quit,
    Back,
    SelectCharacter,
    UnlockCharacter,
    ClaimMission,
    TogglePause,
    Resume,
    Restart,
    MainMenu,
    SettingsChanged,
    ToggleFullscreen,
    ReplayTutorial
};

struct UiResult {
    UiAction action = UiAction::None;
    int index = -1;
    bool any() const { return action != UiAction::None; }
};

enum class ScreenId {
    MainMenu = 0,
    Characters,
    Missions,
    Records,
    Settings,
    HowTo,
    Playing,
    Paused,
    GameOver,
    Home,
    Boot
};

struct HUDState {
    RunStats stats;
    int bestScore = 0;
    int combo = 0;
    float comboFraction = 0.0f;   // 0..1 remaining combo window
    float energy = 1.0f;          // 0..1 shift energy
    float shiftBlend = 0.0f;      // 0 normal .. 1 shadow
    int dimension = 0;            // 0 normal, 1 shadow
    float shiftDenied = 0.0f;     // flash when shift was refused
    float shiftKick = 0.0f;       // bell during shift transition
    float dashCooldown = 0.0f;    // 0 ready .. 1 just used
    bool dashing = false;
    float hintTimer = 0.0f;       // >0 shows control hints
    int envIndex = 0;
    int prevEnvIndex = 0;
    float envFade = 1.0f;
    float envProgress = 0.0f;     // progress through current environment section 0..1
    PowerUpManager powerups;
    int characterIndex = 0;

    // First-run guided tutorial overlay
    bool tutorialActive = false;
    int tutorialStep = 0;          // 0..tutorialStepCount-1 (or count when finished)
    int tutorialStepCount = 5;
    bool tutorialPrompt = false;   // true while a hazard for the current step is in range
    float tutorialSuccess = 0.0f;  // 1 -> 0 flash after clearing a step
    float tutorialComplete = 0.0f; // seconds left on the completion banner
    bool tutorialMarker = false;   // world-space beacon above the upcoming hazard
    float tutorialMarkerX = 0.0f;
    float tutorialMarkerY = 0.0f;
};

struct GameOverInfo {
    RunStats stats;
    bool newBestScore = false;
    bool newBestDistance = false;
    bool enteredHighScores = false;
    int previousBestScore = 0;
    std::vector<std::string> highlights;
};

struct Toast {
    std::string title;
    std::string subtitle;
    Color color{255, 255, 255, 255};
    float life = 3.6f;
    float maxLife = 3.6f;
};

// Immediate-mode UI layer. Game forwards the virtual pointer every frame and calls the screen
// painters; painters both draw and handle clicks/keyboard, returning an action to the Game.
class UIManager {
public:
    UIManager();

    void beginFrame(const AssetManager& assets, AudioManager& audio, Vector2 pointer, bool mouseDown,
                    bool mousePressed);
    void endFrame(float dt);
    void beginScreen(ScreenId screen);
    ScreenId screen() const { return screen_; }
    float screenTime() const { return screenTime_; }

    void pushToast(const std::string& title, const std::string& subtitle, Color color, float life = 3.6f);
    void drawToasts();

    UiResult drawHome(const SaveData& save, float time);
    UiResult drawMainMenu(const SaveData& save, float time);
    UiResult drawCharacterSelect(SaveData& save, float time);
    UiResult drawMissions(SaveData& save, float time);
    UiResult drawRecords(const SaveData& save, float time);
    UiResult drawSettings(SaveData& save, float time);
    UiResult drawHowToPlay(float time);
    UiResult drawPause(const SaveData& save, const RunStats& run, float time);
    UiResult drawGameOver(const SaveData& save, const GameOverInfo& info, float time);
    UiResult drawHud(const SaveData& save, const HUDState& hud, float time);

    // Shared small helpers (also used by Game for prompts).
    void drawBackdropDim(float alpha);

private:
    // ---- text ----
    float textW(const Font& f, const std::string& s, float size, float spacing = 0.6f) const;
    void text(const Font& f, const std::string& s, Vector2 pos, float size, Color color, float spacing = 0.6f,
              bool shadow = false);
    void textCentered(const Font& f, const std::string& s, float cx, float y, float size, Color color,
                      float spacing = 0.6f, bool shadow = false);
    void textRight(const Font& f, const std::string& s, float rx, float y, float size, Color color,
                   float spacing = 0.6f, bool shadow = false);

    // ---- shapes ----
    void panel(Rectangle r, Color accent, float bgAlpha = 0.92f, float borderAlpha = 0.45f, float roundness = 0.07f);
    void glow(Rectangle r, Color color, float alpha);
    void accentBar(Rectangle r, Color color, float progress);

    // ---- widgets ----
    bool hit(Rectangle r) const;
    bool button(int id, Rectangle r, const std::string& label, Color accent, bool primary, float time, bool enabled = true,
                float fontSize = 26.0f, bool highlighted = false);
    bool slider(int id, Rectangle r, const std::string& label, float& value, Color accent, const char* valueSuffix = "%");
    bool toggle(int id, Rectangle r, const std::string& label, bool& value, Color accent);
    UiResult backButton(int id, float time, float y = 618.0f);
    float keyCap(const std::string& key, Vector2 pos, Color accent, float size = 20.0f);
    float drawCoinIcon(Vector2 center, float r, float time) const;

    // ---- screens ----
    void drawBackdrop(float time) const;
    void drawMainMenuDecor(const SaveData& save, float time);
    void drawScreenTitle(const std::string& title, const std::string& subtitle, float time);

    const AssetManager* assets_ = nullptr;
    AudioManager* audio_ = nullptr;
    Vector2 pointer_{-1000.0f, -1000.0f};
    bool mouseDown_ = false;
    bool mousePressed_ = false;
    int frameHover_ = -2;
    int lastHover_ = -2;
    int activeSlider_ = -1;
    ScreenId screen_ = ScreenId::Boot;
    float screenTime_ = 0.0f;
    std::unordered_map<int, float> hoverAnim_;
    std::deque<Toast> toasts_;
    float toastClock_ = 0.0f;
    int menuIndex_ = 0;
    float gameOverCount_ = 0.0f;
    float selectionFlash_ = 0.0f;
    int lastGameOverScore_ = -1;
};

} // namespace rr
