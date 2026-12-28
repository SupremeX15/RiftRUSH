#include "CharacterArt.h"
#include "Utils.h"
#include <cmath>

namespace rr {
namespace {

struct RunnerPalette {
    Color primary;
    Color secondary;
    Color accent;
    Color trail;
    Color dark;
    Color light;
};

Color Alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(ClampT(c.a * Clamp01(a), 0.0f, 255.0f));
    return c;
}

RunnerPalette MakePalette(const CharacterDef& def, float dimBlend) {
    RunnerPalette p;
    const float d = Clamp01(dimBlend);
    const Color shadowTint = {255, 84, 138, 255};
    const Color shadowBody = {18, 8, 34, 255};
    p.primary = LerpColor(def.primary, LerpColor(def.primary, shadowTint, 0.58f), d);
    p.secondary = LerpColor(def.secondary, LerpColor(def.secondary, shadowBody, 0.70f), d);
    p.accent = LerpColor(def.accent, LerpColor(def.accent, {255, 160, 120, 255}, 0.45f), d);
    p.trail = LerpColor(def.trail, LerpColor(def.trail, shadowTint, 0.65f), d);
    p.dark = {7, 9, 24, 255};
    p.light = LerpColor({245, 252, 255, 255}, {255, 214, 225, 255}, d);
    return p;
}

void Glow(const AssetManager& assets, Vector2 pos, float size, Color color, float alpha) {
    if (size <= 0.5f || alpha <= 0.01f) return;
    const Texture2D& tex = assets.Glow();
    if (tex.id == 0) return;
    Rectangle src{0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)};
    Rectangle dst{pos.x - size * 0.5f, pos.y - size * 0.5f, size, size};
    DrawTexturePro(tex, src, dst, {size * 0.5f, size * 0.5f}, 0.0f, Alpha(color, alpha));
}

void Cap(Vector2 a, Vector2 b, float r, Color col) {
    DrawLineEx(a, b, r * 2.0f, col);
    DrawCircleV(a, r, col);
    DrawCircleV(b, r, col);
}

struct Joints {
    Vector2 hip, shoulder, neck, head, core;
};

struct PoseData {
    float frontThigh, frontBend, backThigh, backBend;
    float frontArm, frontElbow, backArm, backElbow;
    float lean;
};

PoseData MakePose(RunnerPose pose, float phase) {
    PoseData d{};
    if (pose == RunnerPose::Run) {
        const float s = std::sin(phase);
        d.frontThigh = 0.86f * s;
        d.frontBend = 0.95f * std::max(0.0f, -s);
        d.backThigh = -0.86f * s;
        d.backBend = 0.95f * std::max(0.0f, s);
        d.frontArm = -0.95f * s;                 // arms counter-swing the same-side leg
        d.frontElbow = 1.12f + 0.25f * std::max(0.0f, -s);
        d.backArm = 0.95f * s;
        d.backElbow = 1.12f + 0.25f * std::max(0.0f, s);
        d.lean = 0.10f + 0.03f * std::sin(phase * 2.0f);
    } else if (pose == RunnerPose::Jump) {
        d.frontThigh = 1.05f; d.frontBend = 1.25f;
        d.backThigh = -0.55f; d.backBend = 0.75f;
        d.frontArm = 1.10f; d.frontElbow = 0.65f;
        d.backArm = 1.75f; d.backElbow = 0.35f;
        d.lean = 0.14f;
    } else { // Fall
        d.frontThigh = 0.32f; d.frontBend = 0.22f;
        d.backThigh = -0.42f; d.backBend = 0.38f;
        d.frontArm = 1.85f; d.frontElbow = 0.25f;
        d.backArm = -1.70f; d.backElbow = 0.30f;
        d.lean = -0.06f;
    }
    return d;
}

Vector2 LegPoint(Vector2 hip, float thigh, float bend, int segment) {
    const Vector2 knee{hip.x + std::sin(thigh) * 15.0f, hip.y - std::cos(thigh) * 15.0f};
    if (segment == 0) return knee;
    const float shin = thigh - bend;
    Vector2 foot{knee.x + std::sin(shin) * 17.0f, knee.y - std::cos(shin) * 17.0f};
    foot.y = std::max(foot.y, 0.0f);
    return foot;
}

Vector2 ArmPoint(Vector2 shoulder, float upper, float elbowBend, int segment) {
    const Vector2 elbow{shoulder.x + std::sin(upper) * 11.0f, shoulder.y - std::cos(upper) * 11.0f};
    if (segment == 0) return elbow;
    const float lower = upper + elbowBend;
    return {elbow.x + std::sin(lower) * 10.5f, elbow.y - std::cos(lower) * 10.5f};
}

void DrawScarf(const AssetManager&, Vector2 neck, float s, float phase, const RunnerPalette& pal, int style, float alpha, bool isSlide) {
    // A ribbon of overlapping tapered triangles. Wraith gets a long cloak ribbon.
    const int segs = style == 2 ? 6 : 4;
    const float len = (style == 2 ? 15.0f : 11.5f) * s;
    Vector2 prev = neck;
    for (int i = 1; i <= segs; ++i) {
        const float t = static_cast<float>(i) / segs;
        float dx = -len * (isSlide ? 1.15f : 1.0f);
        float dy = (isSlide ? 1.5f : 4.5f) * s + std::sin(phase * 1.4f - i * 1.05f) * (5.0f - 2.5f * t) * s;
        if (isSlide) dy = std::sin(phase * 1.4f - i * 1.05f) * 4.0f * s - 2.0f * s;
        Vector2 next{prev.x + dx, prev.y + dy};
        const float w0 = (style == 2 ? 6.0f : 4.6f) * s * (1.0f - 0.55f * t);
        const float w1 = w0 * 0.72f;
        Color c = LerpColor(pal.accent, pal.trail, t < 0.5f ? t * 2.0f : 1.0f);
        c = Alpha(c, alpha * (1.0f - 0.25f * t));
        DrawTriangle({prev.x, prev.y - w0}, {prev.x, prev.y + w0}, {next.x, next.y + w1}, c);
        DrawTriangle({prev.x, prev.y - w0}, {next.x, next.y + w1}, {next.x, next.y - w1}, c);
        prev = next;
    }
}

void DrawLimb(const AssetManager&, Vector2 a, Vector2 mid, Vector2 end, float r, Color baseCol, Color accentCol, float, float alpha) {
    Cap(a, mid, r, Alpha(baseCol, alpha));
    Cap(mid, end, r * 0.86f, Alpha(baseCol, alpha));
    DrawCircleV(mid, r * 0.72f, Alpha(accentCol, alpha * 0.85f));
    // Foot / glove cuff
    DrawCircleV(end, r * 0.98f, Alpha(accentCol, alpha));
}

void DrawHead(const AssetManager&, Vector2 head, float s, const RunnerPalette& pal, int style, float alpha, bool slide) {
    const Color dark = Alpha(pal.dark, alpha);
    if (style == 2) {
        // Wraith: pointed hood with glowing eyes.
        const Color hood = Alpha(pal.primary, alpha);
        DrawTriangle({head.x - 11 * s, head.y + 8 * s}, {head.x - 3 * s, head.y + 17 * s}, {head.x + 10 * s, head.y + 9 * s}, Alpha(ScaleColor(pal.primary, 0.62f), alpha));
        DrawTriangle({head.x - 11 * s, head.y + 8 * s}, {head.x + 10 * s, head.y + 9 * s}, {head.x + 9 * s, head.y - 4 * s}, hood);
        DrawCircleV({head.x - 2 * s, head.y + 2 * s}, 9.5f * s, hood);
        // Hood tip trailing back
        DrawTriangle({head.x - 9 * s, head.y + 6 * s}, {head.x - 4 * s, head.y + 13 * s}, {head.x - 19 * s, head.y + 10 * s}, Alpha(ScaleColor(pal.primary, 0.7f), alpha));
        DrawCircleV({head.x + 4 * s, head.y + 1.5f * s}, 6.0f * s, dark);
        const Color eye = Alpha(pal.accent, alpha);
        DrawLineEx({head.x + 3 * s, head.y + 0.5f * s}, {head.x + 7 * s, head.y + 0.5f * s}, 2.4f * s, eye);
        DrawLineEx({head.x + 8 * s, head.y + 1.0f * s}, {head.x + 10.5f * s, head.y + 1.0f * s}, 1.8f * s, eye);
        // phase gem on hood
        DrawCircleV({head.x - 3 * s, head.y - 5 * s}, 2.2f * s, Alpha(pal.accent, alpha));
        // Horn-like hood peak
        DrawTriangle({head.x - 5 * s, head.y + 9 * s}, {head.x + 2 * s, head.y + 12 * s}, {head.x - 9 * s, head.y + 22 * s}, Alpha(pal.accent, alpha * 0.9f));
        return;
    }
    const Color helmet = Alpha(style == 3 ? pal.secondary : pal.primary, alpha);
    const Color trim = Alpha(pal.accent, alpha);
    const Color visor = Alpha(pal.accent, alpha);
    // Helmet shell
    DrawCircleV({head.x, head.y}, 9.6f * s, dark);
    DrawCircleV({head.x - 0.4f * s, head.y - 0.4f * s}, 8.8f * s, helmet);
    // Jaw / mask
    DrawTriangle({head.x - 7.5f * s, head.y + 1.0f * s}, {head.x + 8.5f * s, head.y + 3.5f * s}, {head.x + 2.5f * s, head.y + 10.0f * s}, Alpha(pal.secondary, alpha));
    // Visor
    const Vector2 v0{head.x + 0.5f * s, head.y - 1.2f * s};
    const Vector2 v1{head.x + 9.6f * s, head.y + 0.9f * s};
    DrawLineEx(v0, v1, 4.6f * s, dark);
    DrawLineEx(v0, v1, 2.8f * s, visor);
    DrawLineEx({v0.x + 2.0f * s, v0.y - 0.4f * s}, {v0.x + 6.0f * s, v0.y + 0.6f * s}, 1.0f * s, Alpha(pal.light, alpha));
    // Style-specific crown
    if (style == 0) {
        DrawTriangle({head.x - 4.5f * s, head.y - 8.2f * s}, {head.x + 3.5f * s, head.y - 8.3f * s}, {head.x - 6.5f * s, head.y - 17.0f * s}, trim);
        DrawLineEx({head.x - 4 * s, head.y - 9 * s}, {head.x + 2 * s, head.y - 9 * s}, 2.0f * s, Alpha(pal.secondary, alpha));
    } else if (style == 1) {
        // Lightning crown spikes
        DrawTriangle({head.x - 8.0f * s, head.y - 5.8f * s}, {head.x - 1.0f * s, head.y - 8.2f * s}, {head.x - 10.5f * s, head.y - 16.5f * s}, trim);
        DrawTriangle({head.x - 2.5f * s, head.y - 8.6f * s}, {head.x + 4.5f * s, head.y - 8.0f * s}, {head.x - 1.0f * s, head.y - 20.0f * s}, trim);
        DrawTriangle({head.x + 3.5f * s, head.y - 8.0f * s}, {head.x + 8.2f * s, head.y - 5.0f * s}, {head.x + 8.0f * s, head.y - 16.5f * s}, trim);
        DrawCircleV({head.x - 8.0f * s, head.y + 2.0f * s}, 2.2f * s, trim);
    } else {
        // Ember horns + heavy brow
        DrawTriangle({head.x - 4.0f * s, head.y - 8.0f * s}, {head.x + 2.5f * s, head.y - 8.5f * s}, {head.x - 9.0f * s, head.y - 20.0f * s}, trim);
        DrawTriangle({head.x + 3.0f * s, head.y - 8.2f * s}, {head.x + 8.5f * s, head.y - 5.5f * s}, {head.x + 12.0f * s, head.y - 17.0f * s}, trim);
        DrawLineEx({head.x - 6.5f * s, head.y - 3.5f * s}, {head.x + 6.0f * s, head.y - 2.0f * s}, 3.0f * s, Alpha(pal.primary, alpha));
        DrawCircleV({head.x - 4.5f * s, head.y - 1.5f * s}, 1.6f * s, Alpha(pal.accent, alpha));
    }
    (void)slide;
}

void DrawRunnerBody(const AssetManager& assets, const CharacterDef& def, Vector2 feet, float s, float phase, RunnerPose pose,
                    const RunnerPalette& pal, float alpha) {
    const float lean = pose == RunnerPose::Slide ? 0.0f : MakePose(pose, phase).lean;
    const bool bulky = def.style == 3;

    if (pose == RunnerPose::Slide) {
        // --- Slide: horizontal low-profile pose, everything stays under ~34px local height ---
        const Vector2 hip{feet.x - 2.0f * s, feet.y - 14.0f * s};
        const Vector2 shoulder{feet.x + 20.0f * s, feet.y - 24.0f * s};
        const Vector2 neck{shoulder.x + 3.0f * s, shoulder.y - 4.0f * s};
        const Vector2 head{feet.x + 32.0f * s, feet.y - 29.0f * s};
        DrawScarf(assets, {neck.x - 2 * s, neck.y}, s, phase, pal, def.style, alpha, true);
        // Trailing leg (back)
        {
            const Vector2 knee{hip.x - 14 * s, hip.y + 3 * s};
            const Vector2 foot{hip.x - 27 * s, hip.y + 8 * s};
            DrawLimb(assets, hip, knee, foot, 3.6f * s, ScaleColor(pal.secondary, 0.8f), pal.accent, s, alpha * 0.92f);
        }
        // Torso
        Cap(hip, shoulder, 8.0f * s, Alpha(pal.dark, alpha));
        Cap(hip, shoulder, 6.7f * s, Alpha(pal.primary, alpha));
        Cap({hip.x + 3 * s, hip.y - 1 * s}, {shoulder.x - 2 * s, shoulder.y + 1 * s}, 3.6f * s, Alpha(pal.secondary, alpha));
        if (bulky) DrawCircleV({shoulder.x - 1 * s, shoulder.y - 4 * s}, 7.5f * s, Alpha(pal.secondary, alpha));
        // Front leg
        {
            const Vector2 knee{hip.x - 9 * s, hip.y - 5 * s};
            const Vector2 foot{hip.x - 23 * s, hip.y + 0.5f * s};
            DrawLimb(assets, hip, knee, foot, 4.0f * s, pal.secondary, pal.accent, s, alpha);
        }
        // Arms: one reaches forward, one braces
        {
            const Vector2 elbow{shoulder.x + 10 * s, shoulder.y + 9 * s};
            const Vector2 hand{shoulder.x + 22 * s, shoulder.y + 10 * s};
            Cap(shoulder, elbow, 3.4f * s, Alpha(pal.secondary, alpha));
            Cap(elbow, hand, 3.0f * s, Alpha(pal.primary, alpha));
            DrawCircleV(hand, 3.4f * s, Alpha(pal.accent, alpha));
            const Vector2 e2{shoulder.x - 8 * s, shoulder.y + 9 * s};
            const Vector2 h2{shoulder.x - 16 * s, shoulder.y + 2 * s};
            Cap(shoulder, e2, 3.2f * s, Alpha(ScaleColor(pal.secondary, 0.8f), alpha));
            Cap(e2, h2, 2.8f * s, Alpha(ScaleColor(pal.primary, 0.8f), alpha));
        }
        DrawHead(assets, head, s, pal, def.style, alpha, true);
        // additive core / visor glow
        BeginBlendMode(BLEND_ADDITIVE);
        Glow(assets, {shoulder.x - 3 * s, shoulder.y}, 30 * s, pal.accent, 0.42f * alpha);
        Glow(assets, {head.x + 6 * s, head.y}, 34 * s, pal.accent, 0.5f * alpha);
        Glow(assets, {hip.x - 24 * s, hip.y + 6 * s}, 26 * s, pal.trail, 0.34f * alpha);
        EndBlendMode();
        return;
    }

    const PoseData poseData = MakePose(pose, phase);
    // Body bob and lean
    const float bob = pose == RunnerPose::Run ? std::abs(std::sin(phase)) * 1.6f * s : 0.0f;
    const Vector2 origin{feet.x, feet.y - bob};
    auto P = [&](float lx, float ly) -> Vector2 { return {origin.x + lx * s, origin.y - ly * s}; };

    const float torsoR = bulky ? 9.6f : (def.style == 2 ? 7.4f : 8.2f);
    const Vector2 hip = P(std::sin(lean) * 0.0f, 32.0f);
    const Vector2 shoulder = P(std::sin(lean) * 22.0f, 32.0f + std::cos(lean) * 23.0f);
    const Vector2 neck{shoulder.x + 2.2f * s, shoulder.y - 4.0f * s};
    const Vector2 head{shoulder.x + 5.2f * s, shoulder.y - 10.0f * s};

    // Cloak for Wraith
    if (def.style == 2) {
        const float w = std::sin(phase * 1.2f) * 4.0f * s;
        Color cl = Alpha(ScaleColor(pal.primary, 0.55f), alpha * 0.9f);
        DrawTriangle({shoulder.x - 2 * s, shoulder.y + 4 * s}, {shoulder.x - 5 * s, shoulder.y - 6 * s}, {hip.x - 26 * s, hip.y + 14 * s + w}, cl);
        DrawTriangle({shoulder.x - 2 * s, shoulder.y + 4 * s}, {hip.x - 26 * s, hip.y + 14 * s + w}, {hip.x - 12 * s, hip.y + 30 * s + w}, cl);
        DrawTriangle({shoulder.x - 2 * s, shoulder.y + 4 * s}, {hip.x - 12 * s, hip.y + 30 * s + w}, {hip.x + 2 * s, hip.y + 4 * s}, cl);
    }
    DrawScarf(assets, {neck.x - 1.0f * s, neck.y + 1.0f * s}, s, phase, pal, def.style, alpha, false);

    // ---------------- back limbs ----------------
    {
        const Vector2 shB{shoulder.x - 3.5f * s, shoulder.y + 1.0f * s};
        const Vector2 elbow = ArmPoint(shB, poseData.backArm, poseData.backElbow, 0);
        const Vector2 hand = ArmPoint(shB, poseData.backArm, poseData.backElbow, 1);
        Cap(shB, elbow, 3.2f * s, Alpha(ScaleColor(pal.secondary, 0.72f), alpha));
        Cap(elbow, hand, 2.8f * s, Alpha(ScaleColor(pal.secondary, 0.72f), alpha));
        DrawCircleV(hand, 3.2f * s, Alpha(ScaleColor(pal.accent, 0.8f), alpha));

        const Vector2 knee = LegPoint(hip, poseData.backThigh, poseData.backBend, 0);
        const Vector2 foot = LegPoint(hip, poseData.backThigh, poseData.backBend, 1);
        const float legR = bulky ? 4.5f : 4.0f;
        Cap(hip, knee, legR * s, Alpha(ScaleColor(pal.secondary, 0.7f), alpha));
        Cap(knee, foot, legR * 0.88f * s, Alpha(ScaleColor(pal.secondary, 0.7f), alpha));
        DrawCircleV({foot.x + 2.0f * s, foot.y + 1.0f * s}, 3.6f * s, Alpha(ScaleColor(pal.accent, 0.8f), alpha));
    }

    // ---------------- torso ----------------
    Cap(hip, shoulder, torsoR * s, Alpha(pal.dark, alpha * 0.96f));
    Cap(hip, shoulder, (torsoR - 1.4f) * s, Alpha(pal.primary, alpha));
    // chest armor plate + waist belt
    const Vector2 chest{shoulder.x - 1.5f * s, shoulder.y + 6.5f * s};
    Cap({hip.x + 1 * s, hip.y - 8 * s}, {chest.x, chest.y}, (bulky ? 5.6f : 4.6f) * s, Alpha(pal.secondary, alpha));
    DrawLineEx(P(-5.0f, 36.0f), P(7.0f, 39.0f), 4.0f * s, Alpha(pal.accent, alpha));
    // chest core
    DrawCircleV({chest.x, chest.y}, 3.4f * s, Alpha(pal.dark, alpha));
    DrawCircleV({chest.x, chest.y}, 2.2f * s, Alpha(pal.light, alpha));
    // backpack
    if (def.style != 2) {
        const Vector2 bp{shoulder.x - 10.5f * s, shoulder.y + 10.0f * s};
        DrawRectanglePro({bp.x, bp.y, 8.0f * s, 13.5f * s}, {0, 0}, static_cast<float>(-0.12f + lean * 2.0f) * RAD2DEG, Alpha(pal.secondary, alpha));
        DrawRectanglePro({bp.x + 2.4f * s, bp.y + 3.0f * s, 2.4f * s, 6.5f * s}, {0, 0}, static_cast<float>(-0.12f + lean * 2.0f) * RAD2DEG, Alpha(pal.accent, alpha));
    }

    // ---------------- front limbs ----------------
    Vector2 frontHand = shoulder;
    Vector2 frontFoot = hip;
    {
        const Vector2 knee = LegPoint(hip, poseData.frontThigh, poseData.frontBend, 0);
        const Vector2 foot = LegPoint(hip, poseData.frontThigh, poseData.frontBend, 1);
        frontFoot = foot;
        const float legR = bulky ? 4.9f : 4.2f;
        Cap(hip, knee, legR * s, Alpha(pal.secondary, alpha));
        Cap(knee, foot, legR * 0.9f * s, Alpha(pal.primary, alpha));
        // knee guard + boot
        DrawCircleV(knee, legR * 0.62f * s, Alpha(pal.accent, alpha * 0.9f));
        Cap(foot, {foot.x + 5.0f * s, foot.y + 1.0f * s}, 3.5f * s, Alpha(pal.dark, alpha));
        DrawCircleV({foot.x + 5.0f * s, foot.y + 1.0f * s}, 2.4f * s, Alpha(pal.accent, alpha));

        const Vector2 shF{shoulder.x + 3.0f * s, shoulder.y + 1.5f * s};
        const Vector2 elbow = ArmPoint(shF, poseData.frontArm, poseData.frontElbow, 0);
        const Vector2 hand = ArmPoint(shF, poseData.frontArm, poseData.frontElbow, 1);
        frontHand = hand;
        // shoulder pad
        DrawCircleV(shF, (bulky ? 7.2f : 5.4f) * s, Alpha(pal.dark, alpha));
        DrawCircleV({shF.x - 0.5f * s, shF.y - 0.6f * s}, (bulky ? 6.2f : 4.6f) * s, Alpha(pal.secondary, alpha));
        DrawCircleV({shF.x - 1.4f * s, shF.y - 1.6f * s}, 1.7f * s, Alpha(pal.accent, alpha));
        Cap(shF, elbow, 3.6f * s, Alpha(pal.primary, alpha));
        Cap(elbow, hand, 3.1f * s, Alpha(pal.primary, alpha));
        DrawCircleV(elbow, 2.5f * s, Alpha(pal.accent, alpha * 0.95f));
        DrawCircleV(hand, 3.8f * s, Alpha(pal.dark, alpha));
        DrawCircleV(hand, 2.9f * s, Alpha(pal.accent, alpha));
    }

    // ---------------- head ----------------
    DrawHead(assets, head, s, pal, def.style, alpha, false);

    // ---------------- emissive layer ----------------
    BeginBlendMode(BLEND_ADDITIVE);
    Glow(assets, {chest.x, chest.y}, 38.0f * s, pal.accent, 0.40f * alpha);
    Glow(assets, {head.x + 6.5f * s, head.y}, 40.0f * s, pal.accent, (def.style == 2 ? 0.32f : 0.48f) * alpha);
    Glow(assets, {frontHand.x, frontHand.y}, 20.0f * s, pal.accent, 0.32f * alpha);
    if (def.style == 2) Glow(assets, {head.x - 3 * s, head.y - 5 * s}, 18.0f * s, pal.accent, 0.45f * alpha);
    if (pose == RunnerPose::Jump || pose == RunnerPose::Fall) {
        Glow(assets, {frontFoot.x, frontFoot.y}, 26.0f * s, pal.trail, 0.38f * alpha);
    }
    EndBlendMode();
}

} // namespace

void DrawRunner(const AssetManager& assets, const CharacterDef& def, Vector2 feet, float scale, float phase,
                RunnerPose pose, float dimBlend, float alpha) {
    if (alpha <= 0.01f) return;
    DrawRunnerBody(assets, def, feet, scale, phase, pose, MakePalette(def, dimBlend), Clamp01(alpha));
}

void DrawRunnerPreview(const AssetManager& assets, int characterIndex, Vector2 feet, float scale, float time,
                       float dimBlend, float alpha) {
    const int idx = ClampT(characterIndex, 0, CHARACTER_COUNT - 1);
    DrawRunner(assets, Characters()[static_cast<size_t>(idx)], feet, scale, time * 9.5f, RunnerPose::Run, dimBlend, alpha);
}

void DrawRunnerEffects(const AssetManager& assets, const CharacterDef& def, Vector2 feet, float scale,
                       float phase, RunnerPose, float dimBlend, const RunnerVisuals& vis, float time) {
    const RunnerPalette pal = MakePalette(def, dimBlend);
    const Vector2 center{feet.x, feet.y - 36.0f * scale};
    const float s = scale;

    BeginBlendMode(BLEND_ADDITIVE);
    if (vis.shieldActive) {
        const float pulse = 1.0f + 0.035f * std::sin(time * 7.0f) + vis.shieldPulse * 0.25f;
        const float size = 128.0f * s * pulse;
        const Color shieldCol = LerpColor(pal.accent, {80, 255, 200, 255}, 0.5f + 0.15f * std::sin(time * 5.0f));
        const Texture2D& ring = assets.Ring();
        if (ring.id != 0) {
            Rectangle src{0, 0, static_cast<float>(ring.width), static_cast<float>(ring.height)};
            Rectangle dst{center.x - size * 0.5f, center.y - size * 0.5f + 2.0f, size, size};
            DrawTexturePro(ring, src, dst, {size * 0.5f, size * 0.5f}, 0, Alpha(shieldCol, 0.72f + 0.2f * vis.shieldPulse));
            const float fill = 78.0f * s * pulse;
            Rectangle dst2{center.x - fill * 0.5f, center.y - fill * 0.5f + 2.0f, fill, fill};
            DrawTexturePro(assets.Glow(), {0, 0, 256, 256}, dst2, {fill * 0.5f, fill * 0.5f}, 0, Alpha(shieldCol, 0.16f));
        }
        DrawCircleLinesV(center, 48.0f * s * pulse, Alpha(shieldCol, 0.28f));
    }
    if (vis.magnetActive) {
        const float base = 62.0f * s + 5.0f * std::sin(time * 8.0f);
        const Color magCol = LerpColor(pal.trail, {70, 240, 255, 255}, 0.55f);
        for (int i = 0; i < 3; ++i) {
            const float start = time * 140.0f + i * 120.0f;
            DrawRing(center, base - 3.0f * s, base, start, start + 62.0f, 14, Alpha(magCol, 0.55f));
            DrawRing(center, base + 4.0f * s, base + 7.0f * s, start + 35.0f, start + 88.0f, 12, Alpha({255, 255, 255, 255}, 0.42f));
            const float a = start * DEG2RAD;
            Glow(assets, {center.x + std::cos(a) * base, center.y + std::sin(a) * base}, 24.0f * s, magCol, 0.8f);
        }
    }
    if (vis.speedActive) {
        for (int i = 0; i < 5; ++i) {
            const float len = 46.0f + i * 22.0f + std::fmod(time * 260.0f + i * 31.0f, 34.0f);
            const float y = feet.y - (16.0f + i * 13.0f) * s + std::sin(time * 14.0f + i) * 3.0f;
            const float x = feet.x - len - 18.0f * s;
            Glow(assets, {x, y}, 40.0f * s, pal.trail, 0.30f);
            DrawRectanglePro({x, y, 30.0f * s, 2.2f * s}, {0, 0}, 0, Alpha(pal.trail, 0.55f));
        }
    }
    if (vis.invulnTimer > 0.0f) {
        const float a = 0.28f + 0.18f * std::sin(time * 26.0f);
        DrawRing(center, 46.0f * s, 48.0f * s, 0, 360, 40, Alpha({120, 255, 210, 255}, a));
    }
    EndBlendMode();
    (void)phase;
}

} // namespace rr
