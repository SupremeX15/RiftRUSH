#include "SelfTest.h"
#include "CollisionSystem.h"
#include "Constants.h"
#include "Obstacle.h"
#include "Pickup.h"
#include "Player.h"
#include "PowerUp.h"
#include "RealityShift.h"
#include "SaveSystem.h"
#include "Types.h"
#include "Utils.h"
#include "WorldGenerator.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace rr {

namespace {

int gPass = 0;
int gFail = 0;
bool gVerbose = true;

void Section(const char* name) {
    if (gVerbose) std::printf("\n-- %s --\n", name);
}

void Check(bool condition, const std::string& what) {
    if (condition) {
        ++gPass;
        if (gVerbose) std::printf("  [PASS] %s\n", what.c_str());
    } else {
        ++gFail;
        std::printf("  [FAIL] %s\n", what.c_str());
        std::fflush(stdout);
    }
}

bool IsOverhead(ObstacleType t) { return t == ObstacleType::LaserGate || t == ObstacleType::HoverSentry; }

// ---------------------------------------------------------------------------------------------------------------
// Fairness solver: is a generated obstacle sequence passable in one fixed dimension at the given speed?
// Player model (conservative):
//   * lane change takes 0.115 s plus a 28 px safety margin
//   * a jump clears LowBarriers and leaves the player ready to jump again 0.10 s later, grounded after 0.06 s
//   * a slide clears overhead hazards for 0.30 s; a slide can only start when grounded and x - 0.30v >= groundedAt
//   * LowBarrier -> jump, overhead -> slide, Monolith or mixed stacks -> blocked
// ---------------------------------------------------------------------------------------------------------------
bool RunPassable(const std::vector<Obstacle>& history, int dimBit, float speed) {
    if (history.empty()) return true;
    std::vector<float> raw;
    raw.reserve(history.size());
    for (const auto& o : history)
        if (o.dimMask & dimBit) raw.push_back(o.x);
    if (raw.empty()) return true;
    std::sort(raw.begin(), raw.end());
    std::vector<float> waves;
    for (float x : raw)
        if (waves.empty() || x - waves.back() > 0.75f) waves.push_back(x);

    struct State {
        int lane = 0;
        float jumpReady = -1e9f;
        float grounded = -1e9f;
        float slideReady = -1e9f;
    };
    std::vector<State> states;
    for (int lane = 0; lane < LANE_COUNT; ++lane) states.push_back({lane, -1e9f, -1e9f, -1e9f});

    auto prune = [](const std::vector<State>& in) {
        std::vector<State> out;
        for (size_t i = 0; i < in.size(); ++i) {
            const State& s = in[i];
            bool dominated = false;
            for (size_t j = 0; j < in.size() && !dominated; ++j) {
                if (i == j) continue;
                const State& t = in[j];
                if (t.lane != s.lane) continue;
                const bool le = t.jumpReady <= s.jumpReady + 0.01f && t.grounded <= s.grounded + 0.01f &&
                                t.slideReady <= s.slideReady + 0.01f;
                const bool strict = t.jumpReady < s.jumpReady - 0.01f || t.grounded < s.grounded - 0.01f ||
                                    t.slideReady < s.slideReady - 0.01f;
                // When j < i an identical state is kept only once; when j > i the strict check breaks ties.
                if (le && (strict || j < i)) dominated = true;
            }
            if (dominated) continue;
            bool dup = false;
            for (const State& u : out) {
                if (u.lane == s.lane && std::fabs(u.jumpReady - s.jumpReady) < 0.01f &&
                    std::fabs(u.grounded - s.grounded) < 0.01f && std::fabs(u.slideReady - s.slideReady) < 0.01f) {
                    dup = true;
                    break;
                }
            }
            if (!dup) out.push_back(s);
        }
        return out;
    };

    for (size_t wi = 0; wi < waves.size(); ++wi) {
        const float x = waves[wi];
        std::vector<State> next;
        for (const State& s : states) {
            for (int b = 0; b < LANE_COUNT; ++b) {
                if (wi > 0) {
                    const float dx = x - waves[wi - 1];
                    const float needed = std::fabs(static_cast<float>(b - s.lane)) * 0.115f * speed + 28.0f;
                    if (needed > dx) continue;
                }
                int nLow = 0, nOver = 0, nBad = 0;
                for (const auto& o : history) {
                    if (!(o.dimMask & dimBit) || o.lane != b) continue;
                    if (std::fabs(o.x - x) > 0.75f) continue;
                    if (o.type == ObstacleType::LowBarrier) ++nLow;
                    else if (IsOverhead(o.type)) ++nOver;
                    else ++nBad;
                }
                if (nBad > 0 || (nLow > 0 && nOver > 0)) continue;
                State t = s;
                t.lane = b;
                if (nLow > 0) {
                    if (x + 0.5f < t.jumpReady) continue;
                    t.jumpReady = x + 0.10f * speed;
                    t.grounded = x + 0.06f * speed;
                }
                if (nOver > 0) {
                    if (x + 0.5f < t.slideReady) continue;
                    if (x - 0.30f * speed < t.grounded) continue;
                    t.slideReady = x + 0.02f * speed;
                }
                next.push_back(t);
            }
        }
        states = prune(next);
        if (states.empty()) {
            static int dbg = 0;
            if (dbg < 6) {
                ++dbg;
                std::printf("       -> solver fail dim=%d speed=%.0f wave %zu/%zu x=%.1f prevDx=%.1f\n", dimBit, speed,
                            wi, waves.size(), x, wi > 0 ? x - waves[wi - 1] : 0.0f);
                for (int b = 0; b < LANE_COUNT; ++b) {
                    std::printf("            lane %d:", b);
                    for (const auto& o : history) {
                        if (!(o.dimMask & dimBit) || o.lane != b) continue;
                        if (std::fabs(o.x - x) > 0.75f) continue;
                        std::printf(" %s(mask%d)", o.type == ObstacleType::LowBarrier ? "Low" : o.type == ObstacleType::LaserGate ? "Laser" : o.type == ObstacleType::HoverSentry ? "Hover" : "Mono", o.dimMask);
                    }
                    std::printf("\n");
                }
                const State& s = states.empty() ? State{} : states[0];
                (void)s;
            }
            return false;
        }
    }
    return true;
}

} // namespace

int RunSelfTests(bool verbose) {
    gVerbose = verbose;
    gPass = 0;
    gFail = 0;

    // ===========================================================================================================
    Section("Pattern invariants");
    {
        const auto patterns = WorldGenerator::BuildPatterns();
        const auto errors = WorldGenerator::ValidatePatterns(patterns);
        Check(errors.empty(), "all " + std::to_string(patterns.size()) + " hand-authored patterns pass validation");
        for (const auto& e : errors) std::printf("       -> %s\n", e.c_str());
        Check(patterns.size() >= 20, "library contains at least 20 authored patterns (" + std::to_string(patterns.size()) + ")");

        int tierCount[4] = {0, 0, 0, 0};
        int challenges = 0, breathers = 0, prisms = 0;
        bool forcedOk = true;
        for (const auto& p : patterns) {
            if (p.tier >= 0 && p.tier < 4) ++tierCount[p.tier];
            if (p.challenge) ++challenges;
            if (p.breather) ++breathers;
            if (p.hasPrism) ++prisms;
            for (const auto& o : p.obstacles)
                if (o.dimMask != DIM_NORMAL && o.dimMask != DIM_SHADOW && o.dimMask != DIM_BOTH) forcedOk = false;
        }
        Check(tierCount[0] > 0 && tierCount[1] > 0 && tierCount[2] > 0 && tierCount[3] > 0,
              "all four difficulty tiers are populated (" + std::to_string(tierCount[0]) + "/" + std::to_string(tierCount[1]) +
                  "/" + std::to_string(tierCount[2]) + "/" + std::to_string(tierCount[3]) + ")");
        Check(challenges >= 3, "forced-action challenge patterns exist (" + std::to_string(challenges) + ")");
        Check(breathers >= 1 && prisms >= 10, "pacing breathers and Shadow Prism routes exist");
        Check(forcedOk, "obstacle dimension masks use only valid bits");
        Check(WorldGenerator::MaxTierForDifficulty(0.0f) == 0 && WorldGenerator::MaxTierForDifficulty(0.21f) == 0 &&
                  WorldGenerator::MaxTierForDifficulty(0.22f) == 1 && WorldGenerator::MaxTierForDifficulty(0.49f) == 1 &&
                  WorldGenerator::MaxTierForDifficulty(0.50f) == 2 && WorldGenerator::MaxTierForDifficulty(0.77f) == 2 &&
                  WorldGenerator::MaxTierForDifficulty(0.78f) == 3 && WorldGenerator::MaxTierForDifficulty(1.0f) == 3,
              "difficulty thresholds map to tiers 0..3");

        // A deliberately broken pattern must be rejected by the validator.
        std::vector<Pattern> bad(1);
        bad[0].name = "Broken";
        bad[0].length = 300.0f;
        bad[0].gap = 100.0f;
        bad[0].obstacles.push_back({ObstacleType::Monolith, 80.0f, 0, DIM_BOTH});
        bad[0].obstacles.push_back({ObstacleType::Monolith, 80.0f, 1, DIM_BOTH});
        bad[0].obstacles.push_back({ObstacleType::Monolith, 80.0f, 2, DIM_BOTH});
        bad[0].obstacles.push_back({ObstacleType::Monolith, 200.0f, 0, DIM_BOTH});
        const auto badErrors = WorldGenerator::ValidatePatterns(bad);
        Check(!badErrors.empty(), "validator rejects blocked waves / tight spacing / short tails");
    }

    // ===========================================================================================================
    Section("Procedural generation fairness");
    {
        const float boostSpeed = MAX_SPEED * 1.30f; // fastest possible scroll: Speed Boost at max difficulty
        const float diffs[] = {0.0f, 0.33f, 0.66f, 1.0f};
        const int kSeeds = 24;
        int runs = 0, chunks = 0, passableRuns = 0, shadowRuns = 0, normalRuns = 0;
        bool leadInOk = true, allShapes = true;
        float firstSpawnMinX = 1e9f;
        int maxObs = 0, maxPickups = 0;
        for (int si = 0; si < kSeeds; ++si) {
            for (float diff : diffs) {
                WorldGenerator gen;
                gen.reset(7000u + static_cast<unsigned>(si) * 131u + static_cast<unsigned>(diff * 100.0f));
                // Lead-in: nothing may appear on/near the player; the opening chunk must enter from the right edge.
                for (int f = 0; f < 60 && gen.obstacles().empty(); ++f) {
                    gen.update(1.0f / 60.0f, boostSpeed, diff);
                    for (const auto& o : gen.obstacles()) firstSpawnMinX = std::min(firstSpawnMinX, o.x);
                    for (const auto& k : gen.pickups()) firstSpawnMinX = std::min(firstSpawnMinX, k.x);
                }
                if (gen.obstacles().empty()) leadInOk = false;

                std::vector<Obstacle> historyNormal;
                std::vector<Obstacle> historyShadow;
                const float dt = 1.0f / 60.0f;
                const float step = boostSpeed * dt;
                std::vector<Obstacle> seen;
                float traveled = 0.0f;
                for (int f = 0; f < 45 * 60; ++f) {
                    gen.update(dt, boostSpeed, diff);
                    traveled += step;
                    // Capture obstacles as they cross the capture line (before despawn removes them).
                    // Positions are converted to absolute world distance so separate waves never collapse
                    // onto the same quantised screen coordinate.
                    for (const auto& o : gen.obstacles()) {
                        if (o.x <= 900.0f && o.x > 900.0f - step - 0.01f) {
                            Obstacle abs = o;
                            abs.x += traveled;
                            seen.push_back(abs);
                        }
                    }
                    maxObs = std::max(maxObs, static_cast<int>(gen.obstacles().size()));
                    maxPickups = std::max(maxPickups, static_cast<int>(gen.pickups().size()));
                    for (const auto& o : gen.obstacles()) {
                        if (o.x > SPAWN_X + 1500.0f) allShapes = false;
                        if (o.lane < 0 || o.lane > 2 || o.dimMask < 1 || o.dimMask > 3) allShapes = false;
                    }
                    if (gen.obstacles().size() > 200 || gen.pickups().size() > 400) allShapes = false; // no unbounded growth
                }
                for (const auto& o : seen) {
                    if (o.dimMask & DIM_NORMAL) historyNormal.push_back(o);
                    if (o.dimMask & DIM_SHADOW) historyShadow.push_back(o);
                }
                ++runs;
                chunks += gen.chunksSpawned();
                const bool okN = RunPassable(historyNormal, DIM_NORMAL, boostSpeed);
                const bool okS = RunPassable(historyShadow, DIM_SHADOW, boostSpeed);
                if (okN) ++normalRuns;
                if (okS) ++shadowRuns;
                if (okN && okS) ++passableRuns;
                else
                    std::printf("       -> seed %d diff %.2f NOT passable (normal=%d shadow=%d)\n", si, diff, okN ? 1 : 0,
                                okS ? 1 : 0);
            }
        }
        Check(leadInOk, "opening lead-in always exists before the first hazard");
        Check(firstSpawnMinX >= SPAWN_X,
              "first obstacle/pickup enters from the right edge (min x " + FloatToStr(firstSpawnMinX, 0) + " px at 1534 px/s)");
        Check(allShapes, "all spawned objects stay inside valid bounds/masks and pools stay bounded");
        Check(passableRuns == runs,
              "every generated run is passable in BOTH dimensions at max boost speed (" + std::to_string(passableRuns) + "/" +
                  std::to_string(runs) + " runs, normal " + std::to_string(normalRuns) + ", shadow " +
                  std::to_string(shadowRuns) + ", " + std::to_string(chunks) + " chunks)");
        Check(maxObs < 160 && maxPickups < 320,
              "on-screen pools stay small (peak obstacles " + std::to_string(maxObs) + ", pickups " +
                  std::to_string(maxPickups) + ")");

        // Reproducibility: same seed + same inputs => identical obstacle stream.
        auto sample = [&](unsigned seed) {
            WorldGenerator gen;
            gen.reset(seed);
            std::vector<float> xs;
            for (int f = 0; f < 20 * 60; ++f) {
                gen.update(1.0f / 60.0f, 900.0f, 0.5f);
                for (const auto& o : gen.obstacles())
                    if (o.x <= 900.0f && o.x > 900.0f - 15.0f - 0.01f) xs.push_back(std::round(o.x * 10.0f));
            }
            return xs;
        };
        const auto s1 = sample(424242u);
        const auto s2 = sample(424242u);
        const auto s3 = sample(1337u);
        Check(!s1.empty() && s1 == s2, "generator is deterministic for a fixed seed");
        Check(s1 != s3, "different seeds produce different streams");

        // Power-ups are injected periodically at guaranteed-clear slots.
        {
            WorldGenerator gen;
            gen.reset(99u);
            int powerups = 0;
            for (int f = 0; f < 60 * 60; ++f) {
                gen.update(1.0f / 60.0f, 700.0f, 0.5f);
                for (const auto& k : gen.pickups()) {
                    if (k.x <= 900.0f && k.x > 900.0f - 700.0f / 60.0f - 0.01f && k.type == PickupType::PowerUp) ++powerups;
                }
            }
            Check(powerups >= 6 && powerups <= 24, "power-ups are injected at a steady cadence (" + std::to_string(powerups) +
                                                       " in 60 s at 700 px/s)");
        }

        // Guided tutorial hooks: the generator clears the runway, stops procedural spawning while the
        // hand-authored lesson runs, and resumes with a breather once the lesson ends.
        {
            WorldGenerator gen;
            gen.reset(4242u);
            for (int f = 0; f < 180; ++f) gen.update(1.0f / 60.0f, 700.0f, 0.4f);
            gen.beginTutorial();
            Check(gen.tutorialMode() && gen.obstacles().empty() && gen.pickups().empty(),
                  "beginTutorial clears the runway and enters tutorial mode");
            gen.addTutorialObstacle(ObstacleType::LowBarrier, 1700.0f, 0, DIM_BOTH, 1);
            gen.addTutorialObstacle(ObstacleType::LaserGate, 1700.0f, 1, DIM_BOTH, 2);
            gen.addTutorialPickup(PickupType::Coin, 1600.0f, 0, DIM_BOTH);
            const int chunksAtStart = gen.chunksSpawned();
            bool onlyTagged = true;
            for (int f = 0; f < 60; ++f) {
                gen.update(1.0f / 60.0f, 600.0f, 0.4f);
                for (const auto& o : gen.obstacles())
                    if (o.tag == 0) onlyTagged = false;
            }
            bool tagsOk = gen.obstacles().size() == 2 && gen.obstacles()[0].tag == 1 && gen.obstacles()[1].tag == 2;
            Check(onlyTagged && tagsOk && gen.pickups().size() == 1 && gen.chunksSpawned() == chunksAtStart,
                  "tutorial mode holds procedural spawning and keeps only tagged lesson objects");
            gen.endTutorial();
            Check(!gen.tutorialMode() && gen.obstacles().empty() && gen.pickups().size() == 1,
                  "endTutorial removes leftover tagged hazards");
            bool spawned = false;
            bool entersRight = true;
            const float step = 600.0f / 60.0f;
            for (int f = 0; f < 180 && !spawned; ++f) {
                gen.update(1.0f / 60.0f, 600.0f, 0.4f);
                if (!gen.obstacles().empty()) {
                    spawned = true;
                    for (const auto& o : gen.obstacles())
                        if (o.x < SPAWN_X - step - 0.01f) entersRight = false;
                }
            }
            Check(spawned && entersRight, "endTutorial resumes procedural spawning after a breather, from the right edge");
        }
    }

    // ===========================================================================================================
    Section("Save system persistence");
    {
        std::error_code ec;
        const std::filesystem::path tmp =
            std::filesystem::temp_directory_path(ec) /
            ("RiftRushSelfTest_" + std::to_string(static_cast<long long>(std::time(nullptr))) + "_" +
             std::to_string(static_cast<unsigned>(std::rand())));
        std::filesystem::create_directories(tmp, ec);
        {
            SaveSystem ss(tmp.string());
            SaveData fresh = ss.load();
            Check(fresh.totalCoins == 0 && fresh.bestScore == 0 && fresh.totalRuns == 0 && fresh.unlockedChars[0] &&
                      !fresh.unlockedChars[1] && fresh.selectedCharacter == 0,
                  "missing save file produces a clean default profile");
            Check(!fresh.tutorialDone && fresh.version == 2, "fresh profile has not seen the guided tutorial yet (save v2)");
            Check(fresh.missionDate == SaveSystem::todayKey() && fresh.missions[0].templateId >= 0 &&
                      fresh.missions[1].templateId >= 0 && fresh.missions[2].templateId >= 0,
                  "daily missions are seeded on first load");
            const int a = fresh.missions[0].templateId, b = fresh.missions[1].templateId, c = fresh.missions[2].templateId;
            Check(a != b && b != c && a != c, "the three daily missions are distinct");

            // Round-trip every persisted field.
            SaveData d = fresh;
            d.totalCoins = 321;
            d.lifetimeCoins = 999;
            d.selectedCharacter = 2;
            d.unlockedChars = {true, true, true, false};
            d.bestScore = 12345;
            d.bestDistance = 987.5f;
            d.totalRuns = 17;
            d.totalDistance = 4321.5f;
            d.totalNearMisses = 88;
            d.totalShifts = 42;
            d.totalPrisms = 13;
            d.totalPowerups = 7;
            d.bestCombo = 9;
            d.tutorialDone = true;
            d.highScores[0] = {12345, 987.5f, 64, "WRAITH", "2026-01-02"};
            d.highScores[3] = {4321, 300.0f, 12, "NOVA", "2026-01-01"};
            d.settings.masterVolume = 0.37f;
            d.settings.musicVolume = 0.61f;
            d.settings.sfxVolume = 0.9f;
            d.settings.screenShake = false;
            d.settings.showFps = true;
            d.settings.fullscreen = false;
            d.missions[1].progress = 2;
            d.missions[2].claimed = true;
            d.achievements[0] = true;
            d.achievementProgress[0] = 1;
            d.achievementProgress[4] = 987;
            Check(ss.save(d), "save() writes without error");
            Check(std::filesystem::exists(ss.savePath()), "save.dat exists at the expected path");

            SaveData r = ss.load();
            Check(r.totalCoins == 321 && r.lifetimeCoins == 999 && r.selectedCharacter == 2 && r.unlockedChars[2] &&
                      !r.unlockedChars[3],
                  "profile + unlocks round-trip");
            Check(r.bestScore == 12345 && std::fabs(r.bestDistance - 987.5f) < 0.01f && r.totalRuns == 17 &&
                      r.totalNearMisses == 88 && r.totalShifts == 42 && r.totalPrisms == 13 && r.totalPowerups == 7 &&
                      r.bestCombo == 9,
                  "career totals round-trip");
            Check(r.highScores[0].score == 12345 && r.highScores[0].character == "WRAITH" && r.highScores[0].date == "2026-01-02" &&
                      r.highScores[3].score == 4321 && r.highScores[3].character == "NOVA",
                  "high score table round-trips");
            Check(std::fabs(r.settings.masterVolume - 0.37f) < 0.002f && std::fabs(r.settings.musicVolume - 0.61f) < 0.002f &&
                      std::fabs(r.settings.sfxVolume - 0.9f) < 0.002f && !r.settings.screenShake && r.settings.showFps &&
                      !r.settings.fullscreen,
                  "settings round-trip");
            Check(r.missions[0].templateId == fresh.missions[0].templateId && r.missions[1].progress == 2 &&
                      r.missions[2].claimed && r.missions[2].templateId == fresh.missions[2].templateId,
                  "mission state round-trips");
            Check(r.achievements[0] && r.achievementProgress[0] == 1 && r.achievementProgress[4] == 987 && !r.achievements[1],
                  "achievement state round-trips");
            Check(r.tutorialDone && r.version == 2, "tutorial completion round-trips");

            // Second save rotates the previous save.dat into save.dat.bak.
            d.totalCoins = 777;
            Check(ss.save(d), "second save succeeds and keeps a backup");
            Check(std::filesystem::exists(ss.savePath() + ".bak"), "save.dat.bak exists after the second save");

            // Corrupt the primary file: the loader must transparently recover the backup.
            {
                std::ofstream f(ss.savePath(), std::ios::binary | std::ios::trunc);
                f << "### this is not a valid save file";
            }
            SaveData rec = ss.load();
            Check(rec.totalCoins == 321 && rec.bestScore == 12345, "corrupt primary file recovers from the .bak backup");
            Check(ss.save(d), "saving after recovery succeeds");
            SaveData again = ss.load();
            Check(again.totalCoins == 777, "recovered profile accepts new saves");

            // Nested, not-yet-existing directory is created on demand.
            const std::string nested = (tmp / "nested" / "deeper").string();
            SaveSystem ss2(nested);
            SaveData nd = ss2.load();
            nd.totalCoins = 55;
            Check(ss2.save(nd) && ss2.load().totalCoins == 55, "save() creates missing directories");

            // Legacy v1 profile: no tutorial key. It must load cleanly, default the tutorial to pending and
            // be upgraded to v2 on the next save so the completion flag persists from then on.
            {
                const std::string legacyDir = (tmp / "legacy").string();
                std::filesystem::create_directories(legacyDir, ec);
                SaveSystem lss(legacyDir);
                {
                    std::ofstream lf(lss.savePath(), std::ios::binary | std::ios::trunc);
                    lf << "# RIFT RUSH save file v1\nversion=1\ntotalCoins=42\nbestScore=777\n";
                }
                SaveData leg = lss.load();
                Check(leg.totalCoins == 42 && leg.bestScore == 777 && !leg.tutorialDone && leg.version == 2,
                      "legacy v1 save loads with the tutorial pending and is upgraded to v2");
                leg.tutorialDone = true;
                Check(lss.save(leg) && lss.load().tutorialDone, "tutorial completion survives save + reload");
                std::ifstream lf(lss.savePath());
                std::stringstream buf;
                buf << lf.rdbuf();
                Check(buf.str().find("tutorialDone=1") != std::string::npos &&
                          buf.str().find("version=2") != std::string::npos,
                      "upgraded save writes version=2 and tutorialDone=1");
            }
        }
        std::filesystem::remove_all(tmp, ec);
    }

    // ===========================================================================================================
    Section("Progression rules");
    {
        // ---- daily missions ----
        SaveData a;
        SaveSystem::refreshMissionsIfNeeded(a, "20260101");
        SaveData b = a;
        SaveSystem::refreshMissionsIfNeeded(b, "20260101");
        Check(a.missions[0].templateId == b.missions[0].templateId && a.missions[1].templateId == b.missions[1].templateId &&
                  a.missions[2].templateId == b.missions[2].templateId && a.missionDate == "20260101",
              "missions are deterministic for a date");
        bool templatesValid = true;
        for (int i = 0; i < MISSION_COUNT; ++i) {
            const MissionState& m = a.missions[i];
            const MissionTemplate& t = MissionTemplates()[static_cast<size_t>(m.templateId)];
            if (m.goal != t.goal || m.reward != t.reward || m.progress != 0 || m.claimed) templatesValid = false;
        }
        Check(templatesValid, "missions initialise goal/reward from their templates");
        SaveData c;
        SaveSystem::refreshMissionsIfNeeded(c, "20260102");
        Check(c.missionDate == "20260102" && c.missions[0].templateId >= 0, "a new date refreshes missions");
        int sameDays = 0;
        for (int day = 1; day <= 20; ++day) {
            SaveData x, y;
            const std::string kx = std::string("202602") + (day < 10 ? "0" : "") + std::to_string(day);
            const std::string ky = std::string("202602") + (day + 1 < 10 ? "0" : "") + std::to_string(day + 1);
            SaveSystem::refreshMissionsIfNeeded(x, kx);
            SaveSystem::refreshMissionsIfNeeded(y, ky);
            if (x.missions[0].templateId == y.missions[0].templateId && x.missions[1].templateId == y.missions[1].templateId &&
                x.missions[2].templateId == y.missions[2].templateId)
                ++sameDays;
        }
        Check(sameDays <= 2, "consecutive days get fresh mission sets");

        SaveData m;
        m.missionDate = "20260101";
        auto setMission = [&](int idx, int tid) {
            m.missions[static_cast<size_t>(idx)] = MissionState{tid, 0, MissionTemplates()[static_cast<size_t>(tid)].goal,
                                                                 MissionTemplates()[static_cast<size_t>(tid)].reward, false};
        };
        setMission(0, 0); // collect 30 coins
        setMission(1, 4); // travel 500 m in a single run (best)
        setMission(2, 2); // shift 8 times
        RunStats r;
        r.coins = 12;
        r.distanceMeters = 200.0f;
        r.shifts = 3;
        SaveSystem::recordRun(m, r, Characters()[0], "20260101");
        Check(m.missions[0].progress == 12 && m.missions[1].progress == 200 && m.missions[2].progress == 3,
              "recordRun advances cumulative and best-value missions");
        Check(m.totalCoins == 12 && m.lifetimeCoins == 12 && m.totalRuns == 1, "coins and run counters accumulate");
        RunStats r2;
        r2.coins = 25;
        r2.distanceMeters = 100.0f;
        r2.shifts = 6;
        SaveSystem::recordRun(m, r2, Characters()[0], "20260101");
        Check(m.missions[0].progress == 30 && m.missions[1].progress == 200 && m.missions[2].progress == 8,
              "missions clamp at their goal and keep the best single-run value");
        int reward = 0;
        Check(!SaveSystem::claimMission(m, 1, &reward), "incomplete mission cannot be claimed");
        Check(SaveSystem::claimMission(m, 0, &reward) && reward == 60, "complete mission pays its reward");
        Check(m.totalCoins == 12 + 25 + 60, "reward is credited to the wallet");
        Check(!SaveSystem::claimMission(m, 0, &reward), "mission cannot be claimed twice");
        Check(m.totalCoins == 12 + 25 + 60, "wallet unchanged by rejected claim");

        // Stale mission day: progress from an older day must not leak into today's missions.
        SaveData stale;
        SaveSystem::refreshMissionsIfNeeded(stale, "20250101");
        stale.missions[0].progress = 7;
        RunStats r3;
        r3.coins = 5;
        SaveSystem::recordRun(stale, r3, Characters()[0], "20260615");
        Check(stale.missionDate == "20260615", "recordRun refreshes stale missions before applying progress");
        int sumCoins = 0, sumOther = 0;
        for (const auto& ms : stale.missions) {
            const int kind = MissionTemplates()[static_cast<size_t>(ms.templateId)].kind;
            if (kind == 0) sumCoins += ms.progress;
            else if (kind != 1) sumOther += ms.progress;
        }
        Check(sumCoins == 5 || sumCoins == 0, "only the new run's coins count toward a refreshed coin mission");
        Check(sumOther == 0, "no stale progress leaks into refreshed missions");
        (void)sumOther;

        // ---- achievements ----
        SaveData ach;
        RunStats big;
        big.shifts = 1;
        big.prisms = 10;
        big.nearMisses = 25;
        big.maxCombo = 5;
        big.distanceMeters = 1000.0f;
        big.score = 10000;
        big.coins = 250;
        big.powerups = 20;
        auto newly = SaveSystem::recordRun(ach, big, Characters()[0], "20260101");
        std::set<int> newlySet(newly.begin(), newly.end());
        const bool firstWave = newlySet.count(0) && newlySet.count(1) && newlySet.count(2) && newlySet.count(3) &&
                               newlySet.count(4) && newlySet.count(6) && newlySet.count(7) && newlySet.count(9);
        Check(firstWave && newlySet.size() == 8, "eight single-run achievements unlock together (" +
                                                     std::to_string(newly.size()) + " new)");
        Check(!ach.achievements[5] && !ach.achievements[8], "3,000 m marathon and full roster remain locked");
        Check(ach.achievementProgress[5] == 1000 && ach.achievementProgress[4] == 1000, "achievement progress tracks bests");
        auto again = SaveSystem::evaluateAchievements(ach);
        Check(again.empty(), "achievements are not awarded twice");

        // Character unlocks.
        SaveData u;
        Check(!SaveSystem::unlockCharacter(u, 1), "cannot unlock VOLT without coins");
        Check(u.totalCoins == 0 && !u.unlockedChars[1], "failed unlock changes nothing");
        u.totalCoins = 2000;
        std::vector<int> extra;
        Check(SaveSystem::unlockCharacter(u, 1, &extra) && u.unlockedChars[1] && u.selectedCharacter == 1 && u.totalCoins == 1850,
              "unlocking VOLT deducts 150 coins and selects him");
        Check(SaveSystem::unlockCharacter(u, 2) && u.totalCoins == 1500, "unlocking WRAITH deducts 350 coins");
        Check(SaveSystem::unlockCharacter(u, 3, &extra) && u.totalCoins == 900, "unlocking EMBER deducts 600 coins");
        Check(!extra.empty() && extra[0] == 8 && u.achievements[8], "unlocking the full roster awards FULL ROSTER");
        Check(SaveSystem::unlockCharacter(u, 1) && u.totalCoins == 900, "re-unlocking an owned character is free");

        // ---- high scores ----
        SaveData hs;
        const int scores[7] = {1200, 5000, 3000, 9000, 7000, 1000, 4000};
        for (int i = 0; i < 7; ++i) {
            RunStats q;
            q.score = scores[i];
            q.distanceMeters = 100.0f + i;
            q.coins = 5;
            SaveSystem::recordRun(hs, q, Characters()[static_cast<size_t>(i % CHARACTER_COUNT)], "20260101");
        }
        Check(hs.bestScore == 9000 && hs.totalRuns == 7, "best score and run count track every run");
        Check(hs.highScores[0].score == 9000 && hs.highScores[1].score == 7000 && hs.highScores[2].score == 5000 &&
                  hs.highScores[3].score == 4000 && hs.highScores[4].score == 3000,
              "top-5 table is sorted and keeps the highest scores");
        Check(hs.highScores[0].character == "EMBER" && hs.highScores[0].date == "2026-01-01" &&
                  std::fabs(hs.highScores[0].distance - 103.0f) < 0.01f && hs.highScores[0].coins == 5,
              "high score entries store distance, coins, character and date");
        Check(hs.lifetimeCoins == 35 && hs.totalCoins == 35, "high score runs still credit coins");

        // ---- environment unlocks ----
        SaveData e;
        e.bestDistance = 0.0f;
        const int e0 = SaveSystem::unlockedEnvironmentCount(e);
        e.bestDistance = 349.0f;
        const int e1 = SaveSystem::unlockedEnvironmentCount(e);
        e.bestDistance = 350.0f;
        const int e2 = SaveSystem::unlockedEnvironmentCount(e);
        e.bestDistance = 1099.0f;
        const int e3 = SaveSystem::unlockedEnvironmentCount(e);
        e.bestDistance = 1100.0f;
        const int e4 = SaveSystem::unlockedEnvironmentCount(e);
        e.bestDistance = 2199.0f;
        const int e5 = SaveSystem::unlockedEnvironmentCount(e);
        e.bestDistance = 2200.0f;
        const int e6 = SaveSystem::unlockedEnvironmentCount(e);
        Check(e0 == 1 && e1 == 1 && e2 == 2 && e3 == 2 && e4 == 3 && e5 == 3 && e6 == 4,
              "environment unlocks follow the 0/350/1100/2200 m thresholds");
        SaveData e2d;
        RunStats er;
        er.distanceMeters = 1200.0f;
        er.score = 10;
        SaveSystem::recordRun(e2d, er, Characters()[0], "20260101");
        Check(e2d.highestUnlockedEnv == 3 && e2d.bestDistance == 1200.0f, "recordRun updates unlocked environment count");
    }

    // ===========================================================================================================
    Section("Power-ups");
    {
        PowerUpManager pm;
        Check(!pm.hasShield() && !pm.magnetActive() && !pm.speedActive() && pm.scoreMultiplier() == 1 &&
                  std::fabs(pm.speedMultiplier() - 1.0f) < 0.001f,
              "power-up manager starts empty");
        pm.activate(PowerUpType::Magnet);
        pm.activate(PowerUpType::SpeedBoost);
        pm.activate(PowerUpType::ScoreMultiplier);
        pm.activate(PowerUpType::Shield);
        Check(pm.magnetActive() && std::fabs(pm.timer(PowerUpType::Magnet) - 8.0f) < 0.001f, "Magnet lasts 8 s");
        Check(std::fabs(pm.speedMultiplier() - 1.30f) < 0.001f, "Speed Boost multiplies scroll speed by 1.30");
        Check(pm.scoreMultiplier() == 2, "Score Multiplier doubles points");
        Check(pm.hasShield() && pm.timer(PowerUpType::Shield) == 1.0f && pm.fraction(PowerUpType::Shield) == 1.0f,
              "Shield registers as active with a full badge ring");
        pm.update(3.0f);
        Check(std::fabs(pm.timer(PowerUpType::Magnet) - 5.0f) < 0.01f, "timers tick down");
        pm.update(3.0f); // Magnet at 2.0, speed at -0.5 -> 0
        Check(pm.magnetActive() && !pm.speedActive() && pm.scoreMultiplier() == 2, "speed boost (5.5 s) expires before magnet");
        pm.update(2.5f);
        Check(!pm.magnetActive(), "magnet expires after 8 s");
        Check(pm.scoreMultiplier() == 2, "score multiplier lasts 10 s");
        pm.update(2.5f);
        Check(pm.scoreMultiplier() == 1, "score multiplier expires");
        Check(pm.hasShield(), "shield does not expire on a timer");
        Check(pm.consumeShield() && !pm.hasShield(), "shield absorbs exactly one hit");
        Check(!pm.consumeShield(), "shield cannot absorb a second hit");
        pm.activate(PowerUpType::EnergyRecharge);
        Check(pm.timer(PowerUpType::EnergyRecharge) == 0.0f, "Energy Recharge is instantaneous (no timer)");
        pm.activate(PowerUpType::Magnet);
        pm.activate(PowerUpType::Magnet);
        Check(pm.timer(PowerUpType::Magnet) <= 8.0f, "re-collecting a timed power-up does not exceed its duration");
        Check(PowerUpType::Count == static_cast<PowerUpType>(5), "exactly five power-up types exist");
    }

    // ===========================================================================================================
    Section("Reality Shift");
    {
        RealityShift sh;
        Check(sh.dimension() == Dimension::Normal && sh.dimensionBit() == DIM_NORMAL && sh.blend() == 0.0f &&
                  std::fabs(sh.energy() - 100.0f) < 0.001f && sh.checkReady() == ShiftFailure::None,
              "shift starts in Normal with full energy and ready");
        sh.commitShift();
        Check(sh.dimension() == Dimension::Shadow && sh.dimensionBit() == DIM_SHADOW, "commitShift flips dimension instantly");
        Check(std::fabs(sh.energy() - 80.0f) < 0.001f, "shift costs 20 energy");
        Check(sh.checkReady() == ShiftFailure::Cooldown, "cooldown blocks the next shift");
        Check(sh.blend() < 0.05f && sh.transitioning(), "blend animates from the previous dimension");
        float maxKick = 0.0f;
        for (int i = 0; i < 40; ++i) {
            sh.update(1.0f / 120.0f);
            maxKick = std::max(maxKick, sh.transitionKick());
        }
        Check(maxKick > 0.95f && !sh.transitioning() && sh.blend() > 0.999f, "shift transition finishes in ~0.33 s with full kick");
        Check(sh.checkReady() == ShiftFailure::None, "shift is ready again after cooldown");
        const float beforeRegen = sh.energy();
        sh.update(0.5f);
        Check(sh.energy() > beforeRegen + 0.9f, "energy regenerates at 6/s after the short delay");

        // Drain energy to test the "no energy" failure path.
        for (int i = 0; i < 4; ++i) {
            while (sh.checkReady() == ShiftFailure::Cooldown) sh.update(1.0f / 60.0f);
            sh.commitShift();
            for (int k = 0; k < 20; ++k) sh.update(1.0f / 60.0f);
        }
        // After 5 shifts: 100 - 100 spent plus a little regen => below the 20 cost. An odd shift count lands in Shadow.
        Check(sh.dimension() == Dimension::Shadow && sh.dimensionBit() == DIM_SHADOW,
              "five shifts alternate dimensions and land in Shadow");
        Check(!sh.canAfford() && sh.checkReady() == ShiftFailure::NoEnergy, "shift is refused without 20 energy");
        const float e = sh.energy();
        sh.update(0.2f);
        Check(sh.energy() >= e, "energy keeps regenerating over time");
        sh.triggerDenied();
        Check(sh.deniedFlash() > 0.9f, "denied flash triggers for UI feedback");
        sh.update(0.5f);
        Check(sh.deniedFlash() < 0.2f, "denied flash decays");
        sh.addEnergy(100.0f);
        Check(std::fabs(sh.energy() - 100.0f) < 0.001f && sh.canAfford(), "energy is clamped at 100");

        RealityShift r2;
        r2.commitShift();
        for (int i = 0; i < 60; ++i) r2.update(1.0f / 60.0f);
        const float shadowBlend = r2.blend();
        r2.commitShift();
        Check(shadowBlend > 0.999f && r2.dimension() == Dimension::Normal && r2.targetBlend() == 0.0f &&
                  r2.blend() > 0.5f,
              "shifting back animates smoothly from the current blend");
        for (int i = 0; i < 60; ++i) r2.update(1.0f / 60.0f);
        Check(r2.blend() < 0.001f, "blend returns fully to Normal");
    }

    // ===========================================================================================================
    Section("Collision helpers");
    {
        using namespace CollisionSystem;
        Check(RectsOverlap({0, 0, 10, 10}, {5, 5, 10, 10}), "overlapping rectangles detected");
        Check(!RectsOverlap({0, 0, 10, 10}, {10, 0, 10, 10}), "touching edges are not overlapping");
        // Lane 0 screens: standing hitbox x = 238 - 15 = 223, bottom at ground 614, y = 614 - 68 = 546.
        const Rectangle standBox{223, 546, 30, 68};
        const Rectangle slideBox{223, 580, 30, 34};
        const Rectangle jumpBox{223, 446, 30, 68}; // 100 px above the ground
        const Obstacle low0{ObstacleType::LowBarrier, 0, DIM_NORMAL, 238, 0.0f, false};
        const Obstacle gate0{ObstacleType::LaserGate, 0, DIM_NORMAL, 238, 0.0f, false};
        const Obstacle hover0{ObstacleType::HoverSentry, 0, DIM_NORMAL, 238, 0.0f, false};
        const Obstacle mono0{ObstacleType::Monolith, 0, DIM_NORMAL, 238, 0.0f, false};
        Check(RectsOverlap(standBox, ObstacleHitbox(low0)), "standing player overlaps a LowBarrier hitbox");
        Check(!RectsOverlap(jumpBox, ObstacleHitbox(low0)), "jumping 100 px clears a LowBarrier");
        Check(!RectsOverlap({223, 506, 30, 68}, ObstacleHitbox(low0)), "jumping 40 px just clears a 38 px LowBarrier");
        Check(RectsOverlap(standBox, ObstacleHitbox(gate0)), "standing player overlaps a LaserGate hitbox");
        Check(!RectsOverlap(slideBox, ObstacleHitbox(gate0)), "sliding player passes under a LaserGate");
        Check(RectsOverlap(jumpBox, ObstacleHitbox(gate0)) && RectsOverlap({223, 485, 30, 68}, ObstacleHitbox(gate0)),
              "a LaserGate outlasts the full jump apex (slide only)");
        Check(!RectsOverlap(slideBox, ObstacleHitbox(hover0)) && RectsOverlap(standBox, ObstacleHitbox(hover0)),
              "slide clears / standing hits HoverSentry");
        Check(RectsOverlap(jumpBox, ObstacleHitbox(mono0)) && RectsOverlap(slideBox, ObstacleHitbox(mono0)),
              "Monolith cannot be jumped or slid under (lane change required)");
        Check(ObstacleHitbox(Obstacle{ObstacleType::Monolith, 2, DIM_NORMAL, 308, 0.0f, false}).height <
                  ObstacleHitbox(mono0).height,
              "far-lane hitboxes are scaled down with depth");
        Check(CircleIntersectsRect({0, 0}, 5, {4, 0, 10, 10}) && !CircleIntersectsRect({0, 0}, 3, {4, 0, 10, 10}),
              "circle vs rectangle is accurate");
        Check(CirclesOverlap({0, 0}, 5, {8, 0}, 4) && !CirclesOverlap({0, 0}, 5, {10, 0}, 4), "circle vs circle is accurate");
        Check(std::fabs(VerticalGap({0, 0, 10, 10}, {0, 15, 10, 10}) - 5.0f) < 0.001f &&
                  VerticalGap({0, 0, 10, 10}, {0, 5, 10, 10}) == 0.0f,
              "VerticalGap reports clearance or 0 on overlap");
        Check(std::fabs(HorizontalOverlap({0, 0, 10, 10}, {6, 0, 10, 10}) - 4.0f) < 0.001f &&
                  HorizontalOverlap({0, 0, 10, 10}, {20, 0, 10, 10}) == 0.0f,
              "HorizontalOverlap reports overlap width");
        Check(ObstacleVisibility(DIM_NORMAL, 0.25f) == 0.75f && ObstacleVisibility(DIM_SHADOW, 0.25f) == 0.25f &&
                  ObstacleVisibility(DIM_BOTH, 0.25f) == 1.0f,
              "visibility fades by live dimension blend");
        Check(PickupVisibility(DIM_SHADOW, 1.0f) == 1.0f && PickupVisibility(DIM_SHADOW, 0.0f) == 0.0f &&
                  PickupVisibility(DIM_NORMAL, 0.0f) == 1.0f,
              "pickup visibility follows the dimension");
        Check(GetObstacleSpec(ObstacleType::LowBarrier).bottomOffset == 0.0f &&
                  GetObstacleSpec(ObstacleType::LaserGate).bottomOffset > 0.0f &&
                  GetObstacleSpec(ObstacleType::HoverSentry).bottomOffset > 0.0f &&
                  GetObstacleSpec(ObstacleType::Monolith).hitHeight > 100.0f,
              "obstacle specs match jump/slide/lane-change roles");
    }

    // ===========================================================================================================
    Section("Player physics");
    {
        Player p;
        PlayerInput in;
        const float dt = 1.0f / 120.0f;

        // ---- full held jump ----
        p.reset();
        in = PlayerInput{};
        in.jumpPressed = true;
        in.jumpHeld = true;
        PlayerEvents ev = p.update(dt, in, 600.0f);
        Check(ev.jumped && !p.grounded(), "held jump leaves the ground");
        in.jumpPressed = false;
        float apex = p.jumpOffset();
        float airTime = 0.0f;
        bool landed = false;
        float landEventT = 0.0f;
        for (int i = 0; i < 400 && !landed; ++i) {
            ev = p.update(dt, in, 600.0f);
            apex = std::max(apex, p.jumpOffset());
            airTime += dt;
            if (ev.landed) {
                landed = true;
                landEventT = airTime;
            }
        }
        Check(landed && apex > 120.0f && apex < 145.0f, "full jump apex is " + FloatToStr(apex, 1) + " px");
        Check(landEventT > 0.48f && landEventT < 0.62f, "full jump airtime is " + FloatToStr(landEventT, 2) + " s");
        Check(p.grounded() && p.jumpOffset() == 0.0f, "player lands cleanly");

        // ---- tap jump is cut short ----
        p.reset();
        in = PlayerInput{};
        in.jumpPressed = true;
        in.jumpHeld = false;
        p.update(dt, in, 600.0f);
        in.jumpPressed = false;
        float tapApex = 0.0f;
        for (int i = 0; i < 400 && !p.grounded(); ++i) {
            p.update(dt, in, 600.0f);
            tapApex = std::max(tapApex, p.jumpOffset());
        }
        Check(p.grounded() && tapApex > 38.0f && tapApex < apex * 0.65f,
              "short tap clears a LowBarrier but is cut short (apex " + FloatToStr(tapApex, 1) + " px)");

        // ---- buffered jump: pressing shortly before landing triggers a jump on touchdown, not mid-air ----
        p.reset();
        in = PlayerInput{};
        in.jumpPressed = true;
        in.jumpHeld = true;
        p.update(dt, in, 600.0f);
        in.jumpPressed = false;
        bool pressedInAir = false;
        int bufferedJumps = 0;
        for (int i = 0; i < 500; ++i) {
            const bool fallingNearFloor = p.velocityY() < 0.0f && p.jumpOffset() < 22.0f;
            in.jumpPressed = false;
            if (!pressedInAir && fallingNearFloor && !p.grounded()) {
                in.jumpPressed = true;
                pressedInAir = true;
            }
            ev = p.update(dt, in, 600.0f);
            if (ev.jumped) {
                ++bufferedJumps;
                break;
            }
        }
        Check(pressedInAir && bufferedJumps == 1, "jump pressed shortly before landing is buffered and fires once");
        Check(bufferedJumps == 1 && !p.grounded() && p.velocityY() > 0.0f,
              "buffered jump launches upward on touchdown");

        // ---- coyote time: a press shortly after walking off a ledge still jumps ----
        p.reset();
        in = PlayerInput{};
        p.debugPlace(0.0f, 0.02f, false); // airborne, low, falling
        in.jumpPressed = true;
        in.jumpHeld = true;
        ev = p.update(dt, in, 600.0f);
        Check(ev.jumped, "coyote/buffer jump works when airborne near the ground");

        // ---- slide ----
        p.reset();
        in = PlayerInput{};
        in.slidePressed = true;
        in.slideHeld = false;
        ev = p.update(dt, in, 600.0f);
        Check(ev.slideStarted && p.sliding(), "slide starts on press");
        Check(std::fabs(p.hitbox().height - 34.0f) < 0.01f, "slide hitbox height is 34 px");
        in.slidePressed = false;
        float slideT = dt;
        while (p.sliding() && slideT < 3.0f) {
            p.update(dt, in, 600.0f);
            slideT += dt;
        }
        Check(slideT > 0.29f && slideT < 0.36f, "released slide still lasts its 0.30 s minimum (" + FloatToStr(slideT, 2) + " s)");
        Check(std::fabs(p.hitbox().height - 68.0f) < 0.01f, "hitbox returns to 68 px standing height");
        in.slidePressed = true;
        in.slideHeld = true;
        p.update(dt, in, 600.0f);
        in.slidePressed = false;
        float heldT = 0.0f;
        while (p.sliding() && heldT < 3.0f) {
            p.update(dt, in, 600.0f);
            heldT += dt;
        }
        Check(heldT > 1.25f && heldT < 1.40f, "held slide extends up to 1.30 s (" + FloatToStr(heldT, 2) + " s)");

        // ---- fast-fall: holding slide in the air speeds descent and auto-slides on landing ----
        auto measureAir = [&](bool fastFall) {
            Player q;
            PlayerInput qi;
            const float sdt = 1.0f / 120.0f;
            qi.jumpPressed = true;
            qi.jumpHeld = true;
            q.update(sdt, qi, 600.0f);
            qi.jumpPressed = false;
            qi.slideHeld = fastFall;
            float t = 0.0f;
            bool sawSlide = false;
            for (int i = 0; i < 500 && !q.grounded(); ++i) {
                const PlayerEvents e = q.update(sdt, qi, 600.0f);
                if (e.landed) sawSlide = e.slideStarted;
                t += sdt;
            }
            return std::pair<float, bool>(t, sawSlide);
        };
        const auto normalAir = measureAir(false);
        const auto fastAir = measureAir(true);
        Check(fastAir.first < normalAir.first * 0.8f,
              "air fast-fall shortens airtime (" + FloatToStr(fastAir.first, 2) + " s vs " + FloatToStr(normalAir.first, 2) + " s)");
        Check(fastAir.second, "holding slide on landing starts a slide");

        // ---- lane movement ----
        p.reset();
        in = PlayerInput{};
        in.laneDelta = 1;
        ev = p.update(dt, in, 600.0f);
        Check(ev.laneChanged && p.targetLane() == 1 && p.previousLane() == 0 && p.laneMoving(), "lane change starts toward lane 1");
        in.laneDelta = 0;
        float laneT = 0.0f;
        while (p.laneMoving() && laneT < 1.0f) {
            p.update(dt, in, 600.0f);
            laneT += dt;
        }
        Check(p.currentLane() == 1 && laneT < 0.16f && std::fabs(p.lanePosition() - 1.0f) < 0.001f,
              "lane change completes in ~0.115 s (" + FloatToStr(laneT, 3) + " s)");
        in.laneDelta = 1;
        p.update(dt, in, 600.0f);
        in.laneDelta = 0;
        for (int i = 0; i < 30; ++i) p.update(dt, in, 600.0f);
        Check(p.currentLane() == 2, "second lane change reaches the far lane");
        in.laneDelta = 1;
        ev = p.update(dt, in, 600.0f);
        Check(!ev.laneChanged && p.targetLane() == 2, "lane movement clamps at the far lane");
        p.reset();
        in.laneDelta = -1;
        ev = p.update(dt, in, 600.0f);
        Check(!ev.laneChanged && p.targetLane() == 0, "lane movement clamps at the near lane");
        // Re-steering mid-transition.
        p.reset();
        in = PlayerInput{};
        in.laneDelta = 1;
        p.update(dt, in, 600.0f);
        for (int i = 0; i < 4; ++i) p.update(dt, PlayerInput{}, 600.0f);
        in.laneDelta = -1;
        ev = p.update(dt, in, 600.0f);
        Check(ev.laneChanged && p.targetLane() == 0, "lane changes can be re-steered mid-transition");
        for (int i = 0; i < 40; ++i) p.update(dt, PlayerInput{}, 600.0f);
        Check(p.currentLane() == 0 && !p.laneMoving(), "re-steered lane change settles on the near lane");

        // ---- dash ----
        p.reset();
        in = PlayerInput{};
        in.dashPressed = true;
        ev = p.update(dt, in, 600.0f);
        Check(ev.dashStarted && p.dashing() && p.invulnerable(), "dash starts, moves forward and grants invulnerability");
        in.dashPressed = false;
        float maxDash = 0.0f;
        float dashDur = 0.0f;
        while (p.dashing() && dashDur < 1.0f) {
            p.update(dt, in, 600.0f);
            maxDash = std::max(maxDash, p.dashOffset());
            dashDur += dt;
        }
        Check(maxDash > 160.0f && maxDash < 170.0f, "dash travels ~168 px (" + FloatToStr(maxDash, 1) + " px)");
        Check(dashDur > 0.24f && dashDur < 0.30f, "dash lasts ~0.26 s (" + FloatToStr(dashDur, 2) + " s)");
        Check(p.dashCooldownFraction() > 0.95f && !p.dashReady(), "dash enters a 1.65 s cooldown");
        in.dashPressed = true;
        ev = p.update(dt, in, 600.0f);
        Check(!ev.dashStarted, "dash cannot be re-triggered during cooldown");
        in.dashPressed = false;
        float retT = 0.0f;
        while ((std::fabs(p.dashOffset()) > 1.0f || !p.dashReady()) && retT < 3.0f) {
            p.update(dt, in, 600.0f);
            retT += dt;
        }
        Check(std::fabs(p.dashOffset()) < 1.0f && p.dashReady(), "dash returns to the runway and cools down (" + FloatToStr(retT, 2) + " s)");
        in.dashPressed = true;
        ev = p.update(dt, in, 600.0f);
        Check(ev.dashStarted, "dash is usable again after cooldown");
        // Dash advances the world X while active and returns the runner to the runway anchor afterwards.
        p.reset();
        const float baseX = p.worldX();
        in = PlayerInput{};
        in.dashPressed = true;
        p.update(dt, in, 600.0f);
        const bool movedForward = p.worldX() > baseX + 1.0f && p.dashing();
        in.dashPressed = false;
        for (int i = 0; i < 600 && (p.dashing() || std::fabs(p.dashOffset()) > 0.5f); ++i) p.update(dt, in, 600.0f);
        Check(movedForward && std::fabs(p.worldX() - baseX) < 1.0f, "dash advances the runner then settles back on its runway");

        // ---- jump cancels slide ----
        p.reset();
        in = PlayerInput{};
        in.slidePressed = true;
        in.slideHeld = true;
        p.update(dt, in, 600.0f);
        in.slidePressed = false;
        in.jumpPressed = true;
        in.jumpHeld = true;
        ev = p.update(dt, in, 600.0f);
        Check(ev.jumped && !p.sliding() && !p.grounded(), "jumping cancels a slide");

        // ---- scaled hitboxes on far lanes ----
        p.reset();
        p.debugPlace(2.0f, 0.0f, true);
        const Rectangle hb = p.hitbox();
        Check(std::fabs(hb.height - 68.0f * LANE_SCALE[2]) < 0.01f && std::fabs(hb.width - 30.0f * LANE_SCALE[2]) < 0.01f,
              "hitbox scales with lane depth");
        Check(std::fabs(hb.x + hb.width * 0.5f - p.worldX()) < 0.01f, "hitbox is centered on the runner's world X");
    }

    // ===========================================================================================================
    Section("Content definitions");
    {
        const auto& chars = Characters();
        Check(chars.size() == CHARACTER_COUNT && chars[0].cost == 0 && chars[1].cost < chars[2].cost && chars[2].cost < chars[3].cost,
              "four runners with ascending coin prices (0/150/350/600)");
        const auto& envs = Environments();
        bool envOk = true;
        for (int i = 0; i < ENV_COUNT; ++i) {
            if (!envs[static_cast<size_t>(i)].name || !envs[static_cast<size_t>(i)].shadowName || envs[static_cast<size_t>(i)].motif != i)
                envOk = false;
        }
        Check(envs.size() == ENV_COUNT && envOk, "four environments with distinct names and motifs");
        Check(AchievementDefs().size() == ACHIEVEMENT_COUNT && MissionTemplates().size() == 8, "10 achievements and 8 mission templates");
        bool powersOk = true;
        for (int i = 0; i < static_cast<int>(PowerUpType::Count); ++i) {
            const PowerUpIconInfo info = PowerUpInfo(static_cast<PowerUpType>(i));
            if (!info.name[0] || !info.shortName[0] || !info.desc[0]) powersOk = false;
        }
        Check(powersOk, "all five power-ups have names and descriptions");
        Check(FormatInt(1234567) == "1,234,567" && FormatInt(-42) == "-42" && FormatMeters(1234.6f) == "1,234 m" &&
                  FormatTime(83.2f) == "01:23" && Uppercase("rift") == "RIFT" && Trim("  ab  ") == "ab",
              "formatting helpers behave");
        Check(SaveSystem::todayKey().size() == 8, "today's date key is YYYYMMDD");
    }

    std::printf("\n==============================================\n");
    std::printf(" SELF-TEST SUMMARY: %d passed, %d failed, %d total\n", gPass, gFail, gPass + gFail);
    std::printf("==============================================\n");
    return gFail;
}

} // namespace rr
