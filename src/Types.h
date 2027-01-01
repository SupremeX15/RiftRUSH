#pragma once
#include "Constants.h"
#include <array>
#include <string>

namespace rr {

enum class Dimension : int { Normal = 0, Shadow = 1 };
enum class ObstacleType : int { LowBarrier = 0, LaserGate = 1, HoverSentry = 2, Monolith = 3 };
enum class PickupType : int { Coin = 0, EnergyFragment = 1, ShadowPrism = 2, PowerUp = 3 };
enum class PowerUpType : int { Magnet = 0, Shield = 1, SpeedBoost = 2, EnergyRecharge = 3, ScoreMultiplier = 4, Count = 5 };

constexpr int DIM_NORMAL = 1;
constexpr int DIM_SHADOW = 2;
constexpr int DIM_BOTH = 3;

struct CharacterDef {
    const char* name;
    const char* title;
    int cost;
    int style;
    Color primary;
    Color secondary;
    Color accent;
    Color trail;
    const char* perk;
};

inline const std::array<CharacterDef, CHARACTER_COUNT>& Characters() {
    static const std::array<CharacterDef, CHARACTER_COUNT> defs = {{
        {"NOVA", "Rift Cadet", 0, 0, {38, 214, 255, 255}, {28, 42, 112, 255}, {255, 228, 92, 255}, {62, 230, 255, 255}, "Balanced silhouette"},
        {"VOLT", "Static Runner", 150, 1, {255, 208, 58, 255}, {76, 42, 14, 255}, {255, 112, 48, 255}, {255, 214, 92, 255}, "Spiked crown / hot trail"},
        {"WRAITH", "Void Stalker", 350, 2, {192, 104, 255, 255}, {38, 18, 78, 255}, {92, 242, 255, 255}, {192, 104, 255, 255}, "Hooded cloak / phase core"},
        {"EMBER", "Plasma Bruiser", 600, 3, {255, 92, 96, 255}, {48, 14, 26, 255}, {255, 182, 72, 255}, {255, 122, 70, 255}, "Heavy armor / ember trail"},
    }};
    return defs;
}

struct RunStats {
    int score = 0;
    int coins = 0;
    int prisms = 0;
    int energyFragments = 0;
    int powerups = 0;
    int nearMisses = 0;
    int shifts = 0;
    int maxCombo = 0;
    int obstaclesDodged = 0;
    float distanceMeters = 0.0f;
    float time = 0.0f;
};

struct PowerUpIconInfo {
    const char* name;
    const char* shortName;
    const char* desc;
    Color color;
};

inline PowerUpIconInfo PowerUpInfo(PowerUpType t) {
    switch (t) {
        case PowerUpType::Magnet:          return {"MAGNET", "MAG", "Pulls in nearby collectibles", {62, 230, 255, 255}};
        case PowerUpType::Shield:          return {"SHIELD", "SHD", "Absorbs one collision", {92, 255, 168, 255}};
        case PowerUpType::SpeedBoost:      return {"SPEED BOOST", "SPD", "Increases run speed", {255, 214, 92, 255}};
        case PowerUpType::EnergyRecharge:  return {"RECHARGE", "NRG", "Instantly restores Shift energy", {162, 107, 255, 255}};
        case PowerUpType::ScoreMultiplier: return {"SCORE X2", "X2", "Doubles points earned", {255, 108, 190, 255}};
        default:                           return {"", "", "", WHITE};
    }
}

struct EnvDef {
    const char* name;
    const char* shadowName;
    const char* subtitle;
    Color skyTopN, skyMidN, skyBotN;
    Color skyTopS, skyMidS, skyBotS;
    Color farTint, nearTint;
    Color accentN, accentS;
    Color accent2N, accent2S;
    Color fogN, fogS;
    Color laneN, laneS;
    int motif; // 0 ringed planet, 1 binary moons, 2 eclipse sun, 3 halo gate
};

inline const std::array<EnvDef, ENV_COUNT>& Environments() {
    static const std::array<EnvDef, ENV_COUNT> envs = {{
        {"NEON HARBOR", "CRIMSON HARBOR", "Tidal city // Sector 01",
         {5, 6, 28, 255}, {28, 15, 74, 255}, {82, 26, 112, 255},
         {18, 3, 14, 255}, {70, 10, 36, 255}, {128, 22, 52, 255},
         {110, 80, 210, 255}, {70, 35, 120, 255},
         {62, 230, 255, 255}, {255, 92, 60, 255},
         {255, 91, 205, 255}, {255, 190, 66, 255},
         {62, 60, 170, 255}, {150, 30, 70, 255},
         {34, 42, 108, 255}, {72, 18, 48, 255}, 0},
        {"ION GARDENS", "ASH WILDS", "Bio-circuit reserve // Sector 02",
         {2, 16, 28, 255}, {6, 52, 62, 255}, {18, 102, 96, 255},
         {16, 10, 5, 255}, {58, 34, 12, 255}, {118, 68, 20, 255},
         {35, 105, 110, 255}, {80, 48, 22, 255},
         {55, 245, 193, 255}, {255, 170, 60, 255},
         {109, 232, 255, 255}, {255, 107, 53, 255},
         {16, 100, 110, 255}, {118, 66, 24, 255},
         {10, 48, 66, 255}, {58, 32, 14, 255}, 1},
        {"SOLAR FOUNDRY", "AZURE FOUNDRY", "Orbital forge // Sector 03",
         {20, 6, 30, 255}, {78, 18, 66, 255}, {168, 52, 92, 255},
         {4, 10, 32, 255}, {12, 32, 84, 255}, {24, 74, 138, 255},
         {110, 42, 100, 255}, {24, 44, 100, 255},
         {255, 170, 58, 255}, {79, 184, 255, 255},
         {255, 94, 138, 255}, {141, 125, 255, 255},
         {150, 50, 90, 255}, {24, 66, 130, 255},
         {76, 26, 64, 255}, {16, 34, 76, 255}, 2},
        {"ZENITH CORE", "NULL HEART", "The last signal // Sector 04",
         {8, 8, 36, 255}, {34, 24, 102, 255}, {88, 56, 148, 255},
         {2, 10, 10, 255}, {8, 38, 32, 255}, {16, 78, 58, 255},
         {70, 62, 170, 255}, {14, 66, 54, 255},
         {255, 224, 138, 255}, {109, 255, 92, 255},
         {143, 181, 255, 255}, {42, 255, 200, 255},
         {100, 80, 190, 255}, {14, 86, 66, 255},
         {32, 34, 100, 255}, {10, 42, 36, 255}, 3},
    }};
    return envs;
}

struct AchievementDef {
    const char* title;
    const char* desc;
    int goal;
    int kind; // 0 totalShifts, 1 totalPrisms, 2 totalNearMisses, 3 bestCombo, 4 bestDistance, 5 bestDistance, 6 bestScore, 7 lifetimeCoins, 8 allChars, 9 totalPowerups
};

inline const std::array<AchievementDef, ACHIEVEMENT_COUNT>& AchievementDefs() {
    static const std::array<AchievementDef, ACHIEVEMENT_COUNT> defs = {{
        {"FIRST RIFT", "Shift between dimensions", 1, 0},
        {"SHADOW RUNNER", "Collect 10 Shadow Prisms", 10, 1},
        {"CLOSE CALLS", "Perform 25 near-misses", 25, 2},
        {"COMBO ARCHITECT", "Reach a x5 near-miss combo", 5, 3},
        {"MILE MARKER", "Run 1,000 m in a single run", 1000, 4},
        {"VOID MARATHON", "Run 3,000 m in a single run", 3000, 5},
        {"SCORE HUNTER", "Score 10,000 in a single run", 10000, 6},
        {"COIN HOARDER", "Collect 250 lifetime coins", 250, 7},
        {"FULL ROSTER", "Unlock every runner", 4, 8},
        {"OVERCHARGED", "Collect 20 power-ups", 20, 9},
    }};
    return defs;
}

struct MissionTemplate {
    const char* name;
    const char* desc;
    int goal;
    int reward;
    int kind; // 0 coins, 1 nearMisses, 2 shifts, 3 prisms, 4 distance(max), 5 powerups, 6 score(max), 7 combo(max)
};

inline const std::array<MissionTemplate, 8>& MissionTemplates() {
    static const std::array<MissionTemplate, 8> t = {{
        {"COIN RUSH", "Collect {n} coins", 30, 60, 0},
        {"CLOSE CALLS", "Perform {n} near-misses", 6, 80, 1},
        {"PHASE WALKER", "Reality Shift {n} times", 8, 70, 2},
        {"PRISM HUNTER", "Collect {n} Shadow Prisms", 5, 100, 3},
        {"LONG HAUL", "Travel {n} m in a single run", 500, 90, 4},
        {"POWER SURGE", "Collect {n} power-ups", 3, 75, 5},
        {"HIGH ROLLER", "Score {n} points in a single run", 4000, 100, 6},
        {"CHAIN REACTION", "Reach a x{n} near-miss combo", 5, 90, 7},
    }};
    return t;
}

struct HighScoreEntry {
    int score = 0;
    float distance = 0.0f;
    int coins = 0;
    std::string character;
    std::string date;
};

struct MissionState {
    int templateId = -1;
    int progress = 0;
    int goal = 0;
    int reward = 0;
    bool claimed = false;
};

struct SettingsData {
    float masterVolume = 0.8f;
    float musicVolume = 0.55f;
    float sfxVolume = 0.85f;
    bool screenShake = true;
    bool showFps = false;
    bool fullscreen = false;
};

struct SaveData {
    int version = 2;
    int totalCoins = 0;         // spendable wallet
    int lifetimeCoins = 0;      // collected (achievement/missions)
    int selectedCharacter = 0;
    std::array<bool, CHARACTER_COUNT> unlockedChars = {true, false, false, false};
    int bestScore = 0;
    float bestDistance = 0.0f;
    int totalRuns = 0;
    float totalDistance = 0.0f;
    int totalNearMisses = 0;
    int totalShifts = 0;
    int totalPrisms = 0;
    int totalPowerups = 0;
    int bestCombo = 0;
    bool tutorialDone = false;  // first-run guided tutorial shown once (replayable from Settings)
    int highestUnlockedEnv = 1; // 1..ENV_COUNT
    std::array<HighScoreEntry, HIGHSCORE_COUNT> highScores;
    SettingsData settings;
    std::string missionDate;
    std::array<MissionState, MISSION_COUNT> missions;
    std::array<int, ACHIEVEMENT_COUNT> achievementProgress{};
    std::array<bool, ACHIEVEMENT_COUNT> achievements{};
};

} // namespace rr
