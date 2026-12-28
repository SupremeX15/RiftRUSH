#include "Pickup.h"
#include "Utils.h"
#include <cmath>

namespace rr {

Vector2 PickupPosition(const Pickup& p) {
    if (p.magnetized) return {p.x, p.y};
    const int lane = ClampT(p.lane, 0, LANE_COUNT - 1);
    const float s = LANE_SCALE[lane];
    const float bob = std::sin(p.phase + (p.height * 0.013f)) * 0.0f; // phase drives visual bob only
    return {p.x, LANE_GROUND[lane] - (p.height + bob) * s};
}

float PickupRadius(const Pickup& p) {
    const float s = p.magnetized ? 0.95f : LANE_SCALE[ClampT(p.lane, 0, LANE_COUNT - 1)];
    switch (p.type) {
        case PickupType::Coin: return 15.0f * s;
        case PickupType::EnergyFragment: return 17.0f * s;
        case PickupType::ShadowPrism: return 19.0f * s;
        case PickupType::PowerUp: return 24.0f * s;
        default: return 15.0f * s;
    }
}

float PickupVisibility(int dimMask, float shiftBlend) {
    const float b = Clamp01(shiftBlend);
    const bool n = (dimMask & DIM_NORMAL) != 0;
    const bool s = (dimMask & DIM_SHADOW) != 0;
    if (n && s) return 1.0f;
    if (n) return 1.0f - b;
    if (s) return b;
    return 0.0f;
}

const char* PowerUpShortLabel(PowerUpType type) {
    switch (type) {
        case PowerUpType::Magnet: return "MAGNET";
        case PowerUpType::Shield: return "SHIELD";
        case PowerUpType::SpeedBoost: return "SPEED BOOST";
        case PowerUpType::EnergyRecharge: return "RECHARGE";
        case PowerUpType::ScoreMultiplier: return "SCORE X2";
        default: return "";
    }
}

namespace {

Color Alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(ClampT(c.a * ClampT(a, 0.0f, 1.0f), 0.0f, 255.0f));
    return c;
}

void GlowSprite(const AssetManager& assets, Vector2 pos, float w, float h, Color c) {
    const Texture2D& t = assets.Glow();
    if (t.id == 0) return;
    DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)},
                   {pos.x - w * 0.5f, pos.y - h * 0.5f, w, h}, {w * 0.5f, h * 0.5f}, 0.0f, c);
}

void RingSprite(const AssetManager& assets, Vector2 pos, float size, Color c, float rotation = 0.0f) {
    const Texture2D& t = assets.Ring();
    if (t.id == 0) return;
    DrawTexturePro(t, {0, 0, static_cast<float>(t.width), static_cast<float>(t.height)},
                   {pos.x - size * 0.5f, pos.y - size * 0.5f, size, size}, {size * 0.5f, size * 0.5f}, rotation, c);
}

void DrawCoin(const AssetManager& assets, Vector2 pos, float s, float spin, float time, float alpha) {
    const float bob = std::sin(time * 3.6f + spin * 3.0f) * 3.0f * s;
    pos.y += bob;
    const float wFactor = 0.22f + 0.78f * std::fabs(std::cos(time * 4.6f + spin));
    const Color gold = {255, 213, 86, 255};
    const Color goldLight = {255, 248, 196, 255};
    const Color dark = {92, 48, 12, 255};
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, pos, 64.0f * s, 64.0f * s, Alpha(gold, 0.44f * alpha));
    EndBlendMode();
    DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 2.0f * s), 15.0f * s * wFactor, 17.0f * s, Alpha(dark, alpha));
    DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y), 12.8f * s * wFactor, 15.0f * s, Alpha(gold, alpha));
    DrawEllipse(static_cast<int>(pos.x - 1.2f * s * wFactor), static_cast<int>(pos.y - 1.0f * s), 8.3f * s * wFactor, 10.4f * s, Alpha(ScaleColor(gold, 0.82f), alpha));
    if (wFactor > 0.45f) {
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y), 5.0f * s * wFactor, 7.0f * s, Alpha(goldLight, alpha));
        DrawEllipse(static_cast<int>(pos.x - 2.2f * s * wFactor), static_cast<int>(pos.y - 3.0f * s), 1.8f * s * wFactor, 3.2f * s, Alpha(WHITE, alpha * 0.9f));
        DrawRectanglePro({pos.x - 1.3f * s * wFactor, pos.y - 4.2f * s, 2.6f * s * wFactor, 8.4f * s}, {0, 0}, 0, Alpha(ScaleColor(dark, 1.2f), alpha * 0.55f));
    }
    // sparkle
    const float tw = 0.5f + 0.5f * std::sin(time * 7.0f + spin * 11.0f);
    if (tw > 0.72f) {
        BeginBlendMode(BLEND_ADDITIVE);
        const float sz = 14.0f * s * (tw - 0.55f) * 2.0f;
        GlowSprite(assets, {pos.x + 10.0f * s, pos.y - 11.0f * s}, sz * 2.0f, sz * 2.0f, Alpha(goldLight, 0.85f * alpha));
        EndBlendMode();
    }
}

void DrawEnergy(const AssetManager& assets, Vector2 pos, float s, float spin, float time, float alpha) {
    pos.y += std::sin(time * 3.4f + spin * 5.0f) * 3.5f * s;
    const Color cyan = {66, 226, 255, 255};
    const Color blue = {66, 122, 255, 255};
    const Color pale = {224, 252, 255, 255};
    const float r = 15.5f * s;
    const float wobble = std::sin(time * 5.0f + spin) * 0.08f;
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, pos, 78.0f * s, 78.0f * s, Alpha(cyan, 0.5f * alpha));
    RingSprite(assets, pos, 52.0f * s * (1.0f + 0.08f * std::sin(time * 5.0f + spin)), Alpha(pale, 0.3f * alpha), time * 60.0f);
    EndBlendMode();
    const Vector2 p0{pos.x, pos.y - r * 1.25f};
    const Vector2 p1{pos.x + r * 0.86f, pos.y};
    const Vector2 p2{pos.x, pos.y + r * 1.25f};
    const Vector2 p3{pos.x - r * 0.86f, pos.y};
    DrawTriangle(p0, p1, p2, Alpha(blue, alpha));
    DrawTriangle(p0, p2, p3, Alpha(cyan, alpha));
    const Vector2 inner[4] = {{pos.x, pos.y - r * 0.64f}, {pos.x + r * 0.42f, pos.y}, {pos.x, pos.y + r * 0.64f}, {pos.x - r * 0.42f, pos.y}};
    DrawTriangle(inner[0], inner[1], inner[2], Alpha(pale, alpha));
    DrawTriangle(inner[0], inner[2], inner[3], Alpha(LerpColor(pale, cyan, 0.4f), alpha));
    DrawLineEx({pos.x + 1.5f * s, pos.y - r * 0.9f}, {pos.x - 1.0f * s, pos.y + r * 0.15f}, 1.6f * s, Alpha(pale, alpha));
    // orbiting fragment
    const float a = time * 3.0f + spin * 2.0f;
    const Vector2 op{pos.x + std::cos(a) * 22.0f * s, pos.y + std::sin(a) * 8.0f * s};
    DrawCircleV(op, 2.6f * s, Alpha(pale, alpha * (0.65f + 0.25f * std::sin(wobble * 20.0f))));
}

void DrawPrism(const AssetManager& assets, Vector2 pos, float s, float spin, float time, float alpha) {
    pos.y += std::sin(time * 3.0f + spin * 4.0f) * 3.5f * s;
    const Color magenta = {255, 86, 205, 255};
    const Color violet = {146, 92, 255, 255};
    const Color pale = {255, 226, 252, 255};
    const float r = 20.0f * s;
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, pos, 110.0f * s, 110.0f * s, Alpha(magenta, 0.5f * alpha));
    RingSprite(assets, pos, 74.0f * s, Alpha(violet, 0.42f * alpha), -time * 55.0f);
    GlowSprite(assets, pos, 42.0f * s, 42.0f * s, Alpha(pale, 0.42f * alpha));
    EndBlendMode();
    // Triangle prism (point up) with a glinting facet
    const Vector2 top{pos.x, pos.y - r * 1.16f};
    const Vector2 bl{pos.x - r * 0.98f, pos.y + r * 0.72f};
    const Vector2 br{pos.x + r * 0.98f, pos.y + r * 0.72f};
    const Vector2 mid{pos.x + r * 0.04f, pos.y + r * 0.16f};
    DrawTriangle(top, br, bl, Alpha({60, 22, 100, 255}, alpha));
    DrawTriangle(top, mid, bl, Alpha(violet, alpha));
    DrawTriangle(top, br, mid, Alpha(magenta, alpha));
    DrawTriangle(bl, mid, br, Alpha(ScaleColor(violet, 0.8f), alpha));
    DrawLineEx(top, bl, 2.2f * s, Alpha(pale, alpha));
    DrawLineEx(top, br, 2.2f * s, Alpha(pale, alpha * 0.7f));
    DrawLineEx(bl, br, 2.0f * s, Alpha(pale, alpha * 0.55f));
    DrawLineEx(top, mid, 1.6f * s, Alpha(pale, alpha * 0.8f));
    // orbiting motes
    for (int i = 0; i < 2; ++i) {
        const float a = time * (2.4f + i * 0.8f) + spin + i * 2.7f;
        const Vector2 op{pos.x + std::cos(a) * 27.0f * s, pos.y + std::sin(a) * 11.0f * s - 2.0f * s};
        DrawCircleV(op, 2.2f * s, Alpha(pale, alpha));
    }
}

void DrawPowerUpOrb(const AssetManager& assets, const Pickup& p, Vector2 pos, float s, float time, float alpha) {
    const PowerUpIconInfo info = PowerUpInfo(p.power);
    const Color c = info.color;
    pos.y += std::sin(time * 3.3f + p.phase) * 3.5f * s;
    const float r = 21.0f * s;
    BeginBlendMode(BLEND_ADDITIVE);
    GlowSprite(assets, pos, 132.0f * s, 132.0f * s, Alpha(c, 0.50f * alpha));
    RingSprite(assets, pos, 86.0f * s, Alpha(c, 0.28f * alpha), time * 40.0f);
    EndBlendMode();
    // Rotating segmented ring
    for (int i = 0; i < 3; ++i) {
        const float start = time * 110.0f + i * 120.0f;
        DrawRing(pos, r + 5.0f * s, r + 8.0f * s, start, start + 78.0f, 14, Alpha(c, alpha));
    }
    DrawCircleV(pos, r + 2.0f * s, Alpha({6, 9, 24, 255}, alpha));
    DrawCircleV(pos, r - 1.0f * s, Alpha(LerpColor(c, {10, 16, 40, 255}, 0.72f), alpha));
    DrawCircleLinesV(pos, r - 1.0f * s, Alpha(c, alpha));
    // inner coloured disc rim
    DrawCircleV({pos.x, pos.y - 2.0f * s}, r * 0.66f, Alpha(LerpColor(c, {10, 16, 40, 255}, 0.45f), alpha));
    const Color ink = {8, 12, 30, 255};
    const Color white = {244, 252, 255, 255};
    switch (p.power) {
        case PowerUpType::Magnet: {
            // Horseshoe magnet icon
            DrawRing({pos.x, pos.y + 1.0f * s}, 7.5f * s, 13.0f * s, 0.0f, 180.0f, 18, Alpha(c, alpha));
            DrawRectangleRec({pos.x - 13.0f * s, pos.y + 0.5f * s, 5.5f * s, 11.0f * s}, Alpha(c, alpha));
            DrawRectangleRec({pos.x + 7.5f * s, pos.y + 0.5f * s, 5.5f * s, 11.0f * s}, Alpha(c, alpha));
            DrawRectangleRec({pos.x - 13.0f * s, pos.y + 8.0f * s, 5.5f * s, 3.6f * s}, Alpha(white, alpha));
            DrawRectangleRec({pos.x + 7.5f * s, pos.y + 8.0f * s, 5.5f * s, 3.6f * s}, Alpha(white, alpha));
            break;
        }
        case PowerUpType::Shield: {
            const Vector2 sp[5] = {{pos.x, pos.y - 12.0f * s}, {pos.x + 11.0f * s, pos.y - 8.0f * s}, {pos.x + 9.0f * s, pos.y + 5.0f * s},
                                  {pos.x, pos.y + 13.0f * s}, {pos.x - 9.0f * s, pos.y + 5.0f * s}};
            DrawTriangle(sp[0], sp[1], sp[3], Alpha(c, alpha));
            DrawTriangle(sp[1], sp[2], sp[3], Alpha(c, alpha));
            DrawTriangle(sp[0], sp[3], sp[4], Alpha(white, alpha));
            DrawLineEx({pos.x, pos.y - 8.0f * s}, {pos.x, pos.y + 8.0f * s}, 1.6f * s, Alpha(ink, alpha * 0.65f));
            break;
        }
        case PowerUpType::SpeedBoost: {
            const Vector2 bolt[6] = {{pos.x + 4.0f * s, pos.y - 14.0f * s}, {pos.x - 8.5f * s, pos.y + 1.5f * s}, {pos.x - 1.0f * s, pos.y + 1.5f * s},
                                     {pos.x - 4.5f * s, pos.y + 14.0f * s}, {pos.x + 9.0f * s, pos.y - 2.0f * s}, {pos.x + 1.5f * s, pos.y - 2.0f * s}};
            DrawTriangle(bolt[0], bolt[1], bolt[5], Alpha(white, alpha));
            DrawTriangle(bolt[1], bolt[2], bolt[5], Alpha(c, alpha));
            DrawTriangle(bolt[2], bolt[3], bolt[4], Alpha(c, alpha));
            DrawTriangle(bolt[2], bolt[4], bolt[5], Alpha(white, alpha));
            break;
        }
        case PowerUpType::EnergyRecharge: {
            DrawRing(pos, 5.5f * s, 9.5f * s, 0.0f, 360.0f, 22, Alpha(c, alpha));
            DrawRectangleRec({pos.x - 2.0f * s, pos.y - 7.0f * s, 4.0f * s, 14.0f * s}, Alpha(white, alpha));
            DrawRectangleRec({pos.x - 7.0f * s, pos.y - 2.0f * s, 14.0f * s, 4.0f * s}, Alpha(white, alpha));
            break;
        }
        case PowerUpType::ScoreMultiplier:
        default: {
            const char* txt = "x2";
            const Font& f = assets.Heading();
            const float fs = 27.0f * s;
            const Vector2 m = MeasureTextEx(f, txt, fs, 0.5f);
            DrawTextEx(f, txt, {pos.x - m.x * 0.5f + 1.2f * s, pos.y - m.y * 0.5f - 1.0f * s}, fs, 0.5f, Alpha(ink, alpha));
            DrawTextEx(f, txt, {pos.x - m.x * 0.5f, pos.y - m.y * 0.5f}, fs, 0.5f, Alpha(white, alpha));
            break;
        }
    }
    // Label pill below the orb
    const char* label = PowerUpShortLabel(p.power);
    const Font& body = assets.Body();
    const float ls = 16.0f * s;
    const Vector2 lm = MeasureTextEx(body, label, ls, 0.5f);
    const float pw = lm.x + 14.0f * s, ph = ls + 3.0f * s;
    const float lx = pos.x - pw * 0.5f, ly = pos.y + r + 9.0f * s;
    DrawRectangleRounded({lx, ly, pw, ph}, 0.4f, 6, Alpha({6, 9, 24, 210}, alpha));
    DrawRectangleRoundedLinesEx({lx, ly, pw, ph}, 0.4f, 6, 1.2f * s, Alpha(c, alpha * 0.85f));
    DrawTextEx(body, label, {pos.x - lm.x * 0.5f, ly + 0.5f * s}, ls, 0.5f, Alpha(white, alpha));
}

} // namespace

void DrawPickup(const AssetManager& assets, const Pickup& p, const EnvDef& env, float shiftBlend, float time, float alpha) {
    if (alpha <= 0.01f) return;
    (void)env; (void)shiftBlend;
    Vector2 pos = PickupPosition(p);
    const int lane = ClampT(p.lane, 0, LANE_COUNT - 1);
    const float s = p.magnetized ? 0.95f : LANE_SCALE[lane];
    // soft contact glow on the runway
    if (!p.magnetized) {
        const Color gc = p.type == PickupType::Coin ? Color{255, 212, 90, 255}
                       : p.type == PickupType::EnergyFragment ? Color{62, 230, 255, 255}
                       : p.type == PickupType::ShadowPrism ? Color{255, 86, 205, 255}
                       : PowerUpInfo(p.power).color;
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(LANE_GROUND[lane] + 2.0f), 18.0f * s, 5.0f * s,
                    {gc.r, gc.g, gc.b, static_cast<unsigned char>(56 * alpha)});
    }
    switch (p.type) {
        case PickupType::Coin: DrawCoin(assets, pos, s, p.phase, time, alpha); break;
        case PickupType::EnergyFragment: DrawEnergy(assets, pos, s, p.phase, time, alpha); break;
        case PickupType::ShadowPrism: DrawPrism(assets, pos, s, p.phase, time, alpha); break;
        case PickupType::PowerUp: DrawPowerUpOrb(assets, p, pos, s, time, alpha); break;
    }
}

} // namespace rr
