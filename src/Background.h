#pragma once
#include "AssetManager.h"
#include "Types.h"

namespace rr {

// Paints the full game world backdrop: dimension-blended sky, celestial motif, parallax skylines,
// the three pseudo-perspective runways and full-screen post overlays. Everything is procedural or
// drawn from the generated texture atlases, so the backdrop follows the active environment and
// Reality Shift state continuously.
class Background {
public:
    // Draws sky through runways. Environment crossfades: previous environment is drawn first, then
    // the current environment at envFade alpha.
    void draw(const AssetManager& assets, const EnvDef& env, int envIndex, int prevEnvIndex, float envFade,
              float shiftBlend, float scroll, float time, float speedRatio) const;

    // Foreground post-processing pass (vignette, scanlines, shift tint, hit flash).
    void drawOverlay(const AssetManager& assets, float shiftBlend, float time, float shiftKick,
                     float hurtFlash, float speedRatio) const;

private:
    void drawSkyOne(const AssetManager& assets, int envIndex, float shiftBlend, float scroll, float time,
                    float alpha) const;
    void drawRunways(const AssetManager& assets, const EnvDef& env, float shiftBlend, float scroll, float time,
                     float speedRatio) const;
    void drawRunway(const AssetManager& assets, int lane, const EnvDef& env, float shiftBlend, float scroll,
                    float time) const;
};

} // namespace rr
