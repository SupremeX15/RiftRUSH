#include "UIManager.h"
#include "CharacterArt.h"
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

void DrawEmblem(const AssetManager& a, Vector2 center, float size, Color tint, float alpha) {
    const Texture2D& tex = a.Emblem();
    if (tex.id == 0) return;
    DrawTexturePro(tex, {0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)},
                   {center.x - size * 0.5f, center.y - size * 0.5f, size, size}, {size * 0.5f, size * 0.5f}, 0.0f,
                   A(tint, alpha));
}

std::string ReplaceN(const std::string& text, int n) {
    const std::string token = "{n}";
    const std::string val = FormatInt(n);
    const size_t pos = text.find(token);
    if (pos == std::string::npos) return text;
    std::string out = text;
    out.replace(pos, token.size(), val);
    return out;
}

void DrawPadlock(Vector2 c, float s, Color col) {
    const Rectangle body{c.x - 15.0f * s, c.y - 4.0f * s, 30.0f * s, 24.0f * s};
    DrawRing({c.x, c.y - 4.0f * s}, 8.0f * s, 11.5f * s, 180.0f, 360.0f, 16, col);
    DrawRectangleRounded(body, 0.25f, 8, col);
    DrawCircleV({c.x, c.y + 6.0f * s}, 3.6f * s, Color{10, 14, 32, 255});
    DrawRectangleRec({c.x - 1.6f * s, c.y + 7.0f * s, 3.2f * s, 7.0f * s}, Color{10, 14, 32, 255});
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------
// Home / landing screen (shown first, before the main menu)
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawHome(const SaveData& save, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    const float t = screenTime_;
    const float intro = EaseOutCubic(Clamp01(t / 0.7f));
    const float bob = std::sin(time * 1.5f) * 4.0f;

    // Cinematic framing over the live parallax backdrop.
    DrawRectangleGradientV(0, 0, SCREEN_W, 190, Color{3, 4, 14, 215}, Color{3, 4, 14, 0});
    DrawRectangleGradientV(0, SCREEN_H - 190, SCREEN_W, 190, Color{2, 3, 10, 0}, Color{2, 3, 10, 225});
    DrawRectangleGradientV(0, 0, 260, SCREEN_H, Color{3, 4, 14, 120}, Color{3, 4, 14, 0});
    DrawRectangleGradientV(SCREEN_W - 260, 0, 260, SCREEN_H, Color{3, 4, 14, 0}, Color{3, 4, 14, 120});

    // top-left brand tag + top-right profile chip
    text(a.SemiBold(), "RIFT RUSH  //  HOME", {40.0f, 28.0f}, 15.0f, A(Pal::Muted, 0.9f), 2.0f);
    DrawRectangleRec({40.0f, 52.0f, 42.0f, 3.0f}, Pal::Cyan);
    DrawRectangleRec({86.0f, 52.0f, 14.0f, 3.0f}, Pal::Magenta);
    {
        const bool returning = save.totalRuns > 0;
        const Rectangle chip{882.0f, 24.0f, 358.0f, 42.0f};
        panel(chip, returning ? Pal::Cyan : Pal::Violet, 0.60f, 0.30f, 0.5f);
        if (returning) {
            text(a.SemiBold(), "WELCOME BACK", {902.0f, 36.0f}, 15.0f, Pal::Cyan, 1.6f);
            textRight(a.SemiBold(), "BEST " + FormatInt(save.bestScore), chip.x + chip.width - 18.0f, 36.0f, 16.0f,
                      Pal::White, 0.8f);
        } else {
            text(a.SemiBold(), "NEW RUNNER", {902.0f, 36.0f}, 15.0f, Pal::Violet, 1.6f);
            textRight(a.Body(), "First run includes a guided tutorial", chip.x + chip.width - 18.0f, 36.0f, 15.5f,
                      Pal::Muted, 0.4f);
        }
    }

    // ---------- hero emblem + wordmark ----------
    const float slide = (1.0f - intro) * 24.0f;
    const Vector2 emblemC{640.0f, 148.0f + bob * 0.5f};
    DrawGlowTex(a, {emblemC.x - 190.0f, emblemC.y - 190.0f, 380.0f, 380.0f}, Pal::Cyan,
                0.22f + 0.05f * std::sin(time * 2.1f));
    DrawGlowTex(a, {emblemC.x - 110.0f, emblemC.y - 110.0f, 220.0f, 220.0f}, Pal::Violet, 0.26f);
    DrawEmblem(a, emblemC, 124.0f, Color{255, 255, 255, 255}, intro);

    const std::string rift = "RIFT";
    const std::string rush = "RUSH";
    const float titleSize = 108.0f;
    const float w1 = textW(a.Display(), rift, titleSize, 3.0f);
    const float w2 = textW(a.Display(), rush, titleSize, 3.0f);
    const float gapW = 30.0f;
    const float lx = 640.0f - (w1 + gapW + w2) * 0.5f;
    const float ly = 244.0f + slide;

    DrawGlowTex(a, {lx - 70.0f, ly - 30.0f, w1 + w2 + gapW + 140.0f, titleSize + 86.0f}, Pal::Magenta,
                0.26f * intro);
    const Color titleCol = A(Pal::White, intro);
    DrawTextEx(a.Display(), rift.c_str(), {lx + 5.0f, ly + 7.0f}, titleSize, 3.0f, Color{0, 0, 0, 170});
    DrawTextEx(a.Display(), rush.c_str(), {lx + w1 + gapW + 5.0f, ly + 7.0f}, titleSize, 3.0f, Color{0, 0, 0, 170});
    DrawTextEx(a.Display(), rift.c_str(), {lx, ly}, titleSize, 3.0f, titleCol);
    DrawTextEx(a.Display(), rush.c_str(), {lx + w1 + gapW, ly}, titleSize, 3.0f, A(Pal::Magenta, intro));
    DrawTextEx(a.Display(), rush.c_str(), {lx + w1 + gapW - 1.4f, ly - 1.4f}, titleSize, 3.0f,
               A(Color{255, 196, 238, 255}, 0.42f * intro));
    const float totalW = w1 + gapW + w2;
    DrawRectangleGradientH(static_cast<int>(lx), static_cast<int>(ly + titleSize + 8.0f), static_cast<int>(totalW), 5,
                           A(Pal::Cyan, intro), A(Pal::Magenta, intro));
    DrawGlowTex(a, {lx - 40.0f, ly + titleSize - 4.0f, totalW + 80.0f, 40.0f}, Pal::Magenta, 0.34f * intro);

    textCentered(a.SemiBold(), "OUTRUN THE COLLAPSE. SHIFT REALITY.", 640.0f, ly + titleSize + 30.0f, 26.0f,
                 A(Mix(Pal::Cyan, Pal::White, 0.55f), intro), 3.0f, true);
    textCentered(a.Body(), "A DIMENSION-BENDING ENDLESS RUNNER  //  RUN. SHIFT. SURVIVE.", 640.0f,
                 ly + titleSize + 68.0f, 17.0f, A(Pal::Muted, intro), 1.4f);

    // ---------- feature pills ----------
    struct Pill { const char* label; Color col; };
    const Pill pills[] = {
        {"4 WORLDS", Pal::Cyan},
        {"5 POWER-UPS", Pal::Gold},
        {"ENDLESS RUNS", Pal::Magenta},
    };
    const float pillW = 196.0f, pillH = 36.0f, pillGap = 14.0f;
    const float pillsTotal = 3.0f * pillW + 2.0f * pillGap;
    float px = 640.0f - pillsTotal * 0.5f;
    const float pillY = 470.0f + bob * 0.3f;
    for (const Pill& p : pills) {
        const Rectangle r{px, pillY, pillW, pillH};
        DrawRectangleRounded(r, 0.5f, 10, A(Color{8, 12, 32, 255}, 0.78f * intro));
        DrawRectangleRoundedLinesEx(r, 0.5f, 10, 1.4f, A(p.col, 0.55f * intro));
        DrawCircleV({r.x + 20.0f, r.y + pillH * 0.5f}, 4.0f, A(p.col, intro));
        textCentered(a.SemiBold(), p.label, r.x + r.width * 0.5f + 6.0f, r.y + 9.0f, 15.5f, A(Pal::White, intro), 1.6f);
        px += pillW + pillGap;
    }

    // ---------- call to action ----------
    const float ctaAlpha = Clamp01((t - 0.15f) / 0.45f);
    const Rectangle cta{640.0f - 226.0f, 540.0f, 452.0f, 64.0f};
    if (button(900, cta, "ENTER THE RIFT", Pal::Cyan, true, time, true, 30.0f) && ctaAlpha > 0.9f) {
        res.action = UiAction::EnterMenu;
    }

    const float pulse = 0.62f + 0.34f * std::sin(time * 3.6f);
    textCentered(a.SemiBold(), "CLICK OR PRESS ANY KEY", 640.0f, 620.0f, 16.5f, A(Pal::White, pulse * ctaAlpha), 2.2f);
    if (save.totalRuns == 0) {
        textCentered(a.Body(), "Your first run starts with a step-by-step guided tutorial.", 640.0f, 648.0f, 16.0f,
                     A(Pal::Gold, 0.9f * ctaAlpha), 0.5f);
    } else {
        textCentered(a.Body(), FormatInt(save.totalRuns) + (save.totalRuns == 1 ? " RUN COMPLETED" : " RUNS COMPLETED") +
                                        "  //  " + FormatInt(save.totalCoins) + " COINS  //  " +
                                        FormatMeters(save.bestDistance) + " BEST DISTANCE",
                     640.0f, 648.0f, 16.0f, A(Pal::Muted, 0.9f * ctaAlpha), 0.5f);
    }

    // footer
    text(a.Body(), "v1.0  //  RAYLIB 5.5  //  C++17", {40.0f, 688.0f}, 15.0f, Mix(Pal::Muted, Pal::Dim, 0.4f), 1.0f);
    textRight(a.SemiBold(), "F11  FULLSCREEN", SCREEN_W - 40.0f, 688.0f, 15.0f, Mix(Pal::Muted, Pal::Dim, 0.3f), 1.2f);

    // Any key / any click enters the menu once the screen has settled.
    if (t > 0.45f && res.action == UiAction::None) {
        bool anyKey = false;
        const bool altHeld = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
        for (int k = 32; k <= 348 && !anyKey; ++k) {
            // F11 and Alt+Enter are reserved for the fullscreen toggle.
            if (k == KEY_F11 || (altHeld && k == KEY_ENTER)) continue;
            if (IsKeyPressed(k)) anyKey = true;
        }
        if (anyKey || mousePressed_) {
            if (audio_) audio_->play(Sfx::Click);
            res.action = UiAction::EnterMenu;
        }
    }
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// Main menu
// ---------------------------------------------------------------------------------------------------------------

void UIManager::drawMainMenuDecor(const SaveData& save, float time) {
    const AssetManager& a = *assets_;
    const float bob = std::sin(time * 1.4f) * 3.0f;

    // ---------- logo block ----------
    DrawGlowTex(a, {18.0f, 6.0f, 280.0f, 236.0f}, Pal::Cyan, 0.20f + 0.05f * std::sin(time * 2.0f));
    DrawEmblem(a, {112.0f, 120.0f + bob * 0.5f}, 104.0f, Color{255, 255, 255, 255}, 1.0f);

    const float lx = 176.0f, ly = 58.0f, size = 84.0f;
    const std::string rift = "RIFT", rush = "RUSH";
    const float w1 = textW(a.Display(), rift, size, 2.0f);
    const float w2 = textW(a.Display(), rush, size, 2.0f);
    const float gapW = 24.0f;
    DrawTextEx(a.Display(), rift.c_str(), {lx + 4.0f, ly + 6.0f}, size, 2.0f, Color{0, 0, 0, 170});
    DrawTextEx(a.Display(), rush.c_str(), {lx + w1 + gapW + 4.0f, ly + 6.0f}, size, 2.0f, Color{0, 0, 0, 170});
    DrawGlowTex(a, {lx - 40.0f, ly - 26.0f, w1 + w2 + gapW + 80.0f, size + 70.0f}, Pal::Violet, 0.22f);
    DrawTextEx(a.Display(), rift.c_str(), {lx, ly}, size, 2.0f, Pal::White);
    DrawTextEx(a.Display(), rush.c_str(), {lx + w1 + gapW, ly}, size, 2.0f, Pal::Magenta);
    DrawTextEx(a.Display(), rush.c_str(), {lx + w1 + gapW - 1.2f, ly - 1.2f}, size, 2.0f, Color{255, 196, 238, 110});
    const float totalW = w1 + gapW + w2;
    DrawRectangleGradientH(static_cast<int>(lx), static_cast<int>(ly + size + 10.0f), static_cast<int>(totalW), 4,
                           Pal::Cyan, Pal::Magenta);
    DrawGlowTex(a, {lx - 30.0f, ly + size - 2.0f, totalW + 60.0f, 34.0f}, Pal::Magenta, 0.30f);

    text(a.SemiBold(), "OUTRUN THE COLLAPSE. SHIFT REALITY.", {lx + 2.0f, ly + size + 24.0f}, 21.0f,
         Mix(Pal::Cyan, Pal::White, 0.55f), 2.2f, true);
    text(a.Body(), "A DIMENSION-BENDING ENDLESS RUNNER // 4 WORLDS // 5 POWER-UPS", {lx + 2.0f, ly + size + 54.0f},
         15.5f, Pal::Muted, 1.1f);

    // ---------- top-right profile chips ----------
    panel({864.0f, 22.0f, 376.0f, 44.0f}, Pal::Cyan, 0.62f, 0.32f, 0.5f);
    float cx = 884.0f;
    auto chip = [&](const char* lab, const std::string& val, Color vc) {
        text(a.SemiBold(), lab, {cx, 35.0f}, 17.0f, Pal::Muted, 0.8f);
        cx += textW(a.SemiBold(), lab, 17.0f, 0.8f) + 6.0f;
        text(a.SemiBold(), val, {cx, 35.0f}, 17.0f, vc, 0.8f);
        cx += textW(a.SemiBold(), val, 17.0f, 0.8f) + 20.0f;
    };
    chip("BEST", FormatInt(save.bestScore), Pal::White);
    chip("COINS", FormatInt(save.totalCoins), Pal::Gold);
    int unlocked = 0;
    for (bool u : save.unlockedChars) if (u) ++unlocked;
    chip("RUNNERS", std::to_string(unlocked) + "/" + std::to_string(CHARACTER_COUNT), Pal::Cyan);

    // ---------- featured runner on the near runway ----------
    const int ci = ClampT(save.selectedCharacter, 0, CHARACTER_COUNT - 1);
    const CharacterDef& ch = Characters()[static_cast<size_t>(ci)];
    const Vector2 feet{946.0f, 612.0f};
    DrawGlowTex(a, {feet.x - 150.0f, feet.y - 210.0f, 300.0f, 260.0f},
                Mix(ch.primary, Pal::Cyan, 0.35f), 0.24f + 0.05f * std::sin(time * 2.2f));
    // pedestal ring
    DrawEllipse(static_cast<int>(feet.x), static_cast<int>(feet.y + 5.0f), 74.0f, 15.0f, Color{4, 6, 18, 150});
    DrawEllipseLines(static_cast<int>(feet.x), static_cast<int>(feet.y + 4.0f), 80.0f, 17.0f, A(ch.primary, 0.75f));
    DrawEllipseLines(static_cast<int>(feet.x), static_cast<int>(feet.y + 4.0f), 64.0f, 13.0f, A(ch.accent, 0.35f));
    DrawRunnerPreview(a, ci, feet, 1.78f, time, 0.0f, 1.0f);

    // name tag above the runner
    const std::string tag = std::string(ch.name) + " // " + Uppercase(ch.title);
    const float tagW = textW(a.SemiBold(), tag, 18.0f, 1.2f) + 34.0f;
    const float tagX = feet.x - tagW * 0.5f, tagY = 398.0f;
    textCentered(a.SemiBold(), "ACTIVE RUNNER", feet.x, tagY - 26.0f, 15.0f, A(Pal::Muted, 0.9f), 2.0f);
    DrawRectangleRounded({tagX, tagY, tagW, 34.0f}, 0.5f, 10, Color{8, 12, 32, 225});
    DrawRectangleRoundedLinesEx({tagX, tagY, tagW, 34.0f}, 0.5f, 10, 1.5f, A(ch.primary, 0.8f));
    DrawCircleV({tagX + 16.0f, tagY + 17.0f}, 5.0f, ch.primary);
    text(a.SemiBold(), tag, {tagX + 26.0f, tagY + 6.0f}, 18.0f, Pal::White, 1.2f);
}

UiResult UIManager::drawMainMenu(const SaveData& save, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    const float t = screenTime_;

    // left readability wash over the live menu backdrop
    DrawRectangleGradientH(0, 0, 820, SCREEN_H, Color{4, 6, 18, 222}, Color{4, 6, 18, 0});
    DrawRectangleGradientV(0, SCREEN_H - 130, SCREEN_W, 130, Color{2, 3, 10, 0}, Color{2, 3, 10, 200});
    DrawRectangleGradientH(0, 0, 560, 78, Color{3, 5, 16, 170}, Color{3, 5, 16, 0});

    struct MenuItem { const char* label; UiAction action; };
    const MenuItem items[] = {
        {"PLAY", UiAction::Play},
        {"RUNNERS", UiAction::OpenCharacters},
        {"MISSIONS", UiAction::OpenMissions},
        {"RECORDS", UiAction::OpenRecords},
        {"SETTINGS", UiAction::OpenSettings},
        {"HOW TO PLAY", UiAction::OpenHowTo},
        {"QUIT", UiAction::Quit},
    };
    constexpr int kCount = 7;

    const int prev = menuIndex_;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) menuIndex_ = (menuIndex_ + 1) % kCount;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) menuIndex_ = (menuIndex_ + kCount - 1) % kCount;
    if (menuIndex_ != prev && audio_) audio_->play(Sfx::Hover);

    drawMainMenuDecor(save, time);

    float y = 236.0f;
    const float x = 64.0f, w = 384.0f;
    const bool kbActivate = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
    for (int i = 0; i < kCount; ++i) {
        const bool primary = (i == 0);
        const float h = primary ? 62.0f : 46.0f;
        const Rectangle r{x, y, w, h};
        if (hit(r)) menuIndex_ = i;
        const bool highlighted = menuIndex_ == i;
        Color accent = primary ? Pal::Cyan : Mix(Pal::Cyan, Pal::Blue, 0.35f);
        if (i == 2) accent = Pal::Gold;
        if (i == 6) accent = Pal::Red;
        const bool clicked = button(100 + i, r, items[i].label, accent, primary, time, true, primary ? 32.0f : 23.0f,
                                    highlighted);
        if (i == 2) {
            int ready = 0;
            for (const auto& m : save.missions)
                if (m.templateId >= 0 && !m.claimed && m.goal > 0 && m.progress >= m.goal) ++ready;
            if (ready > 0) {
                const Vector2 bc{r.x + r.width - 34.0f, r.y + r.height * 0.5f};
                DrawGlowTex(a, {bc.x - 26.0f, bc.y - 26.0f, 52.0f, 52.0f}, Pal::Gold, 0.45f);
                DrawCircleV(bc, 14.0f, Pal::Gold);
                char b[8];
                std::snprintf(b, sizeof(b), "%d", ready);
                const Vector2 m = MeasureTextEx(a.SemiBold(), b, 18.0f, 0.5f);
                DrawTextEx(a.SemiBold(), b, {bc.x - m.x * 0.5f, bc.y - m.y * 0.5f - 1.0f}, 18.0f, 0.5f,
                           Color{6, 9, 22, 255});
            }
        }
        if (clicked || (kbActivate && highlighted)) {
            if (kbActivate && audio_) audio_->play(Sfx::Click);
            res.action = items[i].action;
        }
        y += h + 8.0f;
    }

    // footer
    text(a.Body(), "v1.0  //  RAYLIB 5.5  //  C++17", {64.0f, 692.0f}, 15.0f, Mix(Pal::Muted, Pal::Dim, 0.4f), 1.0f);
    textRight(a.SemiBold(), "W/S NAVIGATE   ENTER SELECT   ESC BACK", SCREEN_W - 40.0f, 691.0f, 15.0f,
              Mix(Pal::Muted, Pal::Dim, 0.3f), 1.0f);
    (void)t;
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// Character select
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawCharacterSelect(SaveData& save, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    drawBackdrop(time);
    drawScreenTitle("RUNNERS", "Unlock and select your runner. Coins are earned in every run.", time);

    // wallet
    panel({1016.0f, 38.0f, 200.0f, 46.0f}, Pal::Gold, 0.66f, 0.42f, 0.5f);
    drawCoinIcon({1042.0f, 61.0f}, 11.0f, time);
    textRight(a.Heading(), FormatInt(save.totalCoins), 1198.0f, 47.0f, 24.0f, Pal::Gold, 0.8f);

    const auto& chars = Characters();
    const float cw = 278.0f, gap = 20.0f, cardY = 130.0f, chh = 456.0f;
    const float x0 = (SCREEN_W - (CHARACTER_COUNT * cw + (CHARACTER_COUNT - 1) * gap)) * 0.5f;

    for (int i = 0; i < CHARACTER_COUNT; ++i) {
        const CharacterDef& ch = chars[static_cast<size_t>(i)];
        const bool unlocked = save.unlockedChars[static_cast<size_t>(i)];
        const bool selected = save.selectedCharacter == i;
        const float x = x0 + i * (cw + gap);
        const float cx = x + cw * 0.5f;
        const Color accent = unlocked ? ch.primary : Mix(ch.primary, Pal::Dim, 0.62f);

        if (selected) glow({x - 10.0f, cardY - 10.0f, cw + 20.0f, chh + 20.0f}, ch.primary, 0.30f);
        panel({x, cardY, cw, chh}, accent, unlocked ? 0.90f : 0.74f, selected ? 0.95f : 0.36f);

        // stage
        const Vector2 stage{cx, cardY + 156.0f};
        DrawCircleV(stage, 96.0f, A(Mix(accent, Pal::Ink, 0.78f), 0.55f));
        DrawCircleLinesV(stage, 96.0f, A(accent, 0.28f));
        DrawCircleLinesV(stage, 82.0f, A(accent, 0.12f));
        DrawRing(stage, 104.0f, 107.0f, -70.0f + time * 26.0f, 20.0f + time * 26.0f, 20, A(accent, 0.55f));
        DrawGlowTex(a, {cx - 120.0f, cardY + 60.0f, 240.0f, 240.0f}, accent, unlocked ? 0.16f : 0.06f);

        const Vector2 feet{cx, cardY + 252.0f};
        DrawEllipse(static_cast<int>(cx), static_cast<int>(feet.y + 3.0f), 76.0f, 14.0f, A(accent, 0.16f));
        DrawEllipseLines(static_cast<int>(cx), static_cast<int>(feet.y + 3.0f), 78.0f, 15.0f, A(accent, 0.55f));
        DrawRunnerPreview(a, i, feet, 1.32f, time, 0.0f, unlocked ? 1.0f : 0.22f);

        if (!unlocked) {
            DrawPadlock({cx, cardY + 168.0f}, 1.25f, A(Pal::Muted, 0.95f));
        }

        // labels
        textCentered(a.DisplayBold(), ch.name, cx, cardY + 282.0f, 27.0f, unlocked ? Pal::White : Mix(Pal::White, Pal::Dim, 0.4f), 2.0f);
        textCentered(a.SemiBold(), Uppercase(ch.title), cx, cardY + 318.0f, 16.0f, accent, 1.8f);
        DrawRectangleRec({x + 34.0f, cardY + 346.0f, cw - 68.0f, 1.0f}, Color{120, 150, 220, 40});
        textCentered(a.Body(), ch.perk, cx, cardY + 354.0f, 16.5f, Pal::Muted, 0.5f);

        // action button
        const Rectangle br{x + 22.0f, cardY + 396.0f, cw - 44.0f, 44.0f};
        bool clicked = false;
        if (selected) {
            clicked = button(210 + i, br, "SELECTED", accent, false, time, false, 20.0f);
        } else if (unlocked) {
            clicked = button(210 + i, br, "SELECT", accent, false, time, true, 20.0f);
        } else {
            const bool afford = save.totalCoins >= ch.cost;
            const std::string lbl = "UNLOCK  " + FormatInt(ch.cost);
            clicked = button(200 + i, br, lbl, ch.primary, afford, time, afford, 20.0f);
            if (!afford) {
                textCentered(a.SemiBold(), "NEED " + FormatInt(ch.cost - save.totalCoins) + " MORE COINS", cx,
                             cardY + 380.0f - 12.0f, 13.5f, A(Pal::Red, 0.85f), 1.0f);
            }
        }
        if (clicked) {
            res.action = unlocked ? UiAction::SelectCharacter : UiAction::UnlockCharacter;
            res.index = i;
        }
    }

    // footer row
    UiResult back = backButton(230, time, 622.0f);
    if (back.any()) res = back;
    textCentered(a.Body(), "Every runner shares the same abilities. Pick the silhouette that fits your style.", SCREEN_W * 0.5f,
                 638.0f, 17.0f, Pal::Muted, 0.6f);
    return res;
}

// ---------------------------------------------------------------------------------------------------------------
// Daily missions
// ---------------------------------------------------------------------------------------------------------------

UiResult UIManager::drawMissions(SaveData& save, float time) {
    UiResult res;
    const AssetManager& a = *assets_;
    drawBackdrop(time);
    drawScreenTitle("DAILY MISSIONS", "Three fresh objectives every day. Progress from every run counts.", time);

    panel({1016.0f, 38.0f, 200.0f, 46.0f}, Pal::Gold, 0.66f, 0.42f, 0.5f);
    drawCoinIcon({1042.0f, 61.0f}, 11.0f, time);
    textRight(a.Heading(), FormatInt(save.totalCoins), 1198.0f, 47.0f, 24.0f, Pal::Gold, 0.8f);

    for (int i = 0; i < MISSION_COUNT; ++i) {
        const MissionState& m = save.missions[static_cast<size_t>(i)];
        if (m.templateId < 0) continue;
        const MissionTemplate& tpl = MissionTemplates()[static_cast<size_t>(m.templateId)];
        const bool complete = m.progress >= m.goal && m.goal > 0;
        const float y = 140.0f + i * 134.0f;
        const Rectangle card{88.0f, y, 1104.0f, 116.0f};
        const Color accent = m.claimed ? Pal::Dim : (complete ? Pal::Gold : Pal::Cyan);
        panel(card, accent, 0.90f, complete && !m.claimed ? 0.8f : 0.36f, 0.16f);

        // index badge
        const Vector2 bc{140.0f, y + 58.0f};
        DrawCircleV(bc, 31.0f, Color{12, 18, 44, 255});
        DrawCircleLinesV(bc, 31.0f, A(accent, 0.7f));
        DrawCircleV(bc, 25.0f, A(accent, 0.14f));
        char num[8];
        std::snprintf(num, sizeof(num), "%02d", i + 1);
        const Vector2 nm = MeasureTextEx(a.DisplayBold(), num, 24.0f, 1.0f);
        DrawTextEx(a.DisplayBold(), num, {bc.x - nm.x * 0.5f, bc.y - nm.y * 0.5f - 1.0f}, 24.0f, 1.0f,
                   complete ? accent : Pal::White);

        text(a.Heading(), tpl.name, {190.0f, y + 14.0f}, 26.0f, m.claimed ? Pal::Muted : Pal::White, 1.6f);
        const std::string desc = ReplaceN(tpl.desc, m.goal);
        text(a.Body(), desc, {190.0f, y + 47.0f}, 19.0f, Pal::Muted, 0.6f);

        const Rectangle bar{190.0f, y + 82.0f, 520.0f, 12.0f};
        accentBar(bar, complete ? Pal::Gold : Pal::Cyan, m.goal > 0 ? static_cast<float>(m.progress) / m.goal : 0.0f);
        const std::string prog = FormatInt(std::min(m.progress, m.goal)) + " / " + FormatInt(m.goal);
        text(a.SemiBold(), prog, {bar.x + bar.width + 14.0f, y + 75.0f}, 20.0f,
             complete ? Pal::Gold : Pal::White, 0.8f);

        // reward chip
        const Rectangle rew{846.0f, y + 38.0f, 96.0f, 40.0f};
        DrawRectangleRounded(rew, 0.5f, 10, Color{26, 24, 48, 220});
        DrawRectangleRoundedLinesEx(rew, 0.5f, 10, 1.2f, A(Pal::Gold, 0.4f));
        drawCoinIcon({rew.x + 20.0f, rew.y + 20.0f}, 8.0f, time);
        text(a.SemiBold(), "+" + std::to_string(m.reward), {rew.x + 38.0f, rew.y + 7.0f}, 20.0f, Pal::Gold, 0.5f);

        // claim / state button
        const Rectangle br{958.0f, y + 32.0f, 204.0f, 52.0f};
        bool clicked = false;
        if (m.claimed) {
            clicked = button(300 + i, br, "CLAIMED", Pal::Dim, false, time, false, 20.0f);
        } else if (complete) {
            clicked = button(300 + i, br, "CLAIM  +" + std::to_string(m.reward), Pal::Gold, true, time, true, 21.0f);
        } else {
            clicked = button(300 + i, br, "IN PROGRESS", Pal::Dim, false, time, false, 19.0f);
        }
        if (clicked && complete && !m.claimed) {
            res.action = UiAction::ClaimMission;
            res.index = i;
        }
    }

    UiResult back = backButton(310, time, 622.0f);
    if (back.any()) res = back;
    textCentered(a.Body(), "Missions refresh at local midnight. Unclaimed rewards stay available all day.", SCREEN_W * 0.5f,
                 638.0f, 17.0f, Pal::Muted, 0.6f);
    return res;
}

} // namespace rr
