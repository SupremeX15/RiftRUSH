#include "UIManager.h"
#include "Utils.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rr {

namespace {

Color A(Color c, float a) {
    c.a = static_cast<unsigned char>(ClampT(c.a * Clamp01(a), 0.0f, 255.0f));
    return c;
}

Color Mix(Color a, Color b, float t) { return LerpColor(a, b, Clamp01(t)); }

void DrawGlowTex(const AssetManager& a, Rectangle r, Color color, float alpha) {
    const Texture2D& tex = a.Glow();
    if (tex.id == 0 || alpha <= 0.002f) return;
    BeginBlendMode(BLEND_ADDITIVE);
    DrawTexturePro(tex, {0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)}, r, {0, 0}, 0.0f,
                   A(color, alpha));
    EndBlendMode();
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------
// Pause
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawPause(const SaveData& save, const RunStats& run, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    (void)save;
    drawBackdropDim(0.72f);

    const float in = EaseOutCubic(Clamp01(screenTime_ / 0.22f));
    const float yoff = (1.0f - in) * 18.0f;
    const Rectangle p{380.0f, 128.0f + yoff, 520.0f, 462.0f};
    panel(p, Pal::Cyan, 0.95f, 0.62f);

    textCentered(a.DisplayBold(), "PAUSED", 640.0f, p.y + 24.0f, 44.0f, Pal::White, 4.0f, true);
    textCentered(a.SemiBold(), "RUN SUSPENDED  //  TAKE A BREATH", 640.0f, p.y + 78.0f, 15.0f, Pal::Muted, 1.8f);
    DrawRectangleRec({440.0f, p.y + 106.0f, 400.0f, 1.0f}, Color{120, 150, 220, 55});

    struct Cell { const char* label; std::string val; Color col; };
    const Cell cells[3] = {{"SCORE", FormatInt(run.score), Pal::White},
                           {"DISTANCE", FormatMeters(run.distanceMeters), Pal::Cyan},
                           {"COINS", FormatInt(run.coins), Pal::Gold}};
    for (int i = 0; i < 3; ++i) {
        const float cx = 440.0f + i * 200.0f;
        textCentered(a.SemiBold(), cells[i].label, cx, p.y + 118.0f, 14.0f, Pal::Muted, 1.6f);
        textCentered(a.Heading(), cells[i].val, cx, p.y + 140.0f, 28.0f, cells[i].col, 0.8f);
    }

    if (button(500, {440.0f, p.y + 188.0f, 400.0f, 54.0f}, "RESUME", Pal::Cyan, true, time, true, 28.0f))
        res.action = UiAction::Resume;
    if (button(501, {440.0f, p.y + 254.0f, 400.0f, 48.0f}, "RESTART", Pal::Gold, false, time, true, 22.0f))
        res.action = UiAction::Restart;
    if (button(502, {440.0f, p.y + 312.0f, 400.0f, 48.0f}, "MAIN MENU", Pal::Magenta, false, time, true, 22.0f))
        res.action = UiAction::MainMenu;

    textCentered(a.SemiBold(), "ESC  RESUME     R  RESTART", 640.0f, p.y + 384.0f, 15.0f, Pal::Muted, 1.4f);
    textCentered(a.Body(), "Progress is saved when the run ends.", 640.0f, p.y + 412.0f, 15.0f, A(Pal::Dim, 0.95f), 0.6f);
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// Game over
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawGameOver(const SaveData& save, const GameOverInfo& info, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    const float t = screenTime_;
    drawBackdropDim(0.68f);

    const Color accent = info.newBestScore ? Pal::Gold : (info.enteredHighScores ? Pal::Cyan : Mix(Pal::Cyan, Pal::Red, 0.35f));
    const float in = EaseOutBack(Clamp01(t / 0.36f));
    const float yoff = (1.0f - in) * 26.0f;
    const Rectangle p{240.0f, 76.0f + yoff, 800.0f, 584.0f};
    panel(p, accent, 0.95f, 0.64f);

    textCentered(a.SemiBold(), "SIGNAL LOST  //  RUN COMPLETE", 640.0f, p.y + 20.0f, 16.0f, Pal::Magenta, 2.6f);
    textCentered(a.SemiBold(), "SCORE", 640.0f, p.y + 46.0f, 14.0f, Pal::Muted, 2.4f);

    const float k = EaseOutCubic(Clamp01((t - 0.12f) / 0.85f));
    const int shownScore = static_cast<int>(std::lround(info.stats.score * k));
    DrawGlowTex(a, {340.0f, p.y + 54.0f, 600.0f, 110.0f}, accent, 0.18f);
    textCentered(a.Display(), FormatInt(shownScore), 640.0f, p.y + 62.0f, 68.0f, Pal::White, 2.0f, true);

    if (info.newBestScore) {
        const float pulse = 0.75f + 0.25f * std::sin(time * 6.0f);
        std::string line = "NEW BEST SCORE!";
        if (info.previousBestScore > 0) line += "   PREVIOUS BEST " + FormatInt(info.previousBestScore);
        textCentered(a.SemiBold(), line, 640.0f, p.y + 140.0f, 17.0f, A(Pal::Gold, pulse), 1.6f);
    } else {
        textCentered(a.SemiBold(), "BEST  " + FormatInt(save.bestScore), 640.0f, p.y + 140.0f, 17.0f, Pal::Muted, 1.6f);
    }

    // stats grid 3 x 2
    struct Cell { const char* label; std::string val; Color col; };
    const Cell cells[6] = {
        {"DISTANCE", FormatMeters(info.stats.distanceMeters), Pal::Cyan},
        {"COINS", FormatInt(info.stats.coins), Pal::Gold},
        {"SHADOW PRISMS", FormatInt(info.stats.prisms), Pal::Magenta},
        {"NEAR MISSES", FormatInt(info.stats.nearMisses), Pal::Violet},
        {"BEST COMBO", FormatInt(info.stats.maxCombo), Pal::Orange},
        {"SHIFTS", FormatInt(info.stats.shifts), Pal::Green},
    };
    for (int i = 0; i < 6; ++i) {
        const float cx = 292.0f + (i % 3) * 232.0f;
        const float cy = p.y + 170.0f + (i / 3) * 64.0f;
        const Rectangle cell{cx, cy, 216.0f, 54.0f};
        DrawRectangleRounded(cell, 0.2f, 8, Color{15, 22, 50, 170});
        DrawRectangleRoundedLinesEx(cell, 0.2f, 8, 1.0f, A(cells[i].col, 0.22f));
        textCentered(a.SemiBold(), cells[i].label, cell.x + cell.width * 0.5f, cy + 7.0f, 12.5f, Pal::Muted, 1.4f);
        textCentered(a.Heading(), cells[i].val, cell.x + cell.width * 0.5f, cy + 22.0f, 24.0f, cells[i].col, 0.6f);
    }

    // highlights (achievements, unlocks, notes)
    float hy = p.y + 302.0f;
    const int shown = std::min(static_cast<int>(info.highlights.size()), 3);
    for (int i = 0; i < shown; ++i) {
        const float ha = Clamp01((t - 0.5f - i * 0.15f) / 0.3f);
        if (ha <= 0.01f) continue;
        const Color hc = (i == 0 && info.newBestScore) ? Pal::Gold : Mix(Pal::Cyan, Pal::White, 0.25f);
        DrawGlowTex(a, {380.0f, hy - 6.0f, 520.0f, 34.0f}, hc, 0.16f * ha);
        DrawCircleV({470.0f, hy + 11.0f}, 4.0f, A(hc, ha));
        text(a.SemiBold(), info.highlights[static_cast<size_t>(i)], {486.0f, hy}, 17.5f, A(hc, ha), 1.0f);
        hy += 25.0f;
    }

    if (button(520, {288.0f, p.y + 452.0f, 322.0f, 54.0f}, "RESTART", Pal::Gold, true, time, true, 28.0f))
        res.action = UiAction::Restart;
    if (button(521, {670.0f, p.y + 452.0f, 322.0f, 54.0f}, "MAIN MENU", Pal::Cyan, false, time, true, 22.0f))
        res.action = UiAction::MainMenu;

    textCentered(a.SemiBold(), "ENTER  RESTART     ESC  MAIN MENU", 640.0f, p.y + 526.0f, 14.5f, Pal::Muted, 1.4f);
    textCentered(a.Body(), "Run time " + FormatTime(info.stats.time) + "  //  Coins and unlocks are saved.",
                 640.0f, p.y + 550.0f, 15.0f, A(Pal::Dim, 0.95f), 0.5f);
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// In-game HUD
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawHud(const SaveData& save, const HUDState& hud, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    const float blend = Clamp01(hud.shiftBlend);
    const Color accent = LerpColor(Pal::Cyan, Color{255, 84, 150, 255}, blend);
    const EnvDef& env = Environments()[static_cast<size_t>(ClampT(hud.envIndex, 0, ENV_COUNT - 1))];
    // The destination dimension is committed the instant Reality Shift is pressed, so labels and the
    // transition banner follow it immediately while the colour still eases across with `blend`.
    const bool shadow = hud.dimension == 1;
    const char* dimLabel = shadow ? "SHADOW" : "NORMAL";
    const float kick = Clamp01(hud.shiftKick);

    // scrims for legibility
    DrawRectangleGradientV(0, 0, SCREEN_W, 120, Color{3, 5, 16, 188}, Color{3, 5, 16, 0});
    DrawRectangleGradientV(0, SCREEN_H - 150, SCREEN_W, 150, Color{3, 5, 16, 0}, Color{3, 5, 16, 205});

    // ---------------- score block (top-left) ----------------
    text(a.SemiBold(), "SCORE", {38.0f, 16.0f}, 15.0f, Mix(Pal::Muted, accent, 0.3f), 2.2f);
    const std::string scoreStr = FormatInt(hud.stats.score);
    text(a.Display(), scoreStr, {36.0f, 32.0f}, 46.0f, Pal::White, 1.0f, true);
    const bool isNewBest = hud.stats.score > save.bestScore && hud.stats.score > 0;
    const std::string bestStr = isNewBest ? "NEW BEST!" : ("BEST  " + FormatInt(std::max(save.bestScore, hud.stats.score)));
    text(a.SemiBold(), bestStr, {40.0f, 88.0f}, 16.0f, isNewBest ? Pal::Gold : Pal::Muted, 1.2f);

    const Rectangle dchip{38.0f, 114.0f, 138.0f, 30.0f};
    DrawRectangleRounded(dchip, 0.5f, 8, Color{10, 16, 40, 205});
    DrawRectangleRoundedLinesEx(dchip, 0.5f, 8, 1.2f, A(accent, 0.5f));
    for (int i = 0; i < 3; ++i)
        DrawCircleV({dchip.x + 16.0f + i * 7.0f, dchip.y + 17.0f - i * 3.0f}, 2.0f, A(accent, 0.9f));
    text(a.SemiBold(), FormatMeters(hud.stats.distanceMeters), {dchip.x + 44.0f, dchip.y + 5.0f}, 18.0f, Pal::White, 0.6f);

    // ---------------- dimension pill (top-center) ----------------
    const float pillW = 348.0f, pillH = 40.0f;
    const float pillX = 640.0f - pillW * 0.5f, pillY = 16.0f;
    DrawGlowTex(a, {pillX - 40.0f, pillY - 22.0f, pillW + 80.0f, pillH + 70.0f}, accent, 0.18f + 0.35f * kick);
    DrawRectangleRounded({pillX, pillY, pillW, pillH}, 0.5f, 14, Color{8, 12, 32, 218});
    DrawRectangleRoundedLinesEx({pillX, pillY, pillW, pillH}, 0.5f, 14, 1.4f + 1.2f * kick, A(accent, 0.6f + 0.4f * kick));
    const float dotPulse = 0.65f + 0.35f * std::sin(time * 5.0f);
    DrawGlowTex(a, {pillX + 10.0f, pillY + 6.0f, 30.0f, 30.0f}, accent, 0.7f * dotPulse);
    DrawCircleV({pillX + 25.0f, pillY + pillH * 0.5f}, 6.0f, Mix(accent, Color{255, 255, 255, 255}, 0.3f));
    const float dw = textW(a.SemiBold(), dimLabel, 17.0f, 2.0f);
    text(a.SemiBold(), dimLabel, {pillX + 40.0f, pillY + 10.5f}, 17.0f, accent, 2.0f);
    text(a.Body(), "//", {pillX + 48.0f + dw, pillY + 10.5f}, 17.0f, A(Pal::Dim, 0.95f), 1.0f);
    text(a.SemiBold(), shadow ? env.shadowName : env.name, {pillX + 76.0f + dw, pillY + 10.5f}, 17.0f, Pal::White, 1.6f);

    const Rectangle ebar{640.0f - 150.0f, pillY + pillH + 10.0f, 300.0f, 4.0f};
    accentBar(ebar, accent, hud.envProgress);
    DrawCircleV({ebar.x + ebar.width * Clamp01(hud.envProgress), ebar.y + 2.0f}, 4.0f, Pal::White);

    // ---------------- coins + pause (top-right) ----------------
    const Vector2 pauseC{SCREEN_W - 46.0f, 42.0f};
    const bool pauseOver = CheckCollisionPointCircle(pointer_, pauseC, 25.0f);
    if (pauseOver) frameHover_ = 600;
    DrawGlowTex(a, {pauseC.x - 34.0f, pauseC.y - 34.0f, 68.0f, 68.0f}, accent, pauseOver ? 0.5f : 0.18f);
    DrawCircleV(pauseC, 23.0f, Color{8, 12, 32, 222});
    DrawCircleLinesV(pauseC, 23.0f, A(accent, pauseOver ? 0.95f : 0.55f));
    DrawRectangleRounded({pauseC.x - 8.0f, pauseC.y - 9.0f, 5.5f, 18.0f}, 0.4f, 6, Pal::White);
    DrawRectangleRounded({pauseC.x + 2.5f, pauseC.y - 9.0f, 5.5f, 18.0f}, 0.4f, 6, Pal::White);
    if (pauseOver && mousePressed_) {
        if (audio_) audio_->play(Sfx::Click);
        res.action = UiAction::TogglePause;
    }

    const Rectangle coinPill{1052.0f, 22.0f, 144.0f, 40.0f};
    DrawRectangleRounded(coinPill, 0.5f, 10, Color{8, 12, 32, 205});
    DrawRectangleRoundedLinesEx(coinPill, 0.5f, 10, 1.2f, A(Pal::Gold, 0.45f));
    drawCoinIcon({coinPill.x + 24.0f, coinPill.y + 20.0f}, 11.0f, time);
    textRight(a.Heading(), FormatInt(hud.stats.coins), coinPill.x + coinPill.width - 14.0f, coinPill.y + 6.0f, 24.0f,
              Pal::Gold, 0.6f);

    // active power-up badges with countdown rings
    {
        const PowerUpType list[4] = {PowerUpType::Magnet, PowerUpType::Shield, PowerUpType::SpeedBoost,
                                     PowerUpType::ScoreMultiplier};
        float px = 1212.0f;
        const float py = 90.0f;
        for (int i = 3; i >= 0; --i) {
            const PowerUpType pt = list[i];
            const float tm = hud.powerups.timer(pt);
            if (tm <= 0.0f) continue;
            const PowerUpIconInfo info = PowerUpInfo(pt);
            const Vector2 c{px, py};
            const float frac = hud.powerups.fraction(pt);
            DrawGlowTex(a, {c.x - 28.0f, c.y - 28.0f, 56.0f, 56.0f}, info.color, 0.42f);
            DrawCircleV(c, 19.0f, Color{8, 12, 30, 228});
            DrawRing(c, 16.5f, 20.0f, -90.0f, 270.0f, 28, Color{30, 38, 70, 255});
            DrawRing(c, 16.5f, 20.0f, -90.0f, -90.0f + 360.0f * Clamp01(frac), 28, info.color);
            textCentered(a.SemiBold(), info.shortName, c.x, c.y - 9.0f, 13.5f, Mix(info.color, Pal::White, 0.55f), 0.3f);
            if (pt == PowerUpType::Shield && hud.powerups.shieldPulse() > 0.01f) {
                DrawRing(c, 22.0f, 26.0f, 0.0f, 360.0f, 24, A(info.color, hud.powerups.shieldPulse()));
            }
            px -= 46.0f;
        }
    }

    // ---------------- combo (left) ----------------
    if (hud.combo >= 1) {
        const float cy = 262.0f;
        const int mult = 1 + std::min(4, hud.combo);
        DrawGlowTex(a, {14.0f, cy - 26.0f, 250.0f, 124.0f}, Pal::Gold, 0.16f + 0.08f * std::sin(time * 6.0f));
        text(a.SemiBold(), "COMBO", {38.0f, cy}, 15.0f, Pal::Gold, 2.4f);
        const std::string m = "x" + std::to_string(mult);
        text(a.DisplayBold(), m, {36.0f, cy + 16.0f}, 40.0f, Pal::White, 1.0f, true);
        const float mw = textW(a.DisplayBold(), m, 40.0f, 1.0f);
        text(a.SemiBold(), std::to_string(hud.combo) + (hud.combo == 1 ? " NEAR MISS" : " NEAR MISSES"),
             {46.0f + mw, cy + 34.0f}, 14.0f, Pal::Muted, 0.8f);
        accentBar({38.0f, cy + 68.0f, 150.0f, 6.0f}, Pal::Gold, hud.comboFraction);
    }

    // ---------------- Reality Shift energy (bottom-left) ----------------
    const float bx = 36.0f, by = 632.0f, bw = 312.0f;
    const float energy = Clamp01(hud.energy);
    const bool canShift = energy >= 0.2f;
    const float denied = Clamp01(hud.shiftDenied);
    const Color ecol = denied > 0.01f ? Pal::Red : (canShift ? accent : Mix(Pal::Muted, accent, 0.35f));
    DrawGlowTex(a, {bx - 40.0f, by - 26.0f, bw + 80.0f, 100.0f}, ecol, 0.10f + 0.12f * kick + 0.2f * denied);
    keyCap("E", {bx, by}, ecol, 16.0f);
    text(a.SemiBold(), "REALITY SHIFT", {bx + 38.0f, by + 3.0f}, 19.0f, Pal::White, 1.6f);
    textRight(a.SemiBold(), canShift ? "READY" : "CHARGING", bx + bw, by + 4.0f, 16.0f, canShift ? ecol : Pal::Muted, 1.4f);

    const Rectangle bar{bx, by + 34.0f, bw, 16.0f};
    DrawRectangleRounded({bar.x - 2.0f, bar.y - 2.0f, bar.width + 4.0f, bar.height + 4.0f}, 0.9f, 8, Color{8, 12, 30, 225});
    const float fw = std::max(8.0f, bar.width * energy);
    DrawRectangleRounded({bar.x, bar.y, fw, bar.height}, 0.9f, 8, Mix(ecol, Color{10, 16, 40, 255}, canShift ? 0.15f : 0.55f));
    if (canShift) {
        DrawRectangleRounded({bar.x + 3.0f, bar.y + 2.0f, std::max(0.0f, fw - 6.0f), 3.5f}, 0.9f, 6, Color{255, 255, 255, 70});
    }
    DrawRectangleRoundedLinesEx(bar, 0.9f, 8, 1.4f, A(ecol, 0.88f));
    for (int i = 1; i < 5; ++i) {
        if (i == 1) continue;
        DrawRectangleRec({bar.x + bar.width * (i * 0.2f) - 0.5f, bar.y + 3.0f, 1.0f, bar.height - 6.0f}, Color{6, 10, 26, 120});
    }
    const float tx = bar.x + bar.width * 0.2f;
    DrawRectangleRec({tx - 1.0f, bar.y - 4.0f, 2.0f, bar.height + 8.0f}, A(Pal::White, 0.9f));
    char ebuf[48];
    std::snprintf(ebuf, sizeof(ebuf), "%d%%   COST 20", static_cast<int>(std::lround(energy * 100.0f)));
    text(a.SemiBold(), ebuf, {bx + 2.0f, by + 56.0f}, 14.0f, denied > 0.05f ? Pal::Red : Pal::Muted, 1.0f);
    if (denied > 0.02f) {
        textRight(a.SemiBold(), "NOT ENOUGH ENERGY", bx + bw, by + 56.0f, 14.0f, A(Pal::Red, denied + 0.25f), 1.2f);
    } else if (hud.dimension == 1) {
        textRight(a.SemiBold(), "SHADOW ACTIVE", bx + bw, by + 56.0f, 14.0f, A(ecol, 0.9f), 1.2f);
    }

    // ---------------- Phase Dash (bottom-right) ----------------
    const float dx = SCREEN_W - 64.0f - 250.0f;
    const float dwBar = 250.0f;
    const float ready = 1.0f - Clamp01(hud.dashCooldown);
    const bool dashReady = ready >= 0.999f && !hud.dashing;
    const Color dcol = hud.dashing ? Pal::Gold : (dashReady ? Pal::Cyan : Mix(Pal::Muted, Pal::Cyan, 0.3f));
    text(a.SemiBold(), "PHASE DASH", {dx, by + 3.0f}, 19.0f, Pal::White, 1.6f);
    textRight(a.SemiBold(), hud.dashing ? "ACTIVE" : (dashReady ? "READY" : "COOLDOWN"), dx + dwBar - 84.0f, by + 4.0f, 16.0f,
              dcol, 1.4f);
    keyCap("LSHIFT", {dx + dwBar - 78.0f, by - 1.0f}, dcol, 13.0f);
    const Rectangle dbar{dx, by + 34.0f, dwBar, 12.0f};
    DrawRectangleRounded({dbar.x - 2.0f, dbar.y - 2.0f, dbar.width + 4.0f, dbar.height + 4.0f}, 0.9f, 8, Color{8, 12, 30, 225});
    const float dfw = std::max(8.0f, dbar.width * (hud.dashing ? 1.0f : ready));
    DrawRectangleRounded({dbar.x, dbar.y, dfw, dbar.height}, 0.9f, 8, Mix(dcol, Color{10, 16, 40, 255}, dashReady ? 0.1f : 0.45f));
    DrawRectangleRoundedLinesEx(dbar, 0.9f, 8, 1.2f, A(dcol, 0.8f));
    textRight(a.SemiBold(), "168px burst  //  1.65s cooldown", dx + dwBar, by + 56.0f, 13.5f, A(Pal::Muted, 0.85f), 0.8f);

    // ---------------- first-run guided tutorial ----------------
    if (hud.tutorialActive || hud.tutorialComplete > 0.0f) {
        static const char* kTutTitles[5] = {"OBSTACLE AHEAD", "LOW BEAM AHEAD", "WALL AHEAD", "RIFT WALL AHEAD", "FINAL TEST"};
        static const char* kTutSubs[5] = {
            "Jump over the low barrier. Hold the key a little longer to jump higher.",
            "Slide under the laser gate. Hold S to stay low for longer.",
            "A monolith blocks your runway. Move to either open runway.",
            "Shift reality to leave the hazard behind. Each shift costs 20 energy.",
            "Dash through the bonus coins. Phase Dash briefly phases you through hazards."};
        static const char* kTutMarkers[5] = {"JUMP!", "SLIDE!", "DODGE!", "SHIFT!", "DASH!"};
        static const Color kTutColors[5] = {Pal::Cyan, Pal::Gold, Pal::Violet, Pal::Magenta, Pal::Green};

        // world-space beacon above the hazard the current step is about to test
        if (hud.tutorialActive && hud.tutorialMarker) {
            const int step = ClampT(hud.tutorialStep, 0, 4);
            const Color mc = kTutColors[step];
            const float mx = hud.tutorialMarkerX;
            const float my = hud.tutorialMarkerY + std::sin(time * 6.0f) * 7.0f;
            DrawGlowTex(a, {mx - 64.0f, my - 64.0f, 128.0f, 128.0f}, mc, 0.34f + 0.16f * std::sin(time * 7.0f));
            DrawRing({mx, my + 14.0f}, 23.0f, 27.0f, 0.0f, 360.0f, 26, A(mc, 0.9f));
            DrawLineEx({mx - 14.0f, my - 8.0f}, {mx, my + 8.0f}, 4.5f, Pal::White);
            DrawLineEx({mx + 14.0f, my - 8.0f}, {mx, my + 8.0f}, 4.5f, Pal::White);
            const std::string mlab = kTutMarkers[step];
            const float lw = textW(a.DisplayBold(), mlab, 18.0f, 1.6f) + 28.0f;
            DrawRectangleRounded({mx - lw * 0.5f, my - 58.0f, lw, 28.0f}, 0.4f, 8, Color{8, 12, 32, 235});
            DrawRectangleRoundedLinesEx({mx - lw * 0.5f, my - 58.0f, lw, 28.0f}, 0.4f, 8, 1.5f, A(mc, 0.95f));
            textCentered(a.DisplayBold(), mlab, mx, my - 53.5f, 18.0f, mc, 1.6f);
        }

        const float success = Clamp01(hud.tutorialSuccess);
        if (hud.tutorialActive && hud.tutorialComplete <= 0.0f) {
            const int step = ClampT(hud.tutorialStep, 0, 4);
            const int count = std::max(1, hud.tutorialStepCount);
            const Color baseAccent = kTutColors[step];
            const Color accent2 = LerpColor(baseAccent, Pal::Green, success);

            if (hud.tutorialPrompt) {
                const Rectangle tp{640.0f - 332.0f, 86.0f, 664.0f, 124.0f};
                const float pulse = 0.5f + 0.5f * std::sin(time * 5.0f);
                DrawGlowTex(a, {tp.x - 36.0f, tp.y - 26.0f, tp.width + 72.0f, tp.height + 56.0f}, accent2,
                            0.16f + 0.10f * pulse + 0.18f * success);
                panel(tp, accent2, 0.93f, 0.72f + 0.2f * pulse, 0.14f);

                // header: label, step dots, skip hint
                text(a.SemiBold(), "TUTORIAL", {tp.x + 22.0f, tp.y + 10.0f}, 14.5f, accent2, 2.2f);
                text(a.SemiBold(), FormatInt(step + 1) + " / " + FormatInt(count), {tp.x + 118.0f, tp.y + 10.0f}, 14.5f,
                     Pal::Muted, 1.4f);
                textRight(a.SemiBold(), "TAB  SKIP", tp.x + tp.width - 22.0f, tp.y + 10.0f, 13.5f, A(Pal::Muted, 0.85f),
                          1.6f);
                for (int i = 0; i < count; ++i) {
                    const Vector2 dc{640.0f + (i - (count - 1) * 0.5f) * 16.0f, tp.y + 17.5f};
                    if (i < step) DrawCircleV(dc, 4.0f, Mix(accent2, Pal::Green, 0.6f));
                    else if (i == step) DrawCircleV(dc, 5.0f, accent2);
                    else DrawCircleV(dc, 3.5f, Color{42, 54, 92, 255});
                }

                // "PRESS [KEY] TO ..." row, centred and rebuilt from tokens
                struct Tok { bool key; std::string s; };
                std::vector<Tok> toks;
                toks.push_back({false, "PRESS"});
                if (step == 0) { toks.push_back({true, "SPACE"}); toks.push_back({false, "TO JUMP"}); }
                else if (step == 1) { toks.push_back({true, "S"}); toks.push_back({false, "TO SLIDE"}); }
                else if (step == 2) { toks.push_back({true, "A"}); toks.push_back({false, "OR"}); toks.push_back({true, "D"});
                                      toks.push_back({false, "TO CHANGE RUNWAY"}); }
                else if (step == 3) { toks.push_back({true, "E"}); toks.push_back({false, "TO SHIFT REALITY"}); }
                else { toks.push_back({true, "LEFT SHIFT"}); toks.push_back({false, "TO PHASE DASH"}); }
                const float keySize = 18.0f;
                const float gapTok = 11.0f;
                auto keyW = [&](const std::string& k) {
                    return std::max(keySize * 1.5f, textW(a.SemiBold(), k, keySize, 0.8f) + keySize * 0.8f);
                };
                float rowW = 0.0f;
                for (const Tok& tk : toks) rowW += (tk.key ? keyW(tk.s) : textW(a.SemiBold(), tk.s, 24.0f, 1.0f)) + gapTok;
                rowW -= gapTok;
                float rowX = 640.0f - rowW * 0.5f;
                const float rowY = tp.y + 33.0f;
                for (const Tok& tk : toks) {
                    if (tk.key) {
                        keyCap(tk.s, {rowX, rowY + 2.0f}, accent2, keySize);
                        rowX += keyW(tk.s) + gapTok;
                    } else {
                        text(a.SemiBold(), tk.s, {rowX, rowY + 3.5f}, 24.0f, Pal::White, 1.0f, true);
                        rowX += textW(a.SemiBold(), tk.s, 24.0f, 1.0f) + gapTok;
                    }
                }

                // hazard title + one-line explanation
                textCentered(a.SemiBold(), kTutTitles[step], 640.0f, tp.y + 66.0f, 15.5f,
                             Mix(accent2, Pal::White, 0.35f), 2.0f);
                textCentered(a.Body(), kTutSubs[step], 640.0f, tp.y + 88.0f, 15.0f, Pal::Muted, 0.4f);

                if (success > 0.02f) {
                    const float sweepW = (tp.width - 20.0f) * success;
                    DrawRectangleRounded({tp.x + 10.0f, tp.y + tp.height - 8.0f, std::max(8.0f, sweepW), 4.0f}, 1.0f, 6,
                                         A(Pal::Green, 0.9f));
                }
            } else {
                // Quiet chip between prompts so the player always knows the tutorial is running.
                const Rectangle chip{640.0f - 138.0f, 84.0f, 276.0f, 32.0f};
                DrawRectangleRounded(chip, 0.5f, 10, Color{8, 12, 32, 205});
                DrawRectangleRoundedLinesEx(chip, 0.5f, 10, 1.2f, A(baseAccent, 0.5f));
                DrawCircleV({chip.x + 20.0f, chip.y + 16.0f}, 4.0f, baseAccent);
                text(a.SemiBold(), "TUTORIAL  " + FormatInt(step + 1) + "/" + FormatInt(count), {chip.x + 34.0f, chip.y + 7.0f},
                     14.5f, Pal::White, 1.6f);
                textRight(a.SemiBold(), "TAB SKIP", chip.x + chip.width - 16.0f, chip.y + 7.0f, 13.5f,
                          A(Pal::Muted, 0.85f), 1.4f);
            }
        }

        // Completion banner (stays for a few seconds while the run continues)
        if (hud.tutorialComplete > 0.0f) {
            const float tc = hud.tutorialComplete;
            const float aIn = Clamp01((3.4f - tc) / 0.35f);
            const float aOut = Clamp01(tc / 0.5f);
            const float al = std::min(aIn, aOut);
            DrawGlowTex(a, {300.0f, 236.0f, 680.0f, 150.0f}, Pal::Cyan, 0.34f * al);
            DrawRectangleGradientH(300, 276, 180, 3, A(Pal::Cyan, 0.0f), A(Pal::Cyan, al));
            DrawRectangleGradientH(800, 276, 180, 3, A(Pal::Magenta, al), A(Pal::Magenta, 0.0f));
            textCentered(a.DisplayBold(), "TUTORIAL COMPLETE", 640.0f, 232.0f, 54.0f, A(Pal::White, al), 4.0f, true);
            textCentered(a.SemiBold(), "YOU'RE READY  //  OUTRUN THE COLLAPSE", 640.0f, 306.0f, 21.0f,
                         A(Pal::Gold, al), 2.6f);
        }
    }

    // ---------------- early-run control hints ----------------
    if (hud.hintTimer > 0.0f) {
        const float ha = Clamp01(hud.hintTimer / 1.2f);
        const std::string hint = "W JUMP   S SLIDE   A/D LANE   E RIFT   L-SHIFT DASH";
        const float hw = textW(a.SemiBold(), hint, 15.5f, 1.2f) + 46.0f;
        const Rectangle hp{657.0f - hw * 0.5f, 682.0f, hw, 30.0f};
        DrawRectangleRounded(hp, 0.5f, 10, A(Color{8, 12, 32, 255}, 0.74f * ha));
        DrawRectangleRoundedLinesEx(hp, 0.5f, 10, 1.2f, A(accent, 0.42f * ha));
        textCentered(a.SemiBold(), hint, 657.0f, hp.y + 6.0f, 15.5f, A(Pal::White, 0.92f * ha), 1.2f);
    }

    // ---------------- shift transition banner ----------------
    if (kick > 0.02f) {
        const std::string banner = shadow ? "ENTERING SHADOW REALM" : "ENTERING NORMAL REALM";
        const float aK = Clamp01(kick * 1.4f);
        DrawGlowTex(a, {340.0f, 246.0f, 600.0f, 110.0f}, accent, 0.3f * aK);
        const float bw2 = textW(a.DisplayBold(), banner, 34.0f, 4.0f);
        DrawRectangleGradientH(static_cast<int>(640.0f - bw2 * 0.5f - 190.0f), 300, 150, 3, A(accent, 0.0f), A(accent, aK));
        DrawRectangleGradientH(static_cast<int>(640.0f + bw2 * 0.5f + 40.0f), 300, 150, 3, A(accent, aK), A(accent, 0.0f));
        textCentered(a.DisplayBold(), banner, 640.0f, 278.0f, 34.0f, A(Pal::White, aK), 4.0f, false);
    }
    return res;
}

} // namespace rr
