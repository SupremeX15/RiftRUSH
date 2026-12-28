#include "Background.h"
#include "Utils.h"
#include <cmath>

namespace rr {

namespace {

Color Alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(ClampT(c.a * Clamp01(a), 0.0f, 255.0f));
    return c;
}

void Glow(const AssetManager& assets, Vector2 pos, float w, float h, Color c) {
    const Texture2D& t = assets.Glow();
    if (t.id == 0 || c.a == 0) return;
    DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)},
                   {pos.x - w * 0.5f, pos.y - h * 0.5f, w, h}, {w * 0.5f, h * 0.5f}, 0.0f, c);
}

void RingSprite(const AssetManager& assets, Vector2 pos, float size, Color c, float rot) {
    const Texture2D& t = assets.Ring();
    if (t.id == 0 || c.a == 0) return;
    DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)},
                   {pos.x - size * 0.5f, pos.y - size * 0.5f, size, size}, {size * 0.5f, size * 0.5f}, rot, c);
}

constexpr float kFarW = 2048.0f;
constexpr float kFarH = 360.0f;
constexpr float kNearW = 2048.0f;
constexpr float kNearH = 300.0f;

} // namespace

void Background::draw(const AssetManager& assets, const EnvDef& env, int envIndex, int prevEnvIndex, float envFade,
                      float shiftBlend, float scroll, float time, float speedRatio) const {
    const float fade = Clamp01(envFade);
    if (prevEnvIndex != envIndex && fade < 0.999f) {
        drawSkyOne(assets, prevEnvIndex, shiftBlend, scroll, time, 1.0f);
        if (fade > 0.001f) drawSkyOne(assets, envIndex, shiftBlend, scroll, time, fade);
    } else {
        drawSkyOne(assets, envIndex, shiftBlend, scroll, time, 1.0f);
    }
    drawRunways(assets, env, shiftBlend, scroll, time, speedRatio);
}

void Background::drawSkyOne(const AssetManager& assets, int envIndex, float shiftBlend, float scroll, float time,
                            float alpha) const {
    envIndex = ClampT(envIndex, 0, ENV_COUNT - 1);
    const EnvDef& env = Environments()[static_cast<size_t>(envIndex)];
    const float b = Clamp01(shiftBlend);

    const Color top = LerpColor(env.skyTopN, env.skyTopS, b);
    const Color mid = LerpColor(env.skyMidN, env.skyMidS, b);
    const Color bot = LerpColor(env.skyBotN, env.skyBotS, b);
    const Color accN = LerpColor(env.accentN, env.accentS, b);
    const Color acc2 = LerpColor(env.accent2N, env.accent2S, b);

    // ---- gradient sky ----
    DrawRectangleGradientV(0, 0, SCREEN_W, 236, Alpha(top, alpha), Alpha(mid, alpha));
    DrawRectangleGradientV(0, 236, SCREEN_W, 250, Alpha(mid, alpha), Alpha(bot, alpha));
    // horizon glow band
    const float horizonY = 470.0f;
    DrawRectangleGradientV(0, 392, SCREEN_W, 110, Alpha(bot, 0.0f * alpha), Alpha(LerpColor(bot, accN, 0.28f), 0.55f * alpha));

    // ---- stars ----
    for (int i = 0; i < 110; ++i) {
        const float hx = Hash01(static_cast<unsigned>(i) * 7u + 13u);
        const float hy = Hash01(static_cast<unsigned>(i) * 13u + 91u);
        const float hs = Hash01(static_cast<unsigned>(i) * 29u + 5u);
        const float x = std::fmod(hx * 1400.0f - scroll * (0.004f + 0.006f * hs) + 1400.0f, 1400.0f) - 60.0f;
        const float y = 12.0f + hy * 300.0f;
        const float tw = 0.45f + 0.55f * std::sin(time * (1.2f + hs * 2.4f) + i * 1.7f);
        const Color sc = (i % 9 == 0) ? LerpColor(acc2, WHITE, 0.4f) : WHITE;
        const float a = (0.25f + 0.55f * hs) * (0.55f + 0.45f * tw) * Lerp(0.8f, 1.0f, b) * alpha;
        DrawCircleV({x, y}, 0.9f + hs * 1.5f, Alpha(sc, a * 0.75f));
        if (hs > 0.82f) {
            BeginBlendMode(BLEND_ADDITIVE);
            Glow(assets, {x, y}, 22.0f + 10.0f * tw, 22.0f + 10.0f * tw, Alpha(sc, a * 0.5f));
            EndBlendMode();
        }
    }

    // ---- celestial motif ----
    const Vector2 cpos{975.0f, 158.0f};
    const float bob = std::sin(time * 0.35f) * 5.0f;
    const Vector2 cp{cpos.x, cpos.y + bob};
    switch (env.motif) {
        case 0: {
            // Large ringed planet.
            BeginBlendMode(BLEND_ADDITIVE);
            Glow(assets, cp, 520.0f, 520.0f, Alpha(accN, 0.16f * alpha));
            EndBlendMode();
            DrawCircleV(cp, 86.0f, Alpha(LerpColor(bot, top, 0.25f), alpha));
            DrawCircleV({cp.x - 20.0f, cp.y - 22.0f}, 70.0f, Alpha(LerpColor(bot, accN, 0.22f), 0.85f * alpha));
            // banding arcs
            for (int i = 0; i < 4; ++i) {
                const float yy = cp.y - 44.0f + i * 26.0f;
                const float halfW = std::sqrt(std::max(0.0f, 86.0f * 86.0f - (yy - cp.y) * (yy - cp.y)));
                DrawLineEx({cp.x - halfW + 6.0f, yy}, {cp.x + halfW - 6.0f, yy + 4.0f}, 3.0f, Alpha(accN, 0.16f * alpha));
            }
            // tilted ring front half
            for (int pass = 0; pass < 2; ++pass) {
                const bool frontHalf = pass == 0;
                const float tilt = -0.32f;
                for (int seg = 0; seg < 48; ++seg) {
                    const float t0 = PI + seg * (PI / 48.0f);
                    const float t1 = PI + (seg + 0.9f) * (PI / 48.0f);
                    const float rx = 150.0f, ry = 30.0f;
                    auto ringPoint = [&](float t) {
                        const float ex = std::cos(t) * rx, ey = std::sin(t) * ry;
                        return Vector2{cp.x + ex * std::cos(tilt) - ey * std::sin(tilt),
                                       cp.y + ex * std::sin(tilt) + ey * std::cos(tilt)};
                    };
                    const Vector2 p0 = ringPoint(t0);
                    const Vector2 p1 = ringPoint(t1);
                    const bool isFront = p1.y >= cp.y;
                    if (isFront == frontHalf) {
                        const Color rc = (seg % 3 == 0) ? accN : LerpColor(accN, acc2, 0.55f);
                        DrawLineEx(p0, p1, frontHalf ? 4.0f : 2.2f, Alpha(frontHalf ? rc : ScaleColor(rc, 0.6f), (frontHalf ? 0.85f : 0.35f) * alpha));
                    }
                }
            }
            // small moon
            DrawCircleV({cp.x + 150.0f, cp.y - 74.0f + std::sin(time * 0.5f) * 4.0f}, 14.0f, Alpha(acc2, 0.9f * alpha));
            break;
        }
        case 1: {
            // Binary moons over a soft nebula.
            BeginBlendMode(BLEND_ADDITIVE);
            Glow(assets, cp, 560.0f, 420.0f, Alpha(accN, 0.15f * alpha));
            Glow(assets, {cp.x + 110.0f, cp.y + 20.0f}, 380.0f, 300.0f, Alpha(acc2, 0.10f * alpha));
            EndBlendMode();
            const Vector2 m1{cp.x - 58.0f, cp.y + 6.0f};
            const Vector2 m2{cp.x + 96.0f, cp.y + 34.0f + std::sin(time * 0.4f) * 4.0f};
            DrawCircleV(m1, 64.0f, Alpha(LerpColor(bot, accN, 0.30f), alpha));
            DrawCircleV({m1.x - 18.0f, m1.y - 16.0f}, 50.0f, Alpha(LerpColor(bot, accN, 0.55f), 0.85f * alpha));
            DrawCircleV(m1, 64.0f, Alpha(WHITE, 0.05f * alpha));
            DrawCircleLinesV(m1, 75.0f + std::sin(time * 1.3f) * 2.0f, Alpha(accN, 0.28f * alpha));
            DrawCircleV(m2, 34.0f, Alpha(LerpColor(bot, acc2, 0.35f), alpha));
            DrawCircleV({m2.x - 10.0f, m2.y - 9.0f}, 26.0f, Alpha(LerpColor(bot, acc2, 0.65f), 0.85f * alpha));
            for (int i = 0; i < 3; ++i) {
                const float rr = 58.0f + i * 24.0f;
                const float a0 = time * (8.0f + i * 3.0f) + i * 40.0f;
                DrawRing(m2, rr, rr + 2.0f, a0, a0 + 70.0f, 20, Alpha(acc2, 0.35f * alpha));
            }
            break;
        }
        case 2: {
            // Eclipse sun with coronal flare.
            BeginBlendMode(BLEND_ADDITIVE);
            Glow(assets, cp, 600.0f, 600.0f, Alpha(accN, 0.20f * alpha));
            EndBlendMode();
            for (int i = 0; i < 14; ++i) {
                const float ang = i * (2.0f * PI / 14.0f) + time * 0.05f;
                const float len = 150.0f + 34.0f * std::sin(time * 0.8f + i * 1.9f);
                DrawLineEx({cp.x + std::cos(ang) * 96.0f, cp.y + std::sin(ang) * 96.0f},
                           {cp.x + std::cos(ang) * len, cp.y + std::sin(ang) * len}, 3.0f, Alpha(accN, 0.25f * alpha));
            }
            DrawCircleV(cp, 104.0f, Alpha(LerpColor(accN, acc2, 0.4f), 0.55f * alpha));
            DrawCircleV(cp, 96.0f, Alpha(accN, alpha));
            DrawCircleV({cp.x - 2.0f, cp.y - 2.0f}, 82.0f, Alpha(LerpColor(mid, top, 0.6f), alpha));
            // bright corona crescent
            for (int i = 0; i < 16; ++i) {
                const float a0 = -0.9f + i * 0.12f + 0.08f * std::sin(time * 1.5f + i);
                const float x0 = cp.x + std::cos(a0) * 94.0f, y0 = cp.y + std::sin(a0) * 94.0f;
                DrawCircleV({x0, y0}, 3.0f, Alpha(LerpColor(accN, WHITE, 0.5f), 0.75f * alpha));
            }
            // thin orbital rings
            DrawEllipseLines(static_cast<int>(cp.x), static_cast<int>(cp.y), 210.0f, 44.0f, Alpha(acc2, 0.22f * alpha));
            DrawEllipseLines(static_cast<int>(cp.x), static_cast<int>(cp.y), 250.0f, 62.0f, Alpha(acc2, 0.12f * alpha));
            break;
        }
        default: {
            // Halo gate: concentric luminous rings behind a diamond core.
            const Vector2 gp{cp.x, cp.y - 6.0f};
            BeginBlendMode(BLEND_ADDITIVE);
            Glow(assets, gp, 620.0f, 620.0f, Alpha(accN, 0.16f * alpha));
            RingSprite(assets, gp, 430.0f, Alpha(accN, 0.20f * alpha), time * 6.0f);
            RingSprite(assets, gp, 320.0f, Alpha(acc2, 0.22f * alpha), -time * 9.0f);
            EndBlendMode();
            for (int i = 0; i < 5; ++i) {
                const float r = 74.0f + i * 22.0f;
                const float a0 = time * (12.0f + i * 5.0f) * ((i % 2) ? -1.0f : 1.0f) + i * 35.0f;
                DrawRing(gp, r, r + 3.5f, a0, a0 + 150.0f, 32, Alpha(i % 2 ? acc2 : accN, 0.55f * alpha));
                DrawRing(gp, r, r + 2.0f, a0 + 195.0f, a0 + 235.0f, 10, Alpha(WHITE, 0.35f * alpha));
            }
            const float cr = 62.0f;
            DrawTriangle({gp.x, gp.y - cr}, {gp.x - cr * 0.72f, gp.y}, {gp.x, gp.y + cr}, Alpha(LerpColor(accN, acc2, 0.4f), alpha));
            DrawTriangle({gp.x, gp.y - cr}, {gp.x + cr * 0.72f, gp.y}, {gp.x, gp.y + cr}, Alpha(LerpColor(acc2, accN, 0.5f), alpha));
            DrawTriangle({gp.x, gp.y - cr * 0.55f}, {gp.x - cr * 0.34f, gp.y}, {gp.x, gp.y + cr * 0.55f}, Alpha(LerpColor(top, accN, 0.35f), alpha));
            DrawTriangle({gp.x, gp.y - cr * 0.55f}, {gp.x + cr * 0.34f, gp.y}, {gp.x, gp.y + cr * 0.55f}, Alpha(LerpColor(top, acc2, 0.35f), alpha));
            DrawCircleV(gp, 7.0f, Alpha(WHITE, 0.9f * alpha));
            break;
        }
    }

    // ---- soft horizon haze behind city ----
    BeginBlendMode(BLEND_ADDITIVE);
    Glow(assets, {SCREEN_W * 0.5f, 452.0f}, 1900.0f, 320.0f, Alpha(LerpColor(env.fogN, env.fogS, b), 0.34f * alpha));
    EndBlendMode();

    // ---- parallax skyline strips ----
    const Color farTint = Alpha(LerpColor(WHITE, LerpColor(env.farTint, env.farTint, b), 0.22f), 0.92f * alpha);
    const Color nearTint = Alpha(LerpColor(WHITE, LerpColor(env.nearTint, env.nearTint, b), 0.18f), alpha);
    const Texture2D& far = assets.Skyline(envIndex, b > 0.5f ? 1 : 0, 0);
    if (far.id != 0) {
        const float off = std::fmod(scroll * 0.035f, kFarW);
        const float y = LANE_GROUND[2] - kFarH + 24.0f;
        for (int k = 0; k < 2; ++k) {
            const float x = -off + k * kFarW;
            DrawTexturePro(far, {0, 0, static_cast<float>(far.width), static_cast<float>(far.height)},
                           {x, y, kFarW, kFarH}, {0, 0}, 0.0f, farTint);
        }
    }
    // haze band between layers
    DrawRectangleGradientV(0, 318, SCREEN_W, 136, Alpha(LerpColor(env.fogN, env.fogS, b), 0.0f),
                           Alpha(LerpColor(env.fogN, env.fogS, b), 0.34f * alpha));
    const Texture2D& near = assets.Skyline(envIndex, b > 0.5f ? 1 : 0, 1);
    if (near.id != 0) {
        const float off = std::fmod(scroll * 0.09f, kNearW);
        const float y = LANE_GROUND[2] - kNearH + 12.0f;
        for (int k = 0; k < 2; ++k) {
            const float x = -off + k * kNearW;
            DrawTexturePro(near, {0, 0, static_cast<float>(near.width), static_cast<float>(near.height)},
                           {x, y, kNearW, kNearH}, {0, 0}, 0.0f, nearTint);
        }
    }
    (void)horizonY;
}

void Background::drawRunway(const AssetManager& assets, int lane, const EnvDef& env, float shiftBlend, float scroll,
                            float time) const {
    const float b = Clamp01(shiftBlend);
    const float s = LANE_SCALE[lane];
    const float gy = LANE_GROUND[lane];
    const Color laneCol = LerpColor(env.laneN, env.laneS, b);
    const Color acc = LerpColor(env.accentN, env.accentS, b);
    const Color acc2 = LerpColor(env.accent2N, env.accent2S, b);

    const float heights[LANE_COUNT] = {62.0f, 50.0f, 42.0f};
    const float top = gy - 5.0f * s;
    const float h = heights[lane];
    const float bottom = top + h;

    // soft drop shadow under the floating runway
    DrawRectangleGradientV(0, static_cast<int>(bottom), SCREEN_W, 26, {0, 0, 0, 120}, {0, 0, 0, 0});

    // deck body
    const Color deckTop = LerpColor(laneCol, acc, 0.14f + 0.10f * b);
    const Color deckBot = ScaleColor(laneCol, 0.42f);
    DrawRectangleGradientV(0, static_cast<int>(top), SCREEN_W, static_cast<int>(h), deckTop, deckBot);
    // subtle horizontal sheen line mid-deck
    DrawRectangleRec({0, top + h * 0.45f, static_cast<float>(SCREEN_W), 1.5f}, Alpha(LerpColor(laneCol, WHITE, 0.35f), 0.12f));

    // scrolling deck ticks
    const float spacing = 96.0f * s;
    const float offset = std::fmod(scroll * s, spacing);
    for (float x = -offset; x < SCREEN_W + spacing; x += spacing) {
        DrawRectangleRec({x, top + h * 0.60f, 38.0f * s, 2.0f}, Alpha(LerpColor(laneCol, WHITE, 0.5f), 0.22f));
        DrawRectangleRec({x + spacing * 0.5f, top + h * 0.78f, 14.0f * s, 2.0f}, Alpha(LerpColor(laneCol, WHITE, 0.5f), 0.13f));
    }

    // top rail with colored edge lights
    DrawRectangleRec({0, top - 3.0f, static_cast<float>(SCREEN_W), 3.0f}, Alpha(LerpColor(laneCol, acc, 0.55f), 0.95f));
    DrawLineEx({0, top - 2.5f}, {static_cast<float>(SCREEN_W), top - 2.5f}, 1.2f, Alpha(LerpColor(acc, WHITE, 0.5f), 0.75f));
    const float lampSpacing = 214.0f * s;
    const float lampOff = std::fmod(scroll * s, lampSpacing);
    for (float x = -lampOff; x < SCREEN_W + lampSpacing; x += lampSpacing) {
        const float tw = 0.65f + 0.35f * std::sin(time * 3.0f + x * 0.012f + lane);
        DrawRectangleRec({x, top - 4.0f, 22.0f * s, 4.0f * s}, Alpha(LerpColor(acc, WHITE, 0.35f), 0.9f));
        BeginBlendMode(BLEND_ADDITIVE);
        Glow(assets, {x + 11.0f * s, top - 2.0f}, 46.0f * s, 22.0f * s, Alpha(acc, 0.38f * tw));
        EndBlendMode();
    }

    // bottom underside trim
    DrawRectangleRec({0, bottom - 4.0f, static_cast<float>(SCREEN_W), 4.0f}, Alpha(ScaleColor(laneCol, 0.28f), 1.0f));
    DrawLineEx({0, bottom - 0.5f}, {static_cast<float>(SCREEN_W), bottom - 0.5f}, 1.0f, Alpha(acc2, 0.35f));

    // depth haze over far runways so they sit back in the scene
    if (lane > 0) {
        const float haze = lane == 2 ? 0.22f : 0.10f;
        DrawRectangleRec({0, top - 3.0f, static_cast<float>(SCREEN_W), h + 3.0f},
                         Alpha(LerpColor(env.fogN, env.fogS, b), haze));
    }
}

void Background::drawRunways(const AssetManager& assets, const EnvDef& env, float shiftBlend, float scroll, float time,
                             float speedRatio) const {
    const float b = Clamp01(shiftBlend);
    // dark foundation gradient behind the runway deck area
    const Color baseTop = LerpColor({10, 12, 34, 255}, {20, 6, 22, 255}, b);
    const Color baseBot = LerpColor({3, 4, 14, 255}, {6, 2, 9, 255}, b);
    DrawRectangleGradientV(0, 420, SCREEN_W, 300, Alpha(baseTop, 0.0f), Alpha(baseTop, 0.92f));
    DrawRectangleGradientV(0, 500, SCREEN_W, 220, Alpha(baseTop, 0.35f), Alpha(baseBot, 1.0f));

    // ambient glow along the ground plane
    const Color acc = LerpColor(env.accentN, env.accentS, b);
    const Color acc2 = LerpColor(env.accent2N, env.accent2S, b);
    BeginBlendMode(BLEND_ADDITIVE);
    Glow(assets, {SCREEN_W * 0.55f, 610.0f}, 1700.0f, 300.0f, Alpha(acc, 0.10f + 0.05f * speedRatio));
    Glow(assets, {SCREEN_W * 0.3f, 520.0f}, 1200.0f, 200.0f, Alpha(acc2, 0.07f));
    EndBlendMode();

    for (int lane = LANE_COUNT - 1; lane >= 0; --lane) drawRunway(assets, lane, env, shiftBlend, scroll, time);
}

void Background::drawOverlay(const AssetManager& assets, float shiftBlend, float time, float shiftKick,
                             float hurtFlash, float speedRatio) const {
    const float b = Clamp01(shiftBlend);
    // shadow-world crimson edge wash
    const float edgeA = 0.10f * b + 0.14f * shiftKick;
    if (edgeA > 0.005f) {
        const Color ec{255, 48, 110, static_cast<unsigned char>(255 * Clamp01(edgeA))};
        DrawRectangleGradientH(0, 0, 220, SCREEN_H, ec, Alpha(ec, 0.0f));
        DrawRectangleGradientH(SCREEN_W - 220, 0, 220, SCREEN_H, Alpha(ec, 0.0f), ec);
        DrawRectangleGradientV(0, 0, SCREEN_W, 130, ec, Alpha(ec, 0.0f));
    }
    // cool normal-world rim glow for contrast
    if (b < 0.99f) {
        const Color cc{62, 180, 255, static_cast<unsigned char>(40 * (1.0f - b))};
        DrawRectangleGradientV(0, SCREEN_H - 120, SCREEN_W, 120, Alpha(cc, 0.0f), cc);
    }
    // shift flash
    if (shiftKick > 0.01f) {
        const Color base = b > 0.5f ? Color{255, 90, 170, 255} : Color{90, 220, 255, 255};
        DrawRectangleRec({0, 0, SCREEN_W, SCREEN_H}, Alpha(base, 0.20f * shiftKick));
    }
    // hit flash
    if (hurtFlash > 0.01f) {
        DrawRectangleRec({0, 0, SCREEN_W, SCREEN_H}, Color{255, 40, 60, static_cast<unsigned char>(150 * Clamp01(hurtFlash))});
    }

    // vignette
    const Texture2D& vig = assets.Vignette();
    if (vig.id != 0) {
        DrawTexturePro(vig, {0, 0, static_cast<float>(vig.width), static_cast<float>(vig.height)},
                       {0, 0, static_cast<float>(SCREEN_W), static_cast<float>(SCREEN_H)}, {0, 0}, 0.0f,
                       Color{255, 255, 255, static_cast<unsigned char>(150 + 40 * b)});
    }
    // scanlines
    const Texture2D& scan = assets.Scanlines();
    if (scan.id != 0) {
        for (int y = 0; y < SCREEN_H; y += 4) {
            DrawTexturePro(scan, {0, 0, static_cast<float>(scan.width), static_cast<float>(scan.height)},
                           {0, static_cast<float>(y), static_cast<float>(SCREEN_W), 1.0f}, {0, 0}, 0.0f,
                           Color{255, 255, 255, 18});
        }
    }
    (void)time;
    (void)speedRatio;
}

} // namespace rr
