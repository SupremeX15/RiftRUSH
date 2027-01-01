#include "WorldGenerator.h"
#include "Utils.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>

namespace rr {

namespace {

constexpr float W1 = 80.0f, W2 = 520.0f, W3 = 960.0f, W4 = 1400.0f;

float DefaultHeight(PickupType t) {
    switch (t) {
        case PickupType::Coin: return 62.0f;
        case PickupType::EnergyFragment: return 64.0f;
        case PickupType::ShadowPrism: return 68.0f;
        case PickupType::PowerUp: return 74.0f;
    }
    return 62.0f;
}

bool IsOverhead(ObstacleType t) { return t == ObstacleType::LaserGate || t == ObstacleType::HoverSentry; }

float PatternContentEnd(const Pattern& p) {
    float end = 0.0f;
    for (const auto& o : p.obstacles) end = std::max(end, o.dx + 60.0f);
    for (const auto& k : p.pickups) end = std::max(end, k.dx + (k.type == PickupType::PowerUp ? 26.0f : 20.0f));
    if (p.powerupDx >= 0.0f) end = std::max(end, p.powerupDx + 26.0f);
    return end;
}

} // namespace

std::vector<Pattern> WorldGenerator::BuildPatterns() {
    std::vector<Pattern> out;

    auto fresh = [&](const char* name, int tier, bool challenge = false, bool breather = false) {
        Pattern p;
        p.name = name;
        p.tier = tier;
        p.challenge = challenge;
        p.breather = breather;
        return p;
    };
    auto O = [](Pattern& p, ObstacleType t, float dx, int lane, int mask) {
        p.obstacles.push_back({t, dx, lane, mask});
    };
    auto K = [](Pattern& p, PickupType t, float dx, int lane, int mask, float h = -1.0f, PowerUpType power = PowerUpType::Magnet) {
        p.pickups.push_back({t, dx, lane, mask, h, power});
    };
    auto Coins = [&](Pattern& p, float startDx, int lane, int mask, int count = 4, float step = 46.0f, float h = -1.0f) {
        for (int i = 0; i < count; ++i) K(p, PickupType::Coin, startDx + i * step, lane, mask, h);
    };
    auto Arc = [&](Pattern& p, float cx, int lane, int mask, float baseH = 62.0f, float apexH = 104.0f) {
        K(p, PickupType::Coin, cx - 44.0f, lane, mask, baseH);
        K(p, PickupType::Coin, cx, lane, mask, apexH);
        K(p, PickupType::Coin, cx + 44.0f, lane, mask, baseH);
    };
    auto Push = [&](Pattern& p, float tail, float gap, float puDx = -1.0f, int puLane = 1) {
        p.powerupDx = puDx;
        p.powerupLane = puLane;
        p.gap = gap;
        p.hasPrism = false;
        for (const auto& k : p.pickups) if (k.type == PickupType::ShadowPrism) p.hasPrism = true;
        p.length = PatternContentEnd(p) + tail;
        out.push_back(std::move(p));
    };

    // ---------------- Tier 0: readable single-threat introductions ----------------
    {
        Pattern p = fresh("First Steps", 0);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W1, 1, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_BOTH);
        K(p, PickupType::EnergyFragment, 260, 2, DIM_BOTH, 64);
        Push(p, 220, 175, 360, 2);
    }
    {
        Pattern p = fresh("High/Low Intro", 0);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W1, 1, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 0, DIM_BOTH);
        Coins(p, W2 - 45, 0, DIM_BOTH);
        K(p, PickupType::EnergyFragment, 650, 0, DIM_BOTH, 64);
        Push(p, 220, 175, 300, 0);
    }
    {
        Pattern p = fresh("Sidewinder", 0);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_SHADOW);
        Coins(p, W1 - 45, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, 380, 1, DIM_BOTH, 64);
        Coins(p, W2 - 50, 0, DIM_NORMAL);
        K(p, PickupType::ShadowPrism, W2 + 70, 1, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 130, 1, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 190, 1, DIM_SHADOW);
        Push(p, 220, 170, 300, 1);
    }
    {
        Pattern p = fresh("Clear Skies", 0, false, true);
        for (int i = 0; i < 3; ++i) K(p, PickupType::Coin, 40 + i * 46, 0, DIM_BOTH);
        for (int i = 0; i < 3; ++i) K(p, PickupType::Coin, 178 + i * 46, 1, DIM_BOTH);
        for (int i = 0; i < 3; ++i) K(p, PickupType::Coin, 316 + i * 46, 2, DIM_BOTH);
        K(p, PickupType::EnergyFragment, 600, 1, DIM_BOTH, 64);
        Push(p, 220, 140, 480, 1);
    }

    // ---------------- Tier 1: overlaps, optional jump/slide rewards, first set pieces ----------------
    {
        Pattern p = fresh("Low Ropes", 1);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W1, 1, DIM_SHADOW);
        O(p, ObstacleType::LaserGate, W1, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W1, 1, DIM_SHADOW, 20);
        Arc(p, W1, 1, DIM_NORMAL);
        Coins(p, W1 - 45, 0, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_SHADOW);
        Coins(p, W2 - 45, 2, DIM_NORMAL);
        K(p, PickupType::ShadowPrism, W2 + 65, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 760, 2, DIM_BOTH, 64);
        Push(p, 220, 170, 300, 2);
    }
    {
        Pattern p = fresh("Crossroads", 1);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 50, 1, DIM_BOTH);
        O(p, ObstacleType::LaserGate, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W2, 0, DIM_NORMAL, 20);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_SHADOW, 20);
        Coins(p, W2 - 45, 2, DIM_NORMAL);
        K(p, PickupType::ShadowPrism, W2 + 65, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 800, 1, DIM_BOTH, 64);
        Push(p, 220, 175, 300, 1);
    }
    {
        Pattern p = fresh("Gatekeeper", 1);
        O(p, ObstacleType::LaserGate, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W1, 1, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 1, DIM_BOTH, 20);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_BOTH);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_BOTH);
        Coins(p, W2 - 45, 0, DIM_NORMAL);
        K(p, PickupType::ShadowPrism, W2 + 60, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 120, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 180, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 780, 0, DIM_BOTH, 64);
        Coins(p, W3 - 40, 1, DIM_BOTH);
        O(p, ObstacleType::Monolith, W3, 0, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W3, 2, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W3, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W3, 2, DIM_NORMAL, 20);
        K(p, PickupType::EnergyFragment, W3, 0, DIM_SHADOW, 20);
        Push(p, 220, 175, 300, 2);
    }
    {
        Pattern p = fresh("Jump School", 1, true);
        for (int lane = 0; lane < 3; ++lane) O(p, ObstacleType::LowBarrier, W1, lane, DIM_BOTH);
        Arc(p, W1, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_BOTH, 96);
        Push(p, 760, 180);
    }
    {
        Pattern p = fresh("Slide Tunnel", 1, true);
        for (int lane = 0; lane < 3; ++lane) {
            O(p, ObstacleType::LaserGate, W1, lane, DIM_NORMAL);
            O(p, ObstacleType::HoverSentry, W1, lane, DIM_SHADOW);
        }
        Coins(p, W1 - 40, 0, DIM_BOTH, 3, 46.0f, 20.0f);
        K(p, PickupType::EnergyFragment, W1, 1, DIM_BOTH, 20);
        K(p, PickupType::ShadowPrism, W1, 2, DIM_SHADOW, 20);
        Push(p, 560, 180);
    }

    // ---------------- Tier 2: three-wave overlaps and the gauntlet ----------------
    {
        Pattern p = fresh("Pulse Alley", 2);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 50, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_SHADOW, 20);
        O(p, ObstacleType::Monolith, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 1, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 45, 2, DIM_NORMAL);
        K(p, PickupType::ShadowPrism, W2 + 65, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_SHADOW, 20);
        K(p, PickupType::EnergyFragment, 800, 1, DIM_BOTH, 64);
        O(p, ObstacleType::LowBarrier, W3, 0, DIM_BOTH);
        O(p, ObstacleType::LowBarrier, W3, 2, DIM_BOTH);
        Coins(p, W3 - 40, 1, DIM_BOTH);
        Push(p, 220, 165, 300, 1);
    }
    {
        Pattern p = fresh("Mirror Lane", 2);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_NORMAL);
        Coins(p, W1 - 45, 1, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 1, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_SHADOW);
        Coins(p, W2 - 45, 0, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, 640, 0, DIM_NORMAL, 64);
        K(p, PickupType::ShadowPrism, W2 + 65, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 800, 1, DIM_BOTH, 64);
        Push(p, 220, 170, 300, 0);
    }
    {
        Pattern p = fresh("Rift Relay", 2);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_NORMAL);
        Coins(p, W1 - 45, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_SHADOW);
        Coins(p, W2 - 45, 0, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, 640, 0, DIM_NORMAL, 64);
        K(p, PickupType::ShadowPrism, W2 + 65, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 820, 1, DIM_BOTH, 64);
        Push(p, 220, 170, 300, 1);
    }
    {
        Pattern p = fresh("Grid Lock", 2);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W1, 2, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 2, DIM_NORMAL, 20);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_SHADOW, 20);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 45, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W2, 0, DIM_NORMAL, 92);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_SHADOW, 92);
        K(p, PickupType::EnergyFragment, 760, 1, DIM_BOTH, 64);
        O(p, ObstacleType::Monolith, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W3, 2, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W3, 1, DIM_SHADOW);
        Coins(p, W3 - 40, 0, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, 1100, 0, DIM_NORMAL, 64);
        K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 120, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 180, 2, DIM_SHADOW);
        Push(p, 220, 165, 300, 1);
    }
    {
        Pattern p = fresh("Fork in the Road", 2);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_NORMAL);
        Arc(p, W1, 1, DIM_NORMAL);
        Coins(p, W1 - 45, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W1, 2, DIM_SHADOW, 92);
        O(p, ObstacleType::Monolith, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 45, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, 660, 1, DIM_BOTH, 64);
        O(p, ObstacleType::LaserGate, W3, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W3, 1, DIM_SHADOW);
        Coins(p, W3 - 40, 2, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, W3, 0, DIM_NORMAL, 20);
        K(p, PickupType::EnergyFragment, W3, 1, DIM_SHADOW, 20);
        K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 120, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 180, 2, DIM_SHADOW);
        Push(p, 220, 165, 300, 1);
    }
    {
        Pattern p = fresh("Rift Gauntlet", 2, true);
        for (int lane = 0; lane < 3; ++lane) O(p, ObstacleType::LowBarrier, W1, lane, DIM_BOTH);
        Arc(p, W1, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_BOTH, 96);
        const float Wg = 1320.0f;
        for (int lane = 0; lane < 3; ++lane) {
            O(p, ObstacleType::LaserGate, Wg, lane, DIM_NORMAL);
            O(p, ObstacleType::HoverSentry, Wg, lane, DIM_SHADOW);
        }
        Coins(p, Wg - 44, 2, DIM_BOTH, 3, 46.0f, 20.0f);
        K(p, PickupType::EnergyFragment, Wg, 1, DIM_BOTH, 20);
        K(p, PickupType::ShadowPrism, Wg, 0, DIM_SHADOW, 20);
        Push(p, 560, 200);
    }

    // ---------------- Tier 3: dense, interleaved clean-lane routing ----------------
    {
        Pattern p = fresh("Event Horizon", 3);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 50, 1, DIM_BOTH);
        O(p, ObstacleType::Monolith, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 1, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 45, 2, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, W2, 0, DIM_NORMAL, 92);
        K(p, PickupType::ShadowPrism, W2 + 65, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_SHADOW, 92);
        K(p, PickupType::EnergyFragment, 800, 1, DIM_BOTH, 64);
        O(p, ObstacleType::Monolith, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W3, 2, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W3, 1, DIM_SHADOW);
        Coins(p, W3 - 40, 0, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, 1100, 0, DIM_NORMAL, 64);
        K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 120, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 180, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W3, 0, DIM_SHADOW, 20);
        Push(p, 220, 165, 300, 1);
    }
    {
        Pattern p = fresh("Spire Alley", 3);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W1, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 50, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_SHADOW, 92);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 50, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W2, 0, DIM_NORMAL, 92);
        K(p, PickupType::EnergyFragment, 700, 1, DIM_BOTH, 64);
        O(p, ObstacleType::HoverSentry, W3, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W3, 1, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W3, 0, DIM_SHADOW);
        Coins(p, W3 - 40, 2, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, W3, 0, DIM_NORMAL, 20);
        K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 120, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 180, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W3, 0, DIM_SHADOW, 92);
        Push(p, 220, 160, 300, 1);
    }
    {
        Pattern p = fresh("Rift Weave", 3);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_SHADOW);
        Coins(p, W1 - 50, 2, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_NORMAL, 92);
        K(p, PickupType::EnergyFragment, W1, 1, DIM_SHADOW, 92);
        O(p, ObstacleType::Monolith, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W2, 1, DIM_SHADOW);
        Coins(p, W2 - 45, 1, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, 620, 1, DIM_NORMAL, 64);
        Coins(p, W2 - 45, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_SHADOW, 20);
        K(p, PickupType::ShadowPrism, 640, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, 700, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, 760, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 840, 1, DIM_BOTH, 64);
        O(p, ObstacleType::Monolith, W3, 0, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W3, 1, DIM_SHADOW);
        Coins(p, W3 - 40, 2, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, W3, 1, DIM_NORMAL, 20);
        K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 120, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 180, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W3, 0, DIM_SHADOW, 92);
        Push(p, 220, 160, 300, 2);
    }
    {
        Pattern p = fresh("Triple Threat", 3);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_NORMAL);
        Coins(p, W1 - 45, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_SHADOW);
        Coins(p, W2 - 45, 0, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, 620, 0, DIM_NORMAL, 64);
        K(p, PickupType::ShadowPrism, W2 + 65, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 780, 1, DIM_BOTH, 64);
        O(p, ObstacleType::Monolith, W3, 0, DIM_BOTH);
        O(p, ObstacleType::Monolith, W3, 2, DIM_BOTH);
        Coins(p, W3 - 50, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, 1120, 1, DIM_BOTH, 64);
        O(p, ObstacleType::HoverSentry, W4, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W4, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W4, 1, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W4, 2, DIM_SHADOW);
        Coins(p, W4 - 45, 2, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, W4, 0, DIM_NORMAL, 20);
        K(p, PickupType::ShadowPrism, W4 + 60, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W4 + 120, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W4 + 180, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W4, 2, DIM_SHADOW, 92);
        Push(p, 220, 155, 300, 1);
    }

    // ---------------- Additional authored variety ----------------
    {
        Pattern p = fresh("Twin Sidestep", 1);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W1, 0, DIM_SHADOW);
        Coins(p, W1 - 45, 2, DIM_BOTH);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 45, 0, DIM_NORMAL);
        K(p, PickupType::EnergyFragment, W2 + 70, 0, DIM_NORMAL, 64);
        O(p, ObstacleType::HoverSentry, W3, 0, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::LaserGate, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::LaserGate, W3, 1, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 60, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 120, 2, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W3 + 180, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 1180, 1, DIM_BOTH, 64);
        Push(p, 220, 170, 340, 1);
    }
    {
        Pattern p = fresh("Shadow Circuit", 2);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 2, DIM_SHADOW);
        Coins(p, W1 - 45, 1, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 2, DIM_NORMAL, 92);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W2, 1, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W2, 1, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_NORMAL, 92);
        K(p, PickupType::ShadowPrism, W2 + 65, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 800, 2, DIM_BOTH, 64);
        O(p, ObstacleType::HoverSentry, W3, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W3, 2, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W3, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W3, 2, DIM_SHADOW);
        Coins(p, W3 - 45, 1, DIM_BOTH, 3);
        Push(p, 220, 165, 300, 1);
    }
    {
        Pattern p = fresh("Null Lattice", 3);
        O(p, ObstacleType::Monolith, W1, 0, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W1, 0, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W1, 1, DIM_SHADOW);
        Coins(p, W1 - 50, 2, DIM_BOTH);
        K(p, PickupType::EnergyFragment, W1, 0, DIM_SHADOW, 92);
        O(p, ObstacleType::LowBarrier, W2, 0, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 2, DIM_NORMAL);
        O(p, ObstacleType::Monolith, W2, 0, DIM_SHADOW);
        O(p, ObstacleType::HoverSentry, W2, 2, DIM_SHADOW);
        Coins(p, W2 - 45, 1, DIM_BOTH, 3);
        K(p, PickupType::EnergyFragment, W2, 2, DIM_SHADOW, 20);
        K(p, PickupType::ShadowPrism, W2 + 65, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 125, 0, DIM_SHADOW);
        K(p, PickupType::ShadowPrism, W2 + 185, 0, DIM_SHADOW);
        K(p, PickupType::EnergyFragment, 860, 0, DIM_BOTH, 64);
        O(p, ObstacleType::Monolith, W3, 1, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W3, 2, DIM_NORMAL);
        O(p, ObstacleType::LowBarrier, W3, 1, DIM_SHADOW);
        O(p, ObstacleType::Monolith, W3, 2, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W4, 0, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W4, 1, DIM_NORMAL);
        O(p, ObstacleType::HoverSentry, W4, 0, DIM_SHADOW);
        O(p, ObstacleType::LowBarrier, W4, 1, DIM_SHADOW);
        Coins(p, W4 - 45, 2, DIM_BOTH, 3);
        K(p, PickupType::EnergyFragment, W4, 2, DIM_BOTH, 64);
        Push(p, 220, 160, 345, 1);
    }

    return out;
}

int WorldGenerator::MaxTierForDifficulty(float difficulty) {
    const float d = Clamp01(difficulty);
    if (d < 0.22f) return 0;
    if (d < 0.50f) return 1;
    if (d < 0.78f) return 2;
    return 3;
}

std::vector<std::string> WorldGenerator::ValidatePatterns(const std::vector<Pattern>& patterns) {
    std::vector<std::string> errors;
    std::set<std::string> names;
    if (patterns.size() < 8) errors.push_back("too few patterns");
    for (const Pattern& p : patterns) {
        const std::string tag = "[" + p.name + "] ";
        if (p.name.empty()) errors.push_back("pattern with empty name");
        if (!names.insert(p.name).second) errors.push_back(tag + "duplicate pattern name");
        if (p.tier < 0 || p.tier > 3) errors.push_back(tag + "tier out of range");
        if (p.gap < 140.0f) errors.push_back(tag + "gap below 140");
        const float contentEnd = PatternContentEnd(p);
        const float tail = p.length - contentEnd;
        if (tail < 199.0f) errors.push_back(tag + "tail shorter than 200px");

        // Group obstacle waves by x.
        std::map<int, std::vector<const ObstacleSpawn*>> waves;
        for (const auto& o : p.obstacles) {
            if (o.lane < 0 || o.lane >= LANE_COUNT) errors.push_back(tag + "obstacle lane out of range");
            if (o.dx < 0.0f || o.dx > p.length) errors.push_back(tag + "obstacle outside pattern bounds");
            if (o.dimMask < 1 || o.dimMask > 3) errors.push_back(tag + "obstacle dim mask invalid");
            waves[static_cast<int>(std::lround(o.dx))].push_back(&o);
        }
        // Duplicate lane inside the same wave (for the same dimension) would stack hitboxes.
        for (const auto& kv : waves) {
            for (int dimBit = 1; dimBit <= 2; dimBit *= 2) {
                for (int lane = 0; lane < LANE_COUNT; ++lane) {
                    int n = 0;
                    for (const ObstacleSpawn* o : kv.second) if (o->lane == lane && (o->dimMask & dimBit)) ++n;
                    if (n > 1) errors.push_back(tag + "stacked obstacles in one lane at x=" + std::to_string(kv.first));
                }
            }
        }

        int prevWaveX = -100000;
        int forcedType = 0; // 1 jump, 2 slide
        int forcedCount = 0;
        int prevForcedType = 0;
        int prevForcedX = 0;
        int forcedJumpX = -1, forcedSlideX = -1;
        for (const auto& kv : waves) {
            const int x = kv.first;
            const int spacing = x - prevWaveX;
            bool anyForced = false;
            int waveForcedType = 0;
            for (int dimBit = 1; dimBit <= 2; dimBit *= 2) {
                std::array<int, LANE_COUNT> counts{0, 0, 0};
                std::array<bool, LANE_COUNT> allLow{true, true, true};
                std::array<bool, LANE_COUNT> allOverhead{true, true, true};
                int active = 0;
                for (const ObstacleSpawn* o : kv.second) {
                    if (!(o->dimMask & dimBit)) continue;
                    counts[static_cast<size_t>(o->lane)]++;
                    ++active;
                    if (o->type != ObstacleType::LowBarrier) allLow[static_cast<size_t>(o->lane)] = false;
                    if (!IsOverhead(o->type)) allOverhead[static_cast<size_t>(o->lane)] = false;
                }
                if (active == 0) continue;
                int cleanLanes = 0;
                for (int lane = 0; lane < LANE_COUNT; ++lane) if (counts[static_cast<size_t>(lane)] == 0) ++cleanLanes;
                if (cleanLanes == 0) {
                    // Forced waves: every active lane must require the same action.
                    int allLowCount = 0, allOverheadCount = 0, badCount = 0;
                    for (int lane = 0; lane < LANE_COUNT; ++lane) {
                        if (counts[static_cast<size_t>(lane)] == 0) continue;
                        if (allLow[static_cast<size_t>(lane)]) ++allLowCount;
                        else if (allOverhead[static_cast<size_t>(lane)]) ++allOverheadCount;
                        else ++badCount;
                    }
                    if (allLowCount == LANE_COUNT) waveForcedType = std::max(waveForcedType, 1);
                    else if (allOverheadCount == LANE_COUNT) waveForcedType = std::max(waveForcedType, 2);
                    else if (badCount > 0) errors.push_back(tag + "no clean lane for dim " + std::to_string(dimBit) + " at x=" + std::to_string(x));
                }
            }
            if (x != prevWaveX) {
                if (prevWaveX > 0 && spacing < 440) errors.push_back(tag + "waves closer than 440px at x=" + std::to_string(x));
                if (prevForcedType == 1 && spacing < 1200) errors.push_back(tag + "forced jump followed too closely by another wave");
                prevWaveX = x;
            }
            if (waveForcedType != 0) {
                anyForced = true;
                if (!p.challenge) errors.push_back(tag + "forced wave in a non-challenge pattern");
                if (waveForcedType == 1) { ++forcedCount; forcedJumpX = x; }
                if (waveForcedType == 2) { ++forcedCount; forcedSlideX = x; }
                if (forcedCount > 1) {
                    if (!(prevForcedType == 1 && waveForcedType == 2))
                        errors.push_back(tag + "unsupported forced action sequence (only jump -> slide is allowed)");
                    if (x - prevForcedX < 1200) errors.push_back(tag + "jump-to-slide spacing below 1200px");
                }
                prevForcedType = waveForcedType;
                prevForcedX = x;
                (void)forcedType;
                (void)anyForced;
            }
        }
        if (forcedJumpX >= 0 && forcedSlideX < 0 && tail < 700.0f) errors.push_back(tag + "forced jump needs >=700px tail to land");
        if (forcedSlideX >= 0 && tail < 400.0f) errors.push_back(tag + "forced slide needs >=400px tail");
        if (p.challenge && forcedCount == 0) errors.push_back(tag + "challenge pattern has no forced wave");
        if (p.breather && !p.obstacles.empty()) errors.push_back(tag + "breather pattern has obstacles");

        // Power-up slot must be clear of every hazard in both dimensions and away from pickups.
        if (p.powerupDx >= 0.0f) {
            if (p.powerupLane < 0 || p.powerupLane >= LANE_COUNT) errors.push_back(tag + "invalid powerup lane");
            for (const auto& o : p.obstacles) {
                if (std::fabs(o.dx - p.powerupDx) < 90.0f) errors.push_back(tag + "powerup slot too close to obstacle");
            }
            for (const auto& k : p.pickups) {
                if (k.lane == p.powerupLane && std::fabs(k.dx - p.powerupDx) < 36.0f) errors.push_back(tag + "powerup slot overlaps pickup");
            }
        }
        for (const auto& k : p.pickups) {
            if (k.lane < 0 || k.lane >= LANE_COUNT) errors.push_back(tag + "pickup lane out of range");
            if (k.dx < 0.0f || k.dx > p.length) errors.push_back(tag + "pickup outside pattern bounds");
            if (k.type == PickupType::ShadowPrism && k.dimMask != DIM_SHADOW) errors.push_back(tag + "Shadow Prism must be Shadow-only");
            if (k.type == PickupType::Coin && k.dimMask == 0) errors.push_back(tag + "pickup mask invalid");
        }
    }
    const auto has = [&](const char* n) { return names.count(n) > 0; };
    if (!has("Jump School") || !has("Slide Tunnel") || !has("Rift Gauntlet")) errors.push_back("missing required challenge patterns");
    return errors;
}

WorldGenerator::WorldGenerator() {
    patterns_ = BuildPatterns();
    rng_.seed(1);
}

void WorldGenerator::reset(unsigned int seed) {
    obstacles_.clear();
    pickups_.clear();
    rng_.seed(seed);
    spawnCursor_ = 1950.0f;
    powerupCooldown_ = 650.0f;
    lastPattern_ = -1;
    lastTier_ = 0;
    chunksSpawned_ = 0;
    chunksSinceBreather_ = 10;
    lastWasChallenge_ = false;
}

const Pattern& WorldGenerator::choosePattern(int maxTier) {
    std::vector<double> weights(patterns_.size(), 0.0);
    bool any = false;
    for (size_t i = 0; i < patterns_.size(); ++i) {
        const Pattern& p = patterns_[i];
        if (p.tier > maxTier) continue;
        if (p.challenge && (chunksSpawned_ < 2 || lastWasChallenge_)) continue;
        if (p.breather && (chunksSpawned_ < 1 || chunksSinceBreather_ < 4 || lastPattern_ == static_cast<int>(i))) continue;
        double w = 1.0;
        if (p.tier == maxTier) w *= 1.65;
        else if (p.tier == maxTier - 1) w *= 1.0;
        else w *= std::max(0.35, 0.62 - 0.12 * (maxTier - p.tier - 1));
        if (p.hasPrism) w *= 1.28;
        if (p.challenge) w *= 0.50 + 0.12 * maxTier;
        if (p.breather) w *= 0.85;
        if (static_cast<int>(i) == lastPattern_) w *= 0.03; // effectively no immediate repeats
        weights[i] = w;
        if (w > 0.0) any = true;
    }
    if (!any) {
        // Should never happen: tier-0 patterns are always eligible. Fall back to the first eligible tier.
        for (size_t i = 0; i < patterns_.size(); ++i) {
            if (patterns_[i].tier <= maxTier && !patterns_[i].challenge && !patterns_[i].breather) weights[i] = 1.0;
        }
    }
    std::discrete_distribution<size_t> dist(weights.begin(), weights.end());
    const size_t idx = dist(rng_);
    return patterns_[idx];
}

void WorldGenerator::spawn(const Pattern& p, float baseX, float difficulty) {
    const float diff = Clamp01(difficulty);
    for (const auto& o : p.obstacles) {
        Obstacle ob;
        ob.type = o.type;
        ob.lane = o.lane;
        ob.dimMask = o.dimMask;
        ob.x = baseX + o.dx;
        ob.phase = static_cast<float>(rng_() % 6283) * 0.001f;
        obstacles_.push_back(ob);
    }
    for (const auto& k : p.pickups) {
        Pickup kp;
        kp.type = k.type;
        kp.power = k.power;
        kp.lane = k.lane;
        kp.dimMask = k.dimMask;
        kp.x = baseX + k.dx;
        kp.height = k.height < 0.0f ? DefaultHeight(k.type) : k.height;
        kp.phase = static_cast<float>(rng_() % 6283) * 0.001f;
        pickups_.push_back(kp);
    }
    // Generator-injected power-up at the pattern's guaranteed-clear slot.
    if (p.powerupDx >= 0.0f && powerupCooldown_ <= 0.0f) {
        Pickup kp;
        kp.type = PickupType::PowerUp;
        kp.power = static_cast<PowerUpType>(rng_() % static_cast<unsigned>(PowerUpType::Count));
        kp.lane = p.powerupLane;
        kp.dimMask = DIM_BOTH;
        kp.x = baseX + p.powerupDx;
        kp.height = DefaultHeight(PickupType::PowerUp);
        kp.phase = static_cast<float>(rng_() % 6283) * 0.001f;
        pickups_.push_back(kp);
        // Next power-up after roughly 1900-2800 px of new world content.
        powerupCooldown_ = 1900.0f + static_cast<float>(rng_() % 901);
    }
    (void)diff;
}

void WorldGenerator::update(float dt, float scrollSpeed, float difficulty) {
    dt = ClampT(dt, 0.0f, 0.1f);
    const float dx = scrollSpeed * dt;
    for (auto& o : obstacles_) o.x -= dx;
    for (auto& k : pickups_) k.x -= dx;
    obstacles_.erase(std::remove_if(obstacles_.begin(), obstacles_.end(), [](const Obstacle& o) { return o.x < DESPAWN_X; }), obstacles_.end());
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [](const Pickup& k) { return k.x < DESPAWN_X; }), pickups_.end());

    spawnCursor_ -= dx;
    const float diff = Clamp01(difficulty);
    const int maxTier = MaxTierForDifficulty(diff);
    int guard = 0;
    while (spawnCursor_ < SPAWN_X && guard++ < 8) {
        const Pattern& p = choosePattern(maxTier);
        const int idx = static_cast<int>(&p - patterns_.data());
        float gap = p.gap * Lerp(1.12f, 0.82f, diff) * (0.90f + static_cast<float>(rng_() % 1001) * 0.00025f);
        if (p.challenge || lastWasChallenge_) gap += 50.0f;
        const float advance = p.length + gap;
        powerupCooldown_ = std::max(0.0f, powerupCooldown_ - advance);
        spawn(p, spawnCursor_, diff);
        spawnCursor_ += advance;
        lastPattern_ = idx;
        lastTier_ = p.tier;
        lastWasChallenge_ = p.challenge;
        ++chunksSpawned_;
        chunksSinceBreather_ = p.breather ? 0 : chunksSinceBreather_ + 1;
    }
}

void WorldGenerator::spawnPatternForTest(int patternIndex, float baseX, float difficulty, bool allowPowerup) {
    if (patternIndex < 0 || patternIndex >= static_cast<int>(patterns_.size())) return;
    const Pattern& p = patterns_[patternIndex];
    if (allowPowerup) powerupCooldown_ = 0.0f;
    spawn(p, baseX, difficulty);
}

void WorldGenerator::beginTutorial() {
    obstacles_.clear();
    pickups_.clear();
    tutorialMode_ = true;
    spawnCursor_ = 1.0e9f; // hold procedural spawning until endTutorial()
    chunksSpawned_ = 2;
    chunksSinceBreather_ = 10;
    lastPattern_ = -1;
    lastTier_ = 0;
    lastWasChallenge_ = false;
    powerupCooldown_ = 650.0f;
}

void WorldGenerator::addTutorialObstacle(ObstacleType type, float x, int lane, int dimMask, int tag) {
    Obstacle ob;
    ob.type = type;
    ob.lane = ClampT(lane, 0, LANE_COUNT - 1);
    ob.dimMask = dimMask;
    ob.x = x;
    ob.phase = static_cast<float>(rng_() % 6283) * 0.001f;
    ob.tag = tag;
    obstacles_.push_back(ob);
}

void WorldGenerator::addTutorialPickup(PickupType type, float x, int lane, int dimMask, float height) {
    Pickup kp;
    kp.type = type;
    kp.power = PowerUpType::Magnet;
    kp.lane = ClampT(lane, 0, LANE_COUNT - 1);
    kp.dimMask = dimMask;
    kp.x = x;
    kp.height = height < 0.0f ? DefaultHeight(type) : height;
    kp.phase = static_cast<float>(rng_() % 6283) * 0.001f;
    pickups_.push_back(kp);
}

void WorldGenerator::endTutorial() {
    if (!tutorialMode_) return;
    tutorialMode_ = false;
    obstacles_.erase(std::remove_if(obstacles_.begin(), obstacles_.end(), [](const Obstacle& o) { return o.tag != 0; }),
                     obstacles_.end());
    // Give the runner a short breather before procedural patterns start arriving again.
    spawnCursor_ = SPAWN_X + 420.0f;
    chunksSpawned_ = 2;
    chunksSinceBreather_ = 10;
    lastPattern_ = -1;
    lastTier_ = 0;
    lastWasChallenge_ = false;
    powerupCooldown_ = 420.0f;
}

} // namespace rr
