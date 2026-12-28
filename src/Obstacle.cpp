#include "Obstacle.h"
#include "Utils.h"
#include <cmath>

namespace rr {

const ObstacleSpec& GetObstacleSpec(ObstacleType type) {
    static const ObstacleSpec specs[] = {
        {40.0f, 38.0f, 0.0f, 58.0f},    // LowBarrier: jump
        {58.0f, 104.0f, 44.0f, 76.0f},  // LaserGate: slide
        {48.0f, 46.0f, 44.0f, 74.0f},   // HoverSentry: slide
        {46.0f, 154.0f, 0.0f, 68.0f},   // Monolith: change lane
    };
    const int idx = ClampT(static_cast<int>(type), 0, 3);
    return specs[idx];
}

Rectangle ObstacleHitbox(const Obstacle& o) {
    const ObstacleSpec& sp = GetObstacleSpec(o.type);
    const int lane = ClampT(o.lane, 0, LANE_COUNT - 1);
    const float s = LANE_SCALE[lane];
    const float w = sp.hitWidth * s;
    const float h = sp.hitHeight * s;
    return {o.x - w * 0.5f, LANE_GROUND[lane] - (sp.bottomOffset + sp.hitHeight) * s, w, h};
}

float ObstacleVisibility(int dimMask, float shiftBlend) {
    const float b = Clamp01(shiftBlend);
    const bool n = (dimMask & DIM_NORMAL) != 0;
    const bool s = (dimMask & DIM_SHADOW) != 0;
    if (n && s) return 1.0f;
    if (n) return 1.0f - b;
    if (s) return b;
    return 0.0f;
}

namespace {

Color Alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(ClampT(c.a * ClampT(a, 0.0f, 1.0f), 0.0f, 255.0f));
    return c;
}

struct ObsStyle {
    Color accent;
    Color accent2;
    Color body;
    Color bodyHi;
    Color dark;
    Color light;
    Color glow;
};

ObsStyle MakeStyle(const EnvDef& env, float sb) {
    const float d = Clamp01(sb);
    ObsStyle st;
    st.accent = LerpColor(env.accentN, env.accentS, d);
    st.accent2 = LerpColor(env.accent2N, env.accent2S, d);
    st.body = LerpColor({26, 36, 86, 255}, {40, 14, 38, 255}, d);
    st.bodyHi = LerpColor({48, 68, 138, 255}, {78, 24, 62, 255}, d);
    st.dark = LerpColor({8, 11, 30, 255}, {16, 5, 18, 255}, d);
    st.light = LerpColor({214, 236, 255, 255}, {255, 212, 216, 255}, d);
    st.glow = LerpColor(env.accentN, env.accentS, d);
    return st;
}

void GlowSprite(const AssetManager& assets, Vector2 pos, float w, float h, Color c) {
    const Texture2D& t = assets.Glow();
    if (t.id == 0) return;
    DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)},
                   {pos.x - w * 0.5f, pos.y - h * 0.5f, w, h}, {w * 0.5f, h * 0.5f}, 0.0f, c);
}

void DrawShadow(const Obstacle& o, float s, float w, float alpha) {
    DrawEllipse(static_cast<int>(o.x), static_cast<int>(LANE_GROUND[o.lane] + 5.0f), w * 0.62f, 7.5f * s,
                {2, 3, 12, static_cast<unsigned char>(130 * alpha)});
}

void DrawLowBarrier(const AssetManager& assets, const Obstacle& o, const ObsStyle& st, float s, float time, float alpha) {
    const float gx = o.x;
    const float gy = LANE_GROUND[o.lane];
    const float pulse = 0.5f + 0.5f * std::sin(time * 4.0f + o.phase);
    DrawShadow(o, s, 64.0f * s, alpha);
    // Body trapezoid
    const float halfBottom = 27.0f * s, halfTop = 22.0f * s, h = 40.0f * s;
    const Vector2 pts[6] = {
        {gx - halfBottom, gy}, {gx - halfBottom, gy - h * 0.42f}, {gx - halfTop, gy - h},
        {gx + halfTop, gy - h}, {gx + halfBottom, gy - h * 0.42f}, {gx + halfBottom, gy}};
    DrawTriangle(pts[0], pts[1], pts[2], Alpha(st.dark, alpha));
    DrawTriangle(pts[0], pts[2], pts[5], Alpha(st.body, alpha));
    DrawTriangle(pts[2], pts[3], pts[4], Alpha(st.bodyHi, alpha));
    DrawTriangle(pts[2], pts[4], pts[5], Alpha(st.body, alpha));
    // Rim light
    DrawLineEx(pts[2], pts[3], 2.6f * s, Alpha(st.light, alpha));
    DrawLineEx(pts[1], pts[2], 2.2f * s, Alpha(st.accent, alpha * 0.9f));
    // Hazard chevrons
    for (int i = 0; i < 4; ++i) {
        const float x = gx - 17.0f * s + i * 10.0f * s;
        const Color c = (i % 2 == 0) ? st.accent : st.accent2;
        DrawTriangle({x, gy - 5.0f * s}, {x + 9.0f * s, gy - 5.0f * s}, {x + 14.0f * s, gy - 21.0f * s}, Alpha(c, alpha * 0.88f));
        DrawTriangle({x, gy - 5.0f * s}, {x + 14.0f * s, gy - 21.0f * s}, {x + 5.0f * s, gy - 21.0f * s}, Alpha(ScaleColor(c, 0.8f), alpha * 0.88f));
    }
    // Center core
    DrawRectangleLinesEx({gx - 16.0f * s, gy - 33.0f * s, 32.0f * s, 8.0f * s}, 2.0f * s, Alpha(st.dark, alpha));
    DrawRectangleRec({gx - 10.0f * s, gy - 30.5f * s, (20.0f * s) * (0.35f + 0.65f * pulse), 3.0f * s}, Alpha(st.accent, alpha));
    // Ground base feet
    DrawRectangleRec({gx - 31.0f * s, gy - 4.0f * s, 62.0f * s, 6.0f * s}, Alpha(st.dark, alpha));
    DrawLineEx({gx - 30.0f * s, gy - 3.5f * s}, {gx + 30.0f * s, gy - 3.5f * s}, 1.5f * s, Alpha(st.accent, alpha * 0.7f));
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, {gx, gy - 29.0f * s}, 66.0f * s, 34.0f * s, Alpha(st.glow, 0.32f * alpha));
    EndBlendMode();
}

void DrawLaserGate(const AssetManager& assets, const Obstacle& o, const ObsStyle& st, float s, float time, float alpha) {
    const float gx = o.x;
    const float gy = LANE_GROUND[o.lane];
    const float postW = 9.0f * s;
    const float postH = 150.0f * s;
    const float beamBottom = gy - 44.0f * s;
    const float beamTop = gy - 148.0f * s;
    DrawShadow(o, s, 76.0f * s, alpha);
    // Left and right pylons
    for (int side = -1; side <= 1; side += 2) {
        const float px = gx + side * 31.0f * s;
        DrawRectangleRec({px - postW * 0.5f, gy - postH, postW, postH}, Alpha(st.dark, alpha));
        DrawRectangleRec({px - postW * 0.5f + 2.0f * s, gy - postH + 4.0f * s, postW * 0.42f, postH - 8.0f * s}, Alpha(st.bodyHi, alpha));
        DrawRectangleRec({px - postW * 0.5f - 2.0f * s, gy - 8.0f * s, postW + 4.0f * s, 8.0f * s}, Alpha(st.body, alpha));
        DrawRectangleRec({px - postW * 0.5f - 3.0f * s, gy - postH - 2.0f * s, postW + 6.0f * s, 10.0f * s}, Alpha(st.body, alpha));
        DrawLineEx({px - postW * 0.5f - 2.0f * s, gy - postH + 2.0f * s}, {px + postW * 0.5f + 2.0f * s, gy - postH + 2.0f * s}, 2.0f * s, Alpha(st.light, alpha));
        for (int k = 0; k < 3; ++k) {
            const float yy = gy - postH + (24.0f + k * 42.0f) * s;
            DrawRectangleRec({px - 1.6f * s, yy, 3.2f * s, 11.0f * s}, Alpha(k % 2 == 0 ? st.accent : st.accent2, alpha * 0.9f));
        }
        DrawCircleV({px, gy - postH + 2.5f * s}, 3.4f * s, Alpha(st.accent, alpha));
    }
    // Energy curtain (animated scan lines)
    const float left = gx - 26.5f * s, width = 53.0f * s;
    DrawRectangleGradientV(static_cast<int>(left), static_cast<int>(beamTop), static_cast<int>(width),
                           static_cast<int>(beamBottom - beamTop), Alpha(st.accent2, 0.10f * alpha), Alpha(st.accent, 0.28f * alpha));
    const int lines = 7;
    for (int i = 0; i < lines; ++i) {
        const float t = std::fmod(time * 0.55f + i / static_cast<float>(lines) + o.phase, 1.0f);
        const float yy = beamBottom - t * (beamBottom - beamTop);
        const float flicker = 0.45f + 0.4f * std::sin(time * 22.0f + i * 1.7f + o.phase);
        const Color c = (i % 2 == 0) ? st.accent : st.accent2;
        DrawRectangleRec({left, yy, width, 2.0f * s}, Alpha(c, alpha * (0.5f + 0.35f * flicker)));
    }
    // Dense emitter bar and lower beam edge
    DrawRectangleRec({gx - 28.0f * s, beamTop - 5.0f * s, 56.0f * s, 7.0f * s}, Alpha(st.dark, alpha));
    DrawLineEx({gx - 26.0f * s, beamTop}, {gx + 26.0f * s, beamTop}, 3.0f * s, Alpha(st.light, alpha));
    DrawLineEx({gx - 26.0f * s, beamBottom}, {gx + 26.0f * s, beamBottom}, 3.5f * s, Alpha(LerpColor(st.accent, st.light, 0.45f), alpha));
    // Small caution ticks under the beam gap to communicate "slide"
    for (int i = 0; i < 3; ++i) {
        const float xx = gx - 13.0f * s + i * 13.0f * s;
        DrawTriangle({xx - 4.0f * s, gy - 5.0f * s}, {xx + 4.0f * s, gy - 5.0f * s}, {xx, gy - 13.0f * s}, Alpha(st.accent, alpha * 0.32f));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, {gx, (beamTop + beamBottom) * 0.5f}, 112.0f * s, 132.0f * s, Alpha(st.glow, 0.26f * alpha));
    GlowSprite(assets, {gx, beamBottom}, 92.0f * s, 26.0f * s, Alpha(st.accent, 0.45f * alpha));
    EndBlendMode();
}

void DrawHoverSentry(const AssetManager& assets, const Obstacle& o, const ObsStyle& st, float s, float time, float alpha) {
    const float gx = o.x;
    const float gy = LANE_GROUND[o.lane];
    const float bob = std::sin(time * 4.2f + o.phase) * 2.5f * s;
    const float cy = gy - 67.0f * s + bob; // matches hitbox center (44 + 23)
    const float w = 30.0f * s, h = 19.0f * s;
    const float pulse = 0.5f + 0.5f * std::sin(time * 8.0f + o.phase);
    // Shadow moves with hover
    DrawEllipse(static_cast<int>(gx), static_cast<int>(gy + 4.0f * s), (20.0f + 2.0f * std::sin(time * 4.0f + o.phase)) * s, 5.5f * s,
                {2, 3, 12, static_cast<unsigned char>(105 * alpha)});
    // Antenna
    DrawLineEx({gx - 7.0f * s, cy - h}, {gx - 11.0f * s, cy - h - 13.0f * s}, 2.0f * s, Alpha(st.body, alpha));
    DrawCircleV({gx - 11.0f * s, cy - h - 14.0f * s}, 3.2f * s, Alpha(st.accent2, alpha * (0.6f + 0.4f * pulse)));
    // Thruster glow cones
    DrawTriangle({gx - 15.0f * s, cy + h * 0.6f}, {gx + 15.0f * s, cy + h * 0.6f}, {gx, cy + h + 21.0f * s}, Alpha(st.accent, alpha * 0.16f));
    // Side prongs
    DrawTriangle({gx - w, cy - 4.0f * s}, {gx - w - 14.0f * s, cy + 8.0f * s}, {gx - w + 4.0f * s, cy + 8.0f * s}, Alpha(st.body, alpha));
    DrawTriangle({gx + w, cy - 4.0f * s}, {gx + w + 14.0f * s, cy + 8.0f * s}, {gx + w - 4.0f * s, cy + 8.0f * s}, Alpha(st.body, alpha));
    DrawLineEx({gx - w - 12.0f * s, cy + 7.0f * s}, {gx - w + 2.0f * s, cy + 7.0f * s}, 2.0f * s, Alpha(st.accent, alpha));
    DrawLineEx({gx + w + 12.0f * s, cy + 7.0f * s}, {gx + w - 2.0f * s, cy + 7.0f * s}, 2.0f * s, Alpha(st.accent, alpha));
    // Hull: hexagonal pod
    const Vector2 hull[6] = {
        {gx - w * 0.78f, cy - h * 0.55f}, {gx - w * 0.30f, cy - h}, {gx + w * 0.30f, cy - h},
        {gx + w * 0.78f, cy - h * 0.55f}, {gx + w * 0.62f, cy + h * 0.72f}, {gx - w * 0.62f, cy + h * 0.72f}};
    DrawTriangle(hull[0], hull[1], hull[5], Alpha(st.dark, alpha));
    DrawTriangle(hull[1], hull[2], hull[4], Alpha(st.bodyHi, alpha));
    DrawTriangle(hull[1], hull[4], hull[5], Alpha(st.body, alpha));
    DrawTriangle(hull[2], hull[3], hull[4], Alpha(st.body, alpha));
    DrawLineEx(hull[1], hull[2], 2.4f * s, Alpha(st.light, alpha));
    DrawLineEx(hull[3], hull[4], 2.2f * s, Alpha(st.accent, alpha * 0.85f));
    DrawLineEx(hull[0], hull[1], 2.0f * s, Alpha(st.bodyHi, alpha));
    // Eye lens
    DrawCircleV({gx + 1.5f * s, cy + 1.0f * s}, 8.2f * s, Alpha(st.dark, alpha));
    DrawCircleV({gx + 1.5f * s, cy + 1.0f * s}, 5.6f * s, Alpha(LerpColor(st.accent, st.accent2, pulse), alpha));
    DrawCircleV({gx + 3.0f * s, cy}, 2.2f * s, Alpha(st.light, alpha));
    DrawLineEx({gx - 10.0f * s, cy + 12.0f * s}, {gx + 10.0f * s, cy + 12.0f * s}, 2.0f * s, Alpha(st.accent2, alpha * 0.8f));
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, {gx + 1.5f * s, cy + 1.0f * s}, 64.0f * s, 56.0f * s, Alpha(st.glow, 0.5f * alpha));
    GlowSprite(assets, {gx, cy + h * 0.9f}, 44.0f * s, 34.0f * s, Alpha(st.accent2, (0.34f + 0.2f * pulse) * alpha));
    EndBlendMode();
}

void DrawMonolith(const AssetManager& assets, const Obstacle& o, const ObsStyle& st, float s, float time, float alpha) {
    const float gx = o.x;
    const float gy = LANE_GROUND[o.lane];
    const float half = 26.0f * s;
    const float topY = gy - 154.0f * s;
    const float pulse = 0.5f + 0.5f * std::sin(time * 3.2f + o.phase);
    DrawShadow(o, s, 72.0f * s, alpha);
    // Base plinth
    DrawRectangleRec({gx - 32.0f * s, gy - 12.0f * s, 64.0f * s, 12.0f * s}, Alpha(st.dark, alpha));
    DrawRectangleRec({gx - 30.0f * s, gy - 10.0f * s, 60.0f * s, 3.0f * s}, Alpha(st.body, alpha));
    // Main obelisk silhouette (tapered top)
    const Vector2 pts[5] = {{gx - half, gy - 10.0f * s}, {gx - half * 0.82f, topY + 22.0f * s},
                            {gx - half * 0.35f, topY}, {gx + half * 0.35f, topY},
                            {gx + half * 0.82f, topY + 22.0f * s}};
    // Left face (darker), right face (lighter), leaving a central energy seam
    DrawTriangle(pts[0], pts[1], {gx - 2.0f * s, gy - 10.0f * s}, Alpha(st.body, alpha));
    DrawTriangle(pts[1], pts[2], {gx - 2.0f * s, topY + 6.0f * s}, Alpha(st.bodyHi, alpha));
    DrawTriangle(pts[1], {gx - 2.0f * s, topY + 6.0f * s}, {gx - 2.0f * s, gy - 10.0f * s}, Alpha(st.body, alpha));
    DrawTriangle({gx + 2.0f * s, gy - 10.0f * s}, {gx + half * 0.82f, topY + 22.0f * s}, {gx + half, gy - 10.0f * s}, Alpha(st.body, alpha));
    DrawTriangle({gx + 2.0f * s, topY + 6.0f * s}, pts[4], {gx + half * 0.82f, topY + 22.0f * s}, Alpha(st.bodyHi, alpha));
    DrawTriangle({gx + 2.0f * s, topY + 6.0f * s}, {gx + half * 0.82f, topY + 22.0f * s}, {gx + 2.0f * s, gy - 10.0f * s}, Alpha(ScaleColor(st.body, 0.82f), alpha));
    DrawTriangle({gx - 2.0f * s, topY + 6.0f * s}, {gx + 2.0f * s, topY + 6.0f * s}, pts[3], Alpha(st.light, alpha));
    // Seam and inner core
    DrawLineEx({gx, topY + 10.0f * s}, {gx, gy - 12.0f * s}, 3.6f * s, Alpha(st.dark, alpha));
    DrawLineEx({gx, topY + 14.0f * s}, {gx, gy - 14.0f * s}, 1.6f * s, Alpha(st.accent, alpha * (0.65f + 0.35f * pulse)));
    DrawLineEx(pts[0], {gx - 2.0f * s, gy - 10.0f * s}, 2.2f * s, Alpha(st.accent2, alpha * 0.72f));
    // Eye / core diamond
    const float ey = topY + 62.0f * s;
    DrawTriangle({gx, ey - 14.0f * s}, {gx - 12.0f * s, ey}, {gx, ey + 14.0f * s}, Alpha(st.dark, alpha));
    DrawTriangle({gx, ey - 14.0f * s}, {gx, ey + 14.0f * s}, {gx + 12.0f * s, ey}, Alpha(st.dark, alpha));
    DrawTriangle({gx, ey - 8.0f * s}, {gx - 6.5f * s, ey}, {gx, ey + 8.0f * s}, Alpha(st.accent, alpha));
    DrawTriangle({gx, ey - 8.0f * s}, {gx, ey + 8.0f * s}, {gx + 6.5f * s, ey}, Alpha(st.accent2, alpha));
    DrawCircleV({gx, ey}, 2.6f * s, Alpha(st.light, alpha));
    // Rune notches
    for (int i = 0; i < 3; ++i) {
        const float yy = gy - (34.0f + i * 24.0f) * s;
        DrawLineEx({gx - 14.0f * s, yy}, {gx - 7.0f * s, yy + 5.0f * s}, 2.0f * s, Alpha(st.accent2, alpha * 0.6f));
        DrawLineEx({gx + 14.0f * s, yy}, {gx + 7.0f * s, yy + 5.0f * s}, 2.0f * s, Alpha(st.accent2, alpha * 0.6f));
    }
    // Broken / void edges
    DrawTriangle({gx - half, gy - 10.0f * s}, {gx - half - 8.0f * s, gy - 22.0f * s}, {gx - half + 4.0f * s, gy - 20.0f * s}, Alpha(st.dark, alpha));
    DrawTriangle({gx + half, gy - 10.0f * s}, {gx + half + 8.0f * s, gy - 26.0f * s}, {gx + half - 4.0f * s, gy - 20.0f * s}, Alpha(st.dark, alpha));
    // Hovering alert glyph above the spire
    const float beacon = topY - 12.0f * s;
    DrawCircleV({gx, beacon}, 4.0f * s, Alpha(st.accent, alpha * (0.5f + 0.5f * pulse)));
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, {gx, beacon}, 44.0f * s, 44.0f * s, Alpha(st.glow, 0.5f * alpha));
    GlowSprite(assets, {gx, ey}, 92.0f * s, 106.0f * s, Alpha(st.glow, 0.34f * alpha));
    GlowSprite(assets, {gx, gy - 30.0f * s}, 85.0f * s, 48.0f * s, Alpha(st.accent2, 0.2f * alpha));
    EndBlendMode();
}

} // namespace

void DrawObstacle(const AssetManager& assets, const Obstacle& o, const EnvDef& env, float shiftBlend, float time, float alpha) {
    if (alpha <= 0.01f) return;
    const int lane = ClampT(o.lane, 0, LANE_COUNT - 1);
    const float s = LANE_SCALE[lane];
    const ObsStyle st = MakeStyle(env, shiftBlend);
    Obstacle copy = o;
    copy.lane = lane;
    switch (o.type) {
        case ObstacleType::LowBarrier: DrawLowBarrier(assets, copy, st, s, time, alpha); break;
        case ObstacleType::LaserGate: DrawLaserGate(assets, copy, st, s, time, alpha); break;
        case ObstacleType::HoverSentry: DrawHoverSentry(assets, copy, st, s, time, alpha); break;
        case ObstacleType::Monolith: DrawMonolith(assets, copy, st, s, time, alpha); break;
    }
}

} // namespace rr
