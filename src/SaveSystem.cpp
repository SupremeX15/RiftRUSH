#include "SaveSystem.h"
#include "Utils.h"
#include "raylib.h"
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace rr {
namespace fs = std::filesystem;

namespace {

std::string DefaultDataDir() {
    const char* appData = std::getenv("APPDATA");
    if (appData && appData[0] != '\0') {
        return (fs::path(appData) / "RiftRush").string();
    }
    const char* home = std::getenv("USERPROFILE");
    if (home && home[0] != '\0') return (fs::path(home) / ".riftrush").string();
    return (fs::current_path() / "RiftRushData").string();
}

std::vector<std::string> Split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == delim) { out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    out.push_back(cur);
    return out;
}

std::string JoinInts(const std::vector<int>& values) {
    std::string out;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) out.push_back(',');
        out += std::to_string(values[i]);
    }
    return out;
}

void ClampSettings(SettingsData& s) {
    s.masterVolume = Clamp01(s.masterVolume);
    s.musicVolume = Clamp01(s.musicVolume);
    s.sfxVolume = Clamp01(s.sfxVolume);
}

int MissionGoalFor(int templateId) {
    const auto& t = MissionTemplates()[static_cast<size_t>(ClampT(templateId, 0, 7))];
    return t.goal;
}

int MissionKindFor(int templateId) {
    return MissionTemplates()[static_cast<size_t>(ClampT(templateId, 0, 7))].kind;
}

void ApplyRunToMission(MissionState& m, const RunStats& run) {
    if (m.templateId < 0) return;
    const int kind = MissionKindFor(m.templateId);
    int value = 0;
    switch (kind) {
        case 0: value = run.coins; break;
        case 1: value = run.nearMisses; break;
        case 2: value = run.shifts; break;
        case 3: value = run.prisms; break;
        case 4: value = static_cast<int>(run.distanceMeters); break;
        case 5: value = run.powerups; break;
        case 6: value = run.score; break;
        case 7: value = run.maxCombo; break;
        default: break;
    }
    if (kind == 4 || kind == 6 || kind == 7) m.progress = std::max(m.progress, value);
    else m.progress += value;
    m.progress = ClampT(m.progress, 0, m.goal);
}

void SetDefaultField(SaveData& d, const std::string& key, const std::string& val) {
    if (key == "version") d.version = std::max(1, StrToInt(val, 2));
    else if (key == "totalCoins") d.totalCoins = std::max(0, StrToInt(val, 0));
    else if (key == "lifetimeCoins") d.lifetimeCoins = std::max(0, StrToInt(val, 0));
    else if (key == "selectedCharacter") d.selectedCharacter = ClampT(StrToInt(val, 0), 0, CHARACTER_COUNT - 1);
    else if (key == "bestScore") d.bestScore = std::max(0, StrToInt(val, 0));
    else if (key == "bestDistance") d.bestDistance = std::max(0.0f, StrToFloat(val, 0.0f));
    else if (key == "totalRuns") d.totalRuns = std::max(0, StrToInt(val, 0));
    else if (key == "totalDistance") d.totalDistance = std::max(0.0f, StrToFloat(val, 0.0f));
    else if (key == "totalNearMisses") d.totalNearMisses = std::max(0, StrToInt(val, 0));
    else if (key == "totalShifts") d.totalShifts = std::max(0, StrToInt(val, 0));
    else if (key == "totalPrisms") d.totalPrisms = std::max(0, StrToInt(val, 0));
    else if (key == "totalPowerups") d.totalPowerups = std::max(0, StrToInt(val, 0));
    else if (key == "bestCombo") d.bestCombo = std::max(0, StrToInt(val, 0));
    else if (key == "tutorialDone") d.tutorialDone = StrToInt(val, 0) != 0;
    else if (key == "missionDate") d.missionDate = val;
    else if (key == "unlockedChars") {
        auto parts = Split(val, ',');
        for (int i = 0; i < CHARACTER_COUNT; ++i)
            d.unlockedChars[static_cast<size_t>(i)] = i < static_cast<int>(parts.size()) && StrToInt(parts[static_cast<size_t>(i)], 0) != 0;
    } else if (key == "achProgress" || key == "achUnlocked") {
        auto parts = Split(val, ',');
        for (int i = 0; i < ACHIEVEMENT_COUNT && i < static_cast<int>(parts.size()); ++i) {
            if (key == "achProgress") d.achievementProgress[static_cast<size_t>(i)] = std::max(0, StrToInt(parts[static_cast<size_t>(i)], 0));
            else d.achievements[static_cast<size_t>(i)] = StrToInt(parts[static_cast<size_t>(i)], 0) != 0;
        }
    } else if (key.rfind("highscore", 0) == 0) {
        int idx = StrToInt(key.substr(9), -1);
        auto p = Split(val, '|');
        if (idx >= 0 && idx < HIGHSCORE_COUNT && p.size() >= 5) {
            HighScoreEntry& e = d.highScores[static_cast<size_t>(idx)];
            e.score = std::max(0, StrToInt(p[0], 0));
            e.distance = std::max(0.0f, StrToFloat(p[1], 0.0f));
            e.coins = std::max(0, StrToInt(p[2], 0));
            e.character = p[3];
            e.date = p[4];
        }
    } else if (key.rfind("mission", 0) == 0 && key.rfind("missionDate", 0) != 0) {
        int idx = StrToInt(key.substr(7), -1);
        auto p = Split(val, '|');
        if (idx >= 0 && idx < MISSION_COUNT && p.size() >= 5) {
            MissionState& m = d.missions[static_cast<size_t>(idx)];
            m.templateId = StrToInt(p[0], -1);
            m.progress = std::max(0, StrToInt(p[1], 0));
            m.goal = std::max(1, StrToInt(p[2], 1));
            m.reward = std::max(0, StrToInt(p[3], 0));
            m.claimed = StrToInt(p[4], 0) != 0;
        }
    } else if (key == "settings.master") d.settings.masterVolume = StrToFloat(val, 0.8f);
    else if (key == "settings.music") d.settings.musicVolume = StrToFloat(val, 0.55f);
    else if (key == "settings.sfx") d.settings.sfxVolume = StrToFloat(val, 0.85f);
    else if (key == "settings.shake") d.settings.screenShake = StrToInt(val, 1) != 0;
    else if (key == "settings.showFps") d.settings.showFps = StrToInt(val, 0) != 0;
    else if (key == "settings.fullscreen") d.settings.fullscreen = StrToInt(val, 0) != 0;
}

bool ParseInto(const std::string& content, SaveData& data) {
    std::istringstream in(content);
    std::string line;
    int lines = 0;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        if (!key.empty()) { SetDefaultField(data, key, val); ++lines; }
    }
    return lines > 0 || content.empty();
}

void Sanitize(SaveData& d) {
    d.version = 2;
    d.totalCoins = std::max(0, d.totalCoins);
    d.lifetimeCoins = std::max(d.lifetimeCoins, 0);
    d.unlockedChars[0] = true; // Nova is always free
    d.selectedCharacter = ClampT(d.selectedCharacter, 0, CHARACTER_COUNT - 1);
    if (!d.unlockedChars[static_cast<size_t>(d.selectedCharacter)]) d.selectedCharacter = 0;
    ClampSettings(d.settings);
    d.bestDistance = std::max(0.0f, d.bestDistance);
    d.bestScore = std::max(0, d.bestScore);
    d.highestUnlockedEnv = SaveSystem::unlockedEnvironmentCount(d);
    for (auto& m : d.missions) {
        if (m.templateId < 0 || m.templateId >= static_cast<int>(MissionTemplates().size())) m.templateId = -1;
    }
}

} // namespace

SaveSystem::SaveSystem(const std::string& overrideDir) {
    fs::path dir = overrideDir.empty() ? fs::path(DefaultDataDir()) : fs::path(overrideDir);
    savePath_ = (dir / "save.dat").string();
    backupPath_ = savePath_ + ".bak";
    tempPath_ = savePath_ + ".tmp";
}

std::string SaveSystem::todayKey() {
    std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d%02d%02d", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    return buf;
}

void SaveSystem::refreshMissionsIfNeeded(SaveData& data, const std::string& dateKey) {
    const std::string key = dateKey.empty() ? todayKey() : dateKey;
    bool valid = data.missionDate == key;
    if (valid) {
        for (const auto& m : data.missions) {
            if (m.templateId < 0 || m.templateId >= static_cast<int>(MissionTemplates().size()) || m.goal <= 0) { valid = false; break; }
        }
    }
    if (valid) return;

    data.missionDate = key;
    // Deterministic shuffle seeded by the date, giving three distinct missions per day.
    unsigned int seed = 2166136261u;
    for (char c : key) { seed ^= static_cast<unsigned int>(c); seed *= 16777619u; }
    seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
    std::array<int, 8> pool = {0, 1, 2, 3, 4, 5, 6, 7};
    for (int i = 7; i > 0; --i) {
        seed = seed * 1664525u + 1013904223u;
        int j = static_cast<int>(seed % static_cast<unsigned int>(i + 1));
        std::swap(pool[static_cast<size_t>(i)], pool[static_cast<size_t>(j)]);
    }
    for (int i = 0; i < MISSION_COUNT; ++i) {
        const int tid = pool[static_cast<size_t>(i)];
        const auto& t = MissionTemplates()[static_cast<size_t>(tid)];
        MissionState& m = data.missions[static_cast<size_t>(i)];
        m.templateId = tid;
        m.goal = t.goal;
        m.reward = t.reward;
        m.progress = 0;
        m.claimed = false;
    }
}

int SaveSystem::unlockedEnvironmentCount(const SaveData& data) {
    int count = 1;
    for (int i = 1; i < ENV_COUNT; ++i) {
        if (data.bestDistance >= TIER_UNLOCK_METERS[i]) ++count;
    }
    return ClampT(count, 1, ENV_COUNT);
}

int SaveSystem::achievementProgress(const SaveData& d, int kind) {
    switch (kind) {
        case 0: return d.totalShifts;
        case 1: return d.totalPrisms;
        case 2: return d.totalNearMisses;
        case 3: return d.bestCombo;
        case 4: case 5: return static_cast<int>(d.bestDistance);
        case 6: return d.bestScore;
        case 7: return d.lifetimeCoins;
        case 8: {
            int n = 0;
            for (bool u : d.unlockedChars) if (u) ++n;
            return n;
        }
        case 9: return d.totalPowerups;
        default: return 0;
    }
}

std::vector<int> SaveSystem::evaluateAchievements(SaveData& data) {
    std::vector<int> newly;
    const auto& defs = AchievementDefs();
    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        const int progress = achievementProgress(data, defs[static_cast<size_t>(i)].kind);
        data.achievementProgress[static_cast<size_t>(i)] = ClampT(progress, 0, defs[static_cast<size_t>(i)].goal);
        if (!data.achievements[static_cast<size_t>(i)] && progress >= defs[static_cast<size_t>(i)].goal) {
            data.achievements[static_cast<size_t>(i)] = true;
            newly.push_back(i);
        }
    }
    return newly;
}

bool SaveSystem::unlockCharacter(SaveData& data, int index, std::vector<int>* newlyUnlocked) {
    if (index < 0 || index >= CHARACTER_COUNT) return false;
    if (data.unlockedChars[static_cast<size_t>(index)]) return true;
    const CharacterDef& ch = Characters()[static_cast<size_t>(index)];
    if (data.totalCoins < ch.cost) return false;
    data.totalCoins -= ch.cost;
    data.unlockedChars[static_cast<size_t>(index)] = true;
    data.selectedCharacter = index;
    auto newly = evaluateAchievements(data);
    if (newlyUnlocked) *newlyUnlocked = newly;
    return true;
}

bool SaveSystem::claimMission(SaveData& data, int index, int* rewardOut) {
    if (index < 0 || index >= MISSION_COUNT) return false;
    MissionState& m = data.missions[static_cast<size_t>(index)];
    if (m.templateId < 0 || m.claimed || m.progress < m.goal) return false;
    m.claimed = true;
    data.totalCoins += m.reward;
    if (rewardOut) *rewardOut = m.reward;
    return true;
}

std::vector<int> SaveSystem::recordRun(SaveData& data, const RunStats& run, const CharacterDef& character,
                                       const std::string& dateKey) {
    const std::string key = dateKey.empty() ? todayKey() : dateKey;
    data.totalCoins += std::max(0, run.coins);
    data.lifetimeCoins += std::max(0, run.coins);
    data.totalRuns += 1;
    data.totalDistance += std::max(0.0f, run.distanceMeters);
    data.totalNearMisses += std::max(0, run.nearMisses);
    data.totalShifts += std::max(0, run.shifts);
    data.totalPrisms += std::max(0, run.prisms);
    data.totalPowerups += std::max(0, run.powerups);
    data.bestCombo = std::max(data.bestCombo, run.maxCombo);
    data.bestDistance = std::max(data.bestDistance, run.distanceMeters);
    data.bestScore = std::max(data.bestScore, run.score);
    data.highestUnlockedEnv = unlockedEnvironmentCount(data);

    const std::string prettyDate = key.size() == 8 ? key.substr(0, 4) + "-" + key.substr(4, 2) + "-" + key.substr(6, 2) : key;
    if (run.score > 0) {
        HighScoreEntry entry;
        entry.score = run.score;
        entry.distance = run.distanceMeters;
        entry.coins = run.coins;
        entry.character = character.name;
        entry.date = prettyDate;
        int pos = -1;
        for (int i = 0; i < HIGHSCORE_COUNT; ++i) {
            if (entry.score > data.highScores[static_cast<size_t>(i)].score) { pos = i; break; }
        }
        if (pos >= 0) {
            for (int i = HIGHSCORE_COUNT - 1; i > pos; --i)
                data.highScores[static_cast<size_t>(i)] = data.highScores[static_cast<size_t>(i - 1)];
            data.highScores[static_cast<size_t>(pos)] = entry;
        }
    }

    refreshMissionsIfNeeded(data, key);
    for (auto& m : data.missions) ApplyRunToMission(m, run);
    return evaluateAchievements(data);
}

SaveData SaveSystem::load() const {
    lastError_.clear();
    SaveData data;
    bool loaded = false;

    auto tryFile = [&](const std::string& file) -> bool {
        std::ifstream in(file, std::ios::binary);
        if (!in) return false;
        std::ostringstream ss;
        ss << in.rdbuf();
        SaveData candidate;
        if (!ParseInto(ss.str(), candidate)) return false;
        data = candidate;
        return true;
    };

    if (tryFile(savePath_)) loaded = true;
    else if (tryFile(backupPath_)) {
        loaded = true;
        TraceLog(LOG_WARNING, "SAVE: primary save unreadable, recovered backup");
    }

    if (!loaded) {
        data = SaveData{};
        // fall through with defaults
    }
    Sanitize(data);
    refreshMissionsIfNeeded(data);
    return data;
}

bool SaveSystem::save(const SaveData& data) const {
    lastError_.clear();
    std::error_code ec;
    fs::create_directories(fs::path(savePath_).parent_path(), ec);
    if (ec) { lastError_ = "create_directories: " + ec.message(); return false; }

    std::ofstream out(tempPath_, std::ios::binary | std::ios::trunc);
    if (!out) { lastError_ = "cannot open temp save file"; return false; }
    out << "# RIFT RUSH save file v" << data.version << "\n";
    out << "version=" << data.version << "\n";
    out << "totalCoins=" << data.totalCoins << "\n";
    out << "lifetimeCoins=" << data.lifetimeCoins << "\n";
    out << "selectedCharacter=" << data.selectedCharacter << "\n";
    out << "unlockedChars=";
    for (int i = 0; i < CHARACTER_COUNT; ++i) out << (i ? "," : "") << (data.unlockedChars[static_cast<size_t>(i)] ? 1 : 0);
    out << "\n";
    out << "bestScore=" << data.bestScore << "\n";
    out << "bestDistance=" << FloatToStr(data.bestDistance, 2) << "\n";
    out << "totalRuns=" << data.totalRuns << "\n";
    out << "totalDistance=" << FloatToStr(data.totalDistance, 2) << "\n";
    out << "totalNearMisses=" << data.totalNearMisses << "\n";
    out << "totalShifts=" << data.totalShifts << "\n";
    out << "totalPrisms=" << data.totalPrisms << "\n";
    out << "totalPowerups=" << data.totalPowerups << "\n";
    out << "bestCombo=" << data.bestCombo << "\n";
    out << "tutorialDone=" << (data.tutorialDone ? 1 : 0) << "\n";
    out << "missionDate=" << data.missionDate << "\n";
    for (int i = 0; i < HIGHSCORE_COUNT; ++i) {
        const auto& e = data.highScores[static_cast<size_t>(i)];
        out << "highscore" << i << "=" << e.score << "|" << FloatToStr(e.distance, 1) << "|" << e.coins << "|"
            << e.character << "|" << e.date << "\n";
    }
    for (int i = 0; i < MISSION_COUNT; ++i) {
        const auto& m = data.missions[static_cast<size_t>(i)];
        out << "mission" << i << "=" << m.templateId << "|" << m.progress << "|" << m.goal << "|" << m.reward << "|" << (m.claimed ? 1 : 0) << "\n";
    }
    std::vector<int> ap(data.achievementProgress.begin(), data.achievementProgress.end());
    std::vector<int> au;
    for (bool b : data.achievements) au.push_back(b ? 1 : 0);
    out << "achProgress=" << JoinInts(ap) << "\n";
    out << "achUnlocked=" << JoinInts(au) << "\n";
    out << "settings.master=" << FloatToStr(data.settings.masterVolume, 4) << "\n";
    out << "settings.music=" << FloatToStr(data.settings.musicVolume, 4) << "\n";
    out << "settings.sfx=" << FloatToStr(data.settings.sfxVolume, 4) << "\n";
    out << "settings.shake=" << (data.settings.screenShake ? 1 : 0) << "\n";
    out << "settings.showFps=" << (data.settings.showFps ? 1 : 0) << "\n";
    out << "settings.fullscreen=" << (data.settings.fullscreen ? 1 : 0) << "\n";
    out.flush();
    out.close();
    if (!out) { lastError_ = "failed while writing save data"; return false; }

    fs::remove(backupPath_, ec);
    ec.clear();
    if (fs::exists(savePath_, ec)) fs::rename(savePath_, backupPath_, ec);
    ec.clear();
    fs::rename(tempPath_, savePath_, ec);
    if (ec) {
        // Fallback for filesystems where rename-over-existing is restricted.
        ec.clear();
        fs::copy_file(tempPath_, savePath_, fs::copy_options::overwrite_existing, ec);
        fs::remove(tempPath_, ec);
        if (ec) { lastError_ = "rename/copy failed: " + ec.message(); return false; }
    }
    return true;
}

} // namespace rr
