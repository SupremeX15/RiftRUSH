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

void Check(Vector2 c, float s, Color col) {
    DrawLineEx({c.x - 5.5f * s, c.y + 0.5f * s}, {c.x - 1.5f * s, c.y + 4.5f * s}, 2.4f * s, col);
    DrawLineEx({c.x - 1.5f * s, c.y + 4.5f * s}, {c.x + 6.0f * s, c.y - 4.5f * s}, 2.4f * s, col);
}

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
// Records: high scores + achievements + lifetime stats
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawRecords(const SaveData& save, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    drawBackdrop(time);
    drawScreenTitle("RECORDS", "Hall of fame, achievements and lifetime totals.", time);

    // ---------------- high scores ----------------
    const Rectangle lp{54.0f, 140.0f, 570.0f, 430.0f};
    panel(lp, Pal::Gold, 0.88f, 0.42f);
    text(a.Heading(), "HIGH SCORES", {80.0f, 154.0f}, 25.0f, Pal::Gold, 2.0f);
    textRight(a.SemiBold(), "TOP 5 RUNS", lp.x + lp.width - 26.0f, 160.0f, 15.0f, Pal::Muted, 1.4f);
    DrawRectangleRec({80.0f, 190.0f, lp.width - 52.0f, 1.0f}, A(Pal::Gold, 0.25f));

    text(a.SemiBold(), "RANK", {84.0f, 198.0f}, 14.0f, Pal::Dim, 1.4f);
    text(a.SemiBold(), "SCORE", {142.0f, 198.0f}, 14.0f, Pal::Dim, 1.4f);
    text(a.SemiBold(), "DISTANCE", {292.0f, 198.0f}, 14.0f, Pal::Dim, 1.4f);
    text(a.SemiBold(), "RUNNER", {408.0f, 198.0f}, 14.0f, Pal::Dim, 1.4f);
    text(a.SemiBold(), "DATE", {504.0f, 198.0f}, 14.0f, Pal::Dim, 1.4f);

    const Color rankCols[HIGHSCORE_COUNT] = {{255, 214, 92, 255}, {200, 214, 238, 255}, {222, 152, 88, 255},
                                             {140, 158, 200, 255}, {140, 158, 200, 255}};
    bool anyScore = false;
    for (int i = 0; i < HIGHSCORE_COUNT; ++i) {
        const auto& e = save.highScores[static_cast<size_t>(i)];
        const float y = 224.0f + i * 66.0f;
        const Rectangle row{76.0f, y, lp.width - 44.0f, 58.0f};
        if (e.score > 0) {
            anyScore = true;
            if (i == 0) {
                DrawRectangleRounded(row, 0.18f, 8, A(Pal::Gold, 0.08f));
                DrawRectangleRoundedLinesEx(row, 0.18f, 8, 1.2f, A(Pal::Gold, 0.32f));
            } else {
                DrawRectangleRounded(row, 0.18f, 8, Color{18, 26, 58, 150});
            }
            char rk[4];
            std::snprintf(rk, sizeof(rk), "%d", i + 1);
            text(a.DisplayBold(), rk, {96.0f, y + 12.0f}, 26.0f, rankCols[i], 0.5f);
            text(a.Heading(), FormatInt(e.score), {142.0f, y + 12.0f}, 26.0f, Pal::White, 1.0f);
            text(a.SemiBold(), FormatMeters(e.distance), {292.0f, y + 18.0f}, 19.0f, Pal::Cyan, 0.6f);
            text(a.SemiBold(), e.character.empty() ? "-" : e.character, {408.0f, y + 18.0f}, 19.0f, Pal::White, 1.0f);
            text(a.Body(), e.date.empty() ? "-" : e.date, {504.0f, y + 19.0f}, 17.0f, Pal::Muted, 0.5f);
        } else {
            DrawRectangleRounded(row, 0.18f, 8, Color{18, 26, 58, 110});
            char rk[4];
            std::snprintf(rk, sizeof(rk), "%d", i + 1);
            text(a.DisplayBold(), rk, {96.0f, y + 12.0f}, 26.0f, A(Pal::Dim, 0.8f), 0.5f);
            text(a.SemiBold(), "-  -  -", {142.0f, y + 16.0f}, 20.0f, A(Pal::Dim, 0.75f), 1.0f);
        }
    }
    if (!anyScore) {
        textCentered(a.SemiBold(), "NO RUNS RECORDED YET - SET THE FIRST RECORD!", lp.x + lp.width * 0.5f,
                     lp.y + lp.height - 34.0f, 16.0f, A(Pal::Gold, 0.8f + 0.2f * std::sin(time * 3.0f)), 1.2f);
    }

    // ---------------- achievements ----------------
    const Rectangle rp{644.0f, 140.0f, 582.0f, 430.0f};
    panel(rp, Pal::Cyan, 0.88f, 0.42f);
    int unlockedCount = 0;
    for (bool b : save.achievements) if (b) ++unlockedCount;
    text(a.Heading(), "ACHIEVEMENTS", {670.0f, 154.0f}, 25.0f, Pal::Cyan, 2.0f);
    textRight(a.SemiBold(), std::to_string(unlockedCount) + " / " + std::to_string(ACHIEVEMENT_COUNT) + " UNLOCKED",
              rp.x + rp.width - 26.0f, 160.0f, 15.0f, Pal::Muted, 1.4f);
    DrawRectangleRec({670.0f, 190.0f, rp.width - 52.0f, 1.0f}, A(Pal::Cyan, 0.25f));

    const auto& defs = AchievementDefs();
    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        const AchievementDef& d = defs[static_cast<size_t>(i)];
        const bool done = save.achievements[static_cast<size_t>(i)];
        const float y = 197.0f + i * 36.5f;
        const Vector2 cc{681.0f, y + 15.0f};
        if (done) {
            DrawCircleV(cc, 11.0f, Mix(Pal::Green, Pal::Cyan, 0.25f));
            Check(cc, 1.0f, Color{6, 12, 24, 255});
        } else {
            DrawCircleV(cc, 11.0f, Color{16, 24, 52, 255});
            DrawCircleLinesV(cc, 11.0f, A(Pal::Dim, 0.9f));
        }
        text(a.SemiBold(), d.title, {702.0f, y + 4.0f}, 18.0f, done ? Pal::White : Pal::Muted, 1.0f);
        textRight(a.Body(), d.desc, 1014.0f, y + 6.5f, 14.5f, done ? Mix(Pal::Gold, Pal::White, 0.25f) : A(Pal::Dim, 0.95f),
                  0.3f);
        const int prog = ClampT(save.achievementProgress[static_cast<size_t>(i)], 0, d.goal);
        const std::string ptxt = FormatInt(prog) + "/" + FormatInt(d.goal);
        textRight(a.SemiBold(), ptxt, rp.x + rp.width - 22.0f, y + 6.5f, 15.0f, done ? Pal::Green : Pal::Muted, 0.4f);
    }

    // ---------------- lifetime strip ----------------
    const Rectangle sp{54.0f, 584.0f, 1172.0f, 64.0f};
    panel(sp, Pal::Violet, 0.86f, 0.4f, 0.22f);
    struct Cell { const char* label; std::string value; Color col; };
    const Cell cells[] = {
        {"TOTAL RUNS", FormatInt(save.totalRuns), Pal::White},
        {"DISTANCE", FormatMeters(save.totalDistance), Pal::Cyan},
        {"COINS COLLECTED", FormatInt(save.lifetimeCoins), Pal::Gold},
        {"NEAR MISSES", FormatInt(save.totalNearMisses), Pal::Magenta},
        {"SHIFTS", FormatInt(save.totalShifts), Pal::Violet},
        {"POWER-UPS", FormatInt(save.totalPowerups), Pal::Green},
    };
    const float cw = sp.width / 6.0f;
    for (int i = 0; i < 6; ++i) {
        const float cx = sp.x + cw * (i + 0.5f);
        textCentered(a.SemiBold(), cells[i].label, cx, sp.y + 10.0f, 13.0f, Pal::Muted, 1.4f);
        textCentered(a.Heading(), cells[i].value, cx, sp.y + 28.0f, 24.0f, cells[i].col, 0.8f);
        if (i > 0) DrawRectangleRec({sp.x + cw * i, sp.y + 14.0f, 1.0f, sp.height - 28.0f}, Color{120, 140, 210, 44});
    }

    UiResult back = backButton(350, time, 660.0f);
    if (back.any()) res = back;
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawSettings(SaveData& save, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    drawBackdrop(time);
    drawScreenTitle("SETTINGS", "Tune audio and display options. Changes apply instantly.", time);

    const Rectangle p{340.0f, 132.0f, 600.0f, 474.0f};
    panel(p, Pal::Cyan, 0.90f, 0.5f);
    const float rx = p.x + 24.0f, rw = p.width - 48.0f;
    float ry = p.y + 16.0f;
    const float rh = 56.0f;

    if (slider(410, {rx, ry, rw, rh}, "MASTER VOLUME", save.settings.masterVolume, Pal::Cyan)) res.action = UiAction::SettingsChanged;
    ry += rh;
    if (slider(411, {rx, ry, rw, rh}, "MUSIC VOLUME", save.settings.musicVolume, Pal::Violet)) res.action = UiAction::SettingsChanged;
    ry += rh;
    if (slider(412, {rx, ry, rw, rh}, "SFX VOLUME", save.settings.sfxVolume, Pal::Gold)) res.action = UiAction::SettingsChanged;
    ry += rh + 2.0f;
    DrawRectangleRec({rx + 6.0f, ry, rw - 12.0f, 1.0f}, Color{120, 150, 220, 46});
    ry += 8.0f;

    if (toggle(420, {rx, ry, rw, rh}, "SCREEN SHAKE", save.settings.screenShake, Pal::Green)) res.action = UiAction::SettingsChanged;
    ry += rh;
    if (toggle(421, {rx, ry, rw, rh}, "SHOW FPS", save.settings.showFps, Pal::Cyan)) res.action = UiAction::SettingsChanged;
    ry += rh;
    if (toggle(422, {rx, ry, rw, rh}, "FULLSCREEN", save.settings.fullscreen, Pal::Magenta)) res.action = UiAction::SettingsChanged;
    ry += rh + 2.0f;
    if (button(423, {rx, ry, rw, 44.0f}, "REPLAY TUTORIAL", Pal::Gold, false, time, true, 20.0f))
        res.action = UiAction::ReplayTutorial;

    textCentered(a.Body(), "Settings are saved automatically with your profile.", SCREEN_W * 0.5f, p.y + p.height - 34.0f, 16.5f,
                 Pal::Muted, 0.6f);

    UiResult back = backButton(430, time, 630.0f);
    if (back.any()) res = back;
    textCentered(a.SemiBold(), "ESC  RETURN TO MAIN MENU", SCREEN_W * 0.5f, 662.0f, 14.0f, A(Pal::Muted, 0.75f), 1.4f);
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// How to play
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawHowToPlay(float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    drawBackdrop(time);
    drawScreenTitle("HOW TO PLAY", "Everything you need to survive the collapse.", time);

    // ---------------- controls ----------------
    const Rectangle lp{54.0f, 140.0f, 590.0f, 452.0f};
    panel(lp, Pal::Cyan, 0.88f, 0.42f);
    text(a.Heading(), "CONTROLS", {80.0f, 154.0f}, 25.0f, Pal::Cyan, 2.0f);
    DrawRectangleRec({80.0f, 190.0f, lp.width - 52.0f, 1.0f}, A(Pal::Cyan, 0.25f));

    struct Row { const char* keys; const char* desc; };
    const Row rows[] = {
        {"W / UP / SPACE", "Jump - hold for height, tap for a short hop"},
        {"S / DOWN", "Slide under hazards. Hold in mid-air to fast-fall"},
        {"A / D   LEFT / RIGHT", "Move to the near / far runway"},
        {"LEFT SHIFT", "Phase Dash - quick burst with brief invulnerability"},
        {"E  or  Q", "Reality Shift - swap worlds, costs 20 energy"},
        {"ESC  or  P", "Pause"},
        {"R", "Restart instantly from the pause menu"},
        {"F11  or  ALT+ENTER", "Toggle fullscreen"},
    };
    float y = 206.0f;
    for (const Row& r : rows) {
        keyCap(r.keys, {80.0f, y}, Mix(Pal::Cyan, Pal::White, 0.25f), 16.0f);
        text(a.SemiBold(), r.desc, {284.0f, y + 4.0f}, 16.5f, Pal::White, 0.4f);
        DrawRectangleRec({80.0f, y + 40.0f, lp.width - 52.0f, 1.0f}, Color{120, 150, 220, 26});
        y += 48.0f;
    }

    // ---------------- field guide ----------------
    const Rectangle rp{664.0f, 140.0f, 562.0f, 452.0f};
    panel(rp, Pal::Magenta, 0.88f, 0.42f);
    text(a.Heading(), "FIELD GUIDE", {690.0f, 154.0f}, 25.0f, Pal::Magenta, 2.0f);
    DrawRectangleRec({690.0f, 190.0f, rp.width - 52.0f, 1.0f}, A(Pal::Magenta, 0.25f));

    float gy = 200.0f;
    text(a.SemiBold(), "REALITY SHIFT", {690.0f, gy}, 16.0f, Pal::Gold, 1.8f);
    gy += 24.0f;
    const char* shiftLines[] = {
        "Normal and Shadow worlds hide different hazards and rewards.",
        "Shift to phase through what blocks you, or to hunt Shadow Prisms.",
        "Each shift costs 20 energy. Energy regenerates 6/s and from cyan",
        "fragments scattered along the runways.",
    };
    for (const char* l : shiftLines) {
        text(a.Body(), l, {690.0f, gy}, 15.5f, Pal::Muted, 0.3f);
        gy += 20.0f;
    }
    gy += 10.0f;
    text(a.SemiBold(), "HAZARDS & SCORING", {690.0f, gy}, 16.0f, Pal::Cyan, 1.8f);
    gy += 24.0f;
    const char* hazardLines[] = {
        "JUMP over Low Barriers. SLIDE under Laser Gates and Sentries.",
        "DODGE Monoliths by changing runway. Skim hazards for near misses",
        "to raise your combo up to x5 and multiply every point you earn.",
    };
    for (const char* l : hazardLines) {
        text(a.Body(), l, {690.0f, gy}, 15.5f, Pal::Muted, 0.3f);
        gy += 20.0f;
    }
    gy += 10.0f;
    text(a.SemiBold(), "POWER-UPS", {690.0f, gy}, 16.0f, Pal::Green, 1.8f);
    gy += 25.0f;
    const PowerUpType pts[5] = {PowerUpType::Magnet, PowerUpType::Shield, PowerUpType::SpeedBoost,
                                PowerUpType::EnergyRecharge, PowerUpType::ScoreMultiplier};
    for (PowerUpType pt : pts) {
        const PowerUpIconInfo info = PowerUpInfo(pt);
        DrawGlowTex(a, {676.0f, gy - 2.0f, 26.0f, 26.0f}, info.color, 0.5f);
        DrawCircleV({690.0f, gy + 9.0f}, 5.5f, info.color);
        text(a.SemiBold(), info.name, {706.0f, gy - 1.0f}, 16.5f, Mix(info.color, Pal::White, 0.35f), 0.8f);
        text(a.Body(), info.desc, {858.0f, gy}, 15.5f, Pal::Muted, 0.3f);
        gy += 26.5f;
    }

    UiResult back = backButton(450, time, 622.0f);
    if (back.any()) res = back;
    textCentered(a.Body(), "Your first run is a guided tutorial: follow the prompts to jump, slide, change runway, shift reality and dash.  TAB skips it.",
                 SCREEN_W * 0.5f, 640.0f, 15.0f, A(Pal::Muted, 0.85f), 0.3f);
    return res;
}

} // namespace rr
