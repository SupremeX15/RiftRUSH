#pragma once
#include "Obstacle.h"
#include "Pickup.h"
#include <random>
#include <string>
#include <vector>

namespace rr {

struct ObstacleSpawn {
    ObstacleType type;
    float dx;
    int lane;
    int dimMask;
};

struct PickupSpawn {
    PickupType type;
    float dx;
    int lane;
    int dimMask;
    float height; // -1 => default hover height for the pickup type
    PowerUpType power;
};

struct Pattern {
    std::string name;
    int tier = 0;
    float length = 200.0f;   // baseX distance from this pattern's start to the next pattern's start (excluding gap)
    float gap = 170.0f;      // base breathing space before the next pattern (scaled by difficulty)
    float powerupDx = -1.0f; // safe slot for generator-injected power-up (-1 = none)
    int powerupLane = 1;
    bool challenge = false;  // contains a forced jump/slide section
    bool breather = false;   // no obstacles (used to pace generated runs)
    bool hasPrism = false;   // contains Shadow-only rewards
    std::vector<ObstacleSpawn> obstacles;
    std::vector<PickupSpawn> pickups;
};

// Hand-authored, invariant-tested obstacle patterns selected procedurally by difficulty.
// Every non-challenge wave leaves at least one clean lane per dimension; waves are >= 440 px apart,
// so even at maximum boost speed two lane changes fit between action points.
class WorldGenerator {
public:
    WorldGenerator();

    void reset(unsigned int seed);
    void update(float dt, float scrollSpeed, float difficulty);

    std::vector<Obstacle>& obstacles() { return obstacles_; }
    const std::vector<Obstacle>& obstacles() const { return obstacles_; }
    std::vector<Pickup>& pickups() { return pickups_; }
    const std::vector<Pickup>& pickups() const { return pickups_; }
    const std::vector<Pattern>& patterns() const { return patterns_; }

    int chunksSpawned() const { return chunksSpawned_; }
    int lastPatternIndex() const { return lastPattern_; }
    float nextSpawnCursor() const { return spawnCursor_; }
    size_t patternCount() const { return patterns_.size(); }

    // Deterministic helpers for tests and documentation.
    static std::vector<Pattern> BuildPatterns();
    static int MaxTierForDifficulty(float difficulty);
    static std::vector<std::string> ValidatePatterns(const std::vector<Pattern>& patterns);

    // Spawns a specific pattern at an arbitrary baseX (used by tests/tools; skips weighting).
    void spawnPatternForTest(int patternIndex, float baseX, float difficulty, bool allowPowerup = false);

    // ---- guided first-run tutorial ----
    // beginTutorial() clears the runway and pauses procedural spawning so the game can place a
    // hand-authored teaching sequence. Tagged obstacles are reported through Obstacle::tag.
    // endTutorial() removes any leftover tagged hazards and resumes the endless generator.
    void beginTutorial();
    void addTutorialObstacle(ObstacleType type, float x, int lane, int dimMask, int tag);
    void addTutorialPickup(PickupType type, float x, int lane, int dimMask, float height = -1.0f);
    void endTutorial();
    bool tutorialMode() const { return tutorialMode_; }

private:
    const Pattern& choosePattern(int maxTier);
    void spawn(const Pattern& pattern, float baseX, float difficulty);

    std::vector<Pattern> patterns_;
    std::vector<Obstacle> obstacles_;
    std::vector<Pickup> pickups_;
    std::mt19937 rng_;
    float spawnCursor_ = 1950.0f;
    float powerupCooldown_ = 650.0f;
    int lastPattern_ = -1;
    int lastTier_ = 0;
    int chunksSpawned_ = 0;
    int chunksSinceBreather_ = 10;
    bool lastWasChallenge_ = false;
    bool tutorialMode_ = false;
};

} // namespace rr
