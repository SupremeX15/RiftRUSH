#pragma once
#include "AssetManager.h"
#include "Types.h"

namespace rr {

enum class RunnerPose : int { Run = 0, Jump = 1, Fall = 2, Slide = 3 };

struct RunnerVisuals {
    bool shieldActive = false;
    bool magnetActive = false;
    bool speedActive = false;
    float shieldPulse = 0.0f;   // extra flash right after absorbing a hit
    float invulnTimer = 0.0f;
};

// Draws the fully vector-animated runner at its feet position. All colors, limbs, cloth and
// helmet details are procedural so characters stay crisp at any resolution.
void DrawRunner(const AssetManager& assets, const CharacterDef& def, Vector2 feet, float scale, float phase,
                RunnerPose pose, float dimBlend, float alpha);

// Additive layer: shield bubble, magnet arcs, boost streaks.
void DrawRunnerEffects(const AssetManager& assets, const CharacterDef& def, Vector2 feet, float scale,
                       float phase, RunnerPose pose, float dimBlend, const RunnerVisuals& visuals, float time);

void DrawRunnerPreview(const AssetManager& assets, int characterIndex, Vector2 feet, float scale, float time,
                       float dimBlend, float alpha = 1.0f);

} // namespace rr
