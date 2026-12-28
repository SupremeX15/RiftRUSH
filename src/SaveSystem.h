#pragma once
#include "Types.h"
#include <string>
#include <vector>

namespace rr {

class SaveSystem {
public:
    explicit SaveSystem(const std::string& overrideDir = "");

    SaveData load() const;
    bool save(const SaveData& data) const;

    const std::string& savePath() const { return savePath_; }
    const std::string& lastError() const { return lastError_; }

    // --- progression rules (pure helpers, unit-testable) ---
    static std::string todayKey();
    static void refreshMissionsIfNeeded(SaveData& data, const std::string& dateKey = "");
    static std::vector<int> recordRun(SaveData& data, const RunStats& run, const CharacterDef& character,
                                      const std::string& dateKey = "");
    static std::vector<int> evaluateAchievements(SaveData& data);
    static int achievementProgress(const SaveData& data, int kind);
    static bool unlockCharacter(SaveData& data, int index, std::vector<int>* newlyUnlockedAchievements = nullptr);
    static bool claimMission(SaveData& data, int index, int* rewardOut = nullptr);
    static int unlockedEnvironmentCount(const SaveData& data);

private:
    std::string savePath_;
    std::string backupPath_;
    std::string tempPath_;
    mutable std::string lastError_;
};

} // namespace rr
