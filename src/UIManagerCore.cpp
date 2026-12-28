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

const Color kInk{6, 9, 22, 255};
const Color kShadowAccent{255, 84, 150, 255};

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

void DrawInRect(const Font& f, const std::string& s, Rectangle r, float size, float spacing, Color color,
                bool shadow = false) {
    const Vector2 m = MeasureTextEx(f, s.c_str(), size, spacing);
    const Vector2 p{r.x + (r.width - m.x) * 0.5f, r.y + (r.height - m.y) * 0.5f - 1.0f};
    if (shadow) DrawTextEx(f, s.c_str(), {p.x + 2.0f, p.y + 3.0f}, size, spacing, Color{0, 0, 0, 150});
    DrawTextEx(f, s.c_str(), p, size, spacing, color);
}

} // namespace

UIManager::UIManager() {
    toasts_.clear();
}

void UIManager::beginFrame(const AssetManager& assets, AudioManager& audio, Vector2 pointer, bool mouseDown,
                           bool mousePressed) {
    assets_ = &assets;
    audio_ = &audio;
    pointer_ = pointer;
    mouseDown_ = mouseDown;
    mousePressed_ = mousePressed;
    frameHover_ = -2;
    if (!mouseDown_) activeSlider_ = -1;
}

void UIManager::endFrame(float dt) {
    dt = ClampT(dt, 0.0f, 0.1f);
    screenTime_ += dt;
    if (frameHover_ != lastHover_) {
        if (frameHover_ >= 0 && audio_) audio_->play(Sfx::Hover);
        lastHover_ = frameHover_;
    }
    if (frameHover_ >= 0) SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
    else SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    for (auto& t : toasts_) t.life -= dt;
    while (!toasts_.empty() && toasts_.front().life <= 0.0f) toasts_.pop_front();
    selectionFlash_ = std::max(0.0f, selectionFlash_ - dt * 2.4f);
}

void UIManager::beginScreen(ScreenId screen) {
    screen_ = screen;
    screenTime_ = 0.0f;
    hoverAnim_.clear();
    activeSlider_ = -1;
    lastHover_ = -2;
    frameHover_ = -2;
}

void UIManager::pushToast(const std::string& title, const std::string& subtitle, Color color, float life) {
    Toast t;
    t.title = title;
    t.subtitle = subtitle;
    t.color = color;
    t.life = t.maxLife = life;
    toasts_.push_back(t);
    while (toasts_.size() > 4) toasts_.pop_front();
}

void UIManager::drawToasts() {
    if (!assets_ || toasts_.empty()) return;
    const float top = (screen_ == ScreenId::Playing) ? 134.0f : 24.0f;
    const float w = 372.0f, h = 68.0f;
    int i = 0;
    for (const auto& t : toasts_) {
        const float age = t.maxLife - t.life;
        const float in = EaseOutCubic(Clamp01(age / 0.28f));
        const float out = Clamp01(t.life / 0.45f);
        const float alpha = Clamp01(age / 0.12f) * out;
        const float x = SCREEN_W - 22.0f - w + (1.0f - in) * 400.0f;
        const float y = top + i * (h + 10.0f);
        DrawGlowTex(*assets_, {x - 30, y - 20, w + 60, h + 40}, t.color, 0.16f * alpha);
        DrawRectangleRounded({x + 2, y + 5, w, h}, 0.18f, 10, A({0, 0, 0, 150}, alpha));
        DrawRectangleRounded({x, y, w, h}, 0.18f, 10, A({9, 13, 34, 242}, alpha));
        DrawRectangleRoundedLinesEx({x, y, w, h}, 0.18f, 10, 1.5f, A(t.color, 0.72f * alpha));
        DrawRectangleRounded({x, y + 8, 6, h - 16}, 0.8f, 6, A(t.color, alpha));
        DrawGlowTex(*assets_, {x - 26, y + 4, 80, 60}, t.color, 0.35f * alpha);
        DrawCircleV({x + 34, y + h * 0.5f}, 6.0f, A(t.color, alpha));
        text(assets_->SemiBold(), t.title, {x + 52, y + 9}, 21, A(Pal::White, alpha), 1.0f, false);
        text(assets_->Body(), t.subtitle, {x + 52, y + 36}, 17, A(Pal::Muted, alpha), 0.4f, false);
        ++i;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Text helpers
// ---------------------------------------------------------------------------------------------------------------

float UIManager::textW(const Font& f, const std::string& s, float size, float spacing) const {
    return MeasureTextEx(f, s.c_str(), size, spacing).x;
}

void UIManager::text(const Font& f, const std::string& s, Vector2 pos, float size, Color color, float spacing,
                     bool shadow) {
    if (shadow) DrawTextEx(f, s.c_str(), {pos.x + 2.0f, pos.y + 3.0f}, size, spacing, Color{0, 0, 0, 170});
    DrawTextEx(f, s.c_str(), pos, size, spacing, color);
}

void UIManager::textCentered(const Font& f, const std::string& s, float cx, float y, float size, Color color,
                             float spacing, bool shadow) {
    const float w = textW(f, s, size, spacing);
    text(f, s, {cx - w * 0.5f, y}, size, color, spacing, shadow);
}

void UIManager::textRight(const Font& f, const std::string& s, float rx, float y, float size, Color color,
                          float spacing, bool shadow) {
    const float w = textW(f, s, size, spacing);
    text(f, s, {rx - w, y}, size, color, spacing, shadow);
}

// ---------------------------------------------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------------------------------------------

void UIManager::glow(Rectangle r, Color color, float alpha) {
    if (!assets_) return;
    DrawGlowTex(*assets_, r, color, alpha);
}

void UIManager::panel(Rectangle r, Color accent, float bgAlpha, float borderAlpha, float roundness) {
    glow({r.x - 26.0f, r.y - 26.0f, r.width + 52.0f, r.height + 52.0f}, accent, 0.055f * (0.4f + borderAlpha));
    DrawRectangleRounded({r.x + 2.0f, r.y + 8.0f, r.width, r.height}, roundness, 12, Color{0, 0, 0, 110});
    DrawRectangleRounded(r, roundness, 12, A({9, 13, 34, 255}, bgAlpha));
    // subtle top wash + left accent rule
    if (bgAlpha > 0.6f) {
        DrawRectangleRounded({r.x + 2.0f, r.y + 2.0f, r.width - 4.0f, 40.0f}, roundness, 12, A(accent, 0.06f));
    }
    DrawRectangleRoundedLinesEx(r, roundness, 12, 1.5f, A(accent, borderAlpha));
    DrawRectangleRec({r.x + 18.0f, r.y - 1.0f, 54.0f, 3.0f}, A(accent, 0.95f));
    DrawRectangleRec({r.x + r.width - 72.0f, r.y + r.height - 2.0f, 54.0f, 3.0f}, A(accent, 0.95f));
}

void UIManager::accentBar(Rectangle r, Color color, float progress) {
    const float p = Clamp01(progress);
    DrawRectangleRounded(r, 0.9f, 8, Color{22, 30, 60, 255});
    if (p > 0.002f) {
        const float w = std::max(r.height * 0.6f, r.width * p);
        DrawRectangleRounded({r.x, r.y, w, r.height}, 0.9f, 8, color);
        DrawRectangleRec({r.x + 3.0f, r.y + 1.0f, std::max(0.0f, w - 6.0f), std::max(1.0f, r.height * 0.32f)},
                         A(Color{255, 255, 255, 255}, 0.25f));
    }
    DrawRectangleRoundedLinesEx(r, 0.9f, 8, 1.0f, A(color, 0.35f));
}

void UIManager::drawBackdropDim(float alpha) {
    DrawRectangleRec({0, 0, static_cast<float>(SCREEN_W), static_cast<float>(SCREEN_H)}, A({3, 4, 14, 255}, alpha));
}

void UIManager::drawBackdrop(float time) const {
    const AssetManager& a = *assets_;
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, Color{5, 7, 22, 196}, Color{3, 4, 13, 232});
    // faint decorative grid glow
    const float off = std::fmod(time * 14.0f, 64.0f);
    for (int x = -64; x < SCREEN_W + 64; x += 64) {
        DrawLineEx({x + off, 0}, {x + off, static_cast<float>(SCREEN_H)}, 1.0f, Color{120, 170, 255, 9});
    }
    for (int y = 0; y < SCREEN_H; y += 64) {
        DrawLineEx({0, static_cast<float>(y)}, {static_cast<float>(SCREEN_W), static_cast<float>(y)}, 1.0f,
                   Color{120, 170, 255, 8});
    }
    DrawGlowTex(a, {-300.0f, -420.0f, 1100.0f, 900.0f}, Pal::Cyan, 0.10f);
    DrawGlowTex(a, {SCREEN_W - 640.0f, SCREEN_H - 520.0f, 1100.0f, 900.0f}, Pal::Magenta, 0.07f);
    DrawRectangleGradientV(0, 0, SCREEN_W, 96, Color{3, 5, 16, 185}, Color{3, 5, 16, 0});
    DrawRectangleGradientV(0, SCREEN_H - 96, SCREEN_W, 96, Color{3, 5, 16, 0}, Color{3, 5, 16, 195});
}

void UIManager::drawScreenTitle(const std::string& title, const std::string& subtitle, float time) {
    const AssetManager& a = *assets_;
    const float t = screenTime_;
    const float slide = (1.0f - EaseOutCubic(Clamp01(t / 0.35f))) * -28.0f;
    DrawRectangleRec({64.0f + slide, 44.0f, 5.0f, 54.0f}, Pal::Cyan);
    glow({54.0f + slide, 34.0f, 80.0f, 74.0f}, Pal::Cyan, 0.35f);
    text(a.DisplayBold(), title, {84.0f + slide, 34.0f}, 44.0f, Pal::White, 3.0f, true);
    text(a.SemiBold(), subtitle, {86.0f + slide, 88.0f}, 19.0f, Pal::Muted, 1.0f, false);
    DrawRectangleGradientH(64, 124, SCREEN_W - 128, 2, A(Pal::Cyan, 0.55f), A(Pal::Cyan, 0.0f));
    (void)time;
}

// ---------------------------------------------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------------------------------------------

bool UIManager::hit(Rectangle r) const {
    return CheckCollisionPointRec(pointer_, r);
}

float UIManager::keyCap(const std::string& key, Vector2 pos, Color accent, float size) {
    const Font& f = assets_->SemiBold();
    const float tw = textW(f, key, size, 0.8f);
    const float w = std::max(size * 1.5f, tw + size * 0.8f);
    const float h = size * 1.55f;
    DrawRectangleRounded({pos.x, pos.y + 2.0f, w, h}, 0.28f, 8, Color{0, 0, 0, 130});
    DrawRectangleRounded({pos.x, pos.y, w, h}, 0.28f, 8, Color{15, 23, 52, 255});
    DrawRectangleRoundedLinesEx({pos.x, pos.y, w, h}, 0.28f, 8, 1.6f, A(accent, 0.82f));
    const Vector2 m = MeasureTextEx(f, key.c_str(), size, 0.8f);
    DrawTextEx(f, key.c_str(), {pos.x + (w - m.x) * 0.5f, pos.y + (h - m.y) * 0.5f - 1.0f}, size, 0.8f, Pal::White);
    return w;
}

float UIManager::drawCoinIcon(Vector2 c, float r, float time) const {
    const float spin = 0.35f + 0.65f * std::fabs(std::cos(time * 2.6f));
    DrawGlowTex(*assets_, {c.x - r * 2.2f, c.y - r * 2.2f, r * 4.4f, r * 4.4f}, Pal::Gold, 0.42f);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), r * spin, r, Color{112, 62, 14, 255});
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - 1.0f), r * 0.84f * spin, r * 0.84f, Pal::Gold);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - 1.0f), r * 0.48f * spin, r * 0.48f, Color{255, 245, 190, 255});
    return r * 2.0f;
}

bool UIManager::button(int id, Rectangle r, const std::string& label, Color accent, bool primary, float time,
                       bool enabled, float fontSize, bool highlighted) {
    const AssetManager& a = *assets_;
    const bool overPointer = enabled && hit(r);
    const bool over = enabled && (overPointer || highlighted);
    if (overPointer) frameHover_ = id;
    float& ha = hoverAnim_[id];
    ha = ClampT(ha + (over ? 0.2f : -0.2f), 0.0f, 1.0f);
    const float pulse = 0.5f + 0.5f * std::sin(time * 4.0f + id * 0.7f);

    if (primary) {
        const Color fill = enabled ? Mix(accent, Color{255, 255, 255, 255}, 0.04f + 0.22f * ha)
                                   : Color{48, 56, 82, 255};
        if (enabled) {
            glow({r.x - 12.0f - 8.0f * ha, r.y - 10.0f - 5.0f * ha, r.width + 24.0f + 16.0f * ha,
                  r.height + 20.0f + 10.0f * ha},
                 accent, 0.14f + 0.30f * ha + 0.05f * pulse);
        }
        DrawRectangleRounded({r.x, r.y + 5.0f, r.width, r.height}, 0.24f, 10, Color{0, 0, 0, 110});
        DrawRectangleRounded(r, 0.24f, 10, fill);
        DrawRectangleRounded({r.x + 4.0f, r.y + 3.0f, r.width - 8.0f, r.height * 0.42f}, 0.24f, 10,
                             Color{255, 255, 255, 34});
        DrawRectangleRoundedLinesEx(r, 0.24f, 10, 2.0f, A(Mix(accent, Color{255, 255, 255, 255}, 0.45f), enabled ? 0.95f : 0.3f));
        const Color tc = enabled ? Color{6, 10, 26, 255} : Color{150, 160, 190, 255};
        DrawInRect(a.Heading(), label, r, fontSize, 1.4f, tc, false);
    } else {
        const Color base{13, 21, 50, 235};
        const Color fill = enabled ? Mix(base, Mix(accent, Color{18, 28, 66, 255}, 0.55f), 0.18f + 0.62f * ha)
                                   : Color{18, 22, 40, 200};
        DrawRectangleRounded({r.x, r.y + 4.0f, r.width, r.height}, 0.24f, 10, Color{0, 0, 0, 100});
        DrawRectangleRounded(r, 0.24f, 10, fill);
        if (enabled && ha > 0.01f) {
            glow({r.x - 8.0f, r.y - 8.0f, r.width + 16.0f, r.height + 16.0f}, accent, 0.20f * ha);
        }
        DrawRectangleRoundedLinesEx(r, 0.24f, 10, 1.5f + 0.9f * ha, A(accent, enabled ? 0.5f + 0.45f * ha : 0.2f));
        DrawRectangleRounded({r.x + 2.0f, r.y + 9.0f, 5.0f, r.height - 18.0f}, 0.9f, 6,
                             A(enabled ? accent : Pal::Dim, 0.95f));
        const Color tc = enabled ? Mix(Pal::White, Color{255, 255, 255, 255}, ha * 0.4f) : Color{120, 132, 165, 255};
        DrawInRect(a.SemiBold(), label, {r.x + 8.0f, r.y, r.width - 8.0f, r.height}, fontSize, 1.1f, tc, false);
    }
    if (overPointer && mousePressed_) {
        if (audio_) audio_->play(Sfx::Click);
        return true;
    }
    return false;
}

bool UIManager::slider(int id, Rectangle r, const std::string& label, float& value, Color accent, const char* suffix) {
    const AssetManager& a = *assets_;
    const float cy = r.y + r.height * 0.5f;
    const Rectangle track{r.x + 250.0f, cy - 5.0f, r.width - 336.0f, 10.0f};
    const Rectangle hitR{r.x + 236.0f, cy - 21.0f, r.width - 292.0f, 42.0f};
    const bool overTrack = hit(hitR);
    if (overTrack) frameHover_ = id;
    if (overTrack && mousePressed_) {
        activeSlider_ = id;
        if (audio_) audio_->play(Sfx::Click);
    }
    bool changed = false;
    if (activeSlider_ == id && mouseDown_) {
        const float nv = Clamp01((pointer_.x - track.x) / track.width);
        if (std::fabs(nv - value) > 0.0005f) { value = nv; changed = true; }
    }
    const bool active = activeSlider_ == id || overTrack;
    text(a.SemiBold(), label, {r.x + 10.0f, cy - 15.0f}, 23.0f, Pal::White, 0.9f);
    DrawRectangleRounded(track, 1.0f, 8, Color{24, 32, 64, 255});
    if (active) glow({track.x - 26.0f, track.y - 20.0f, track.width + 52.0f, 50.0f}, accent, 0.16f);
    const float fillW = std::max(track.height, track.width * Clamp01(value));
    DrawRectangleRounded({track.x, track.y, fillW, track.height}, 1.0f, 8, accent);
    // tick marks
    for (int i = 1; i < 4; ++i) {
        const float tx = track.x + track.width * (i * 0.25f);
        DrawRectangleRec({tx - 1.0f, track.y, 2.0f, track.height}, Color{6, 10, 26, 120});
    }
    const float kx = track.x + track.width * Clamp01(value);
    DrawCircleV({kx, cy}, 12.0f, Color{8, 12, 30, 255});
    DrawCircleV({kx, cy}, 8.5f, Mix(accent, Color{255, 255, 255, 255}, active ? 0.35f : 0.1f));
    DrawCircleV({kx - 2.0f, cy - 2.0f}, 2.6f, A(Color{255, 255, 255, 255}, 0.8f));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d%s", static_cast<int>(std::lround(Clamp01(value) * 100.0f)), suffix);
    textRight(a.SemiBold(), buf, r.x + r.width - 14.0f, cy - 14.0f, 22.0f, Mix(Pal::White, accent, 0.5f), 0.6f);
    return changed;
}

bool UIManager::toggle(int id, Rectangle r, const std::string& label, bool& value, Color accent) {
    const AssetManager& a = *assets_;
    const float cy = r.y + r.height * 0.5f;
    const Rectangle tr{r.x + r.width - 96.0f, cy - 15.0f, 64.0f, 30.0f};
    const Rectangle hitR{r.x + r.width - 230.0f, r.y, 240.0f, r.height};
    const bool over = hit(hitR);
    if (over) frameHover_ = id;
    bool changed = false;
    if (over && mousePressed_) { value = !value; changed = true; if (audio_) audio_->play(Sfx::Click); }
    text(a.SemiBold(), label, {r.x + 10.0f, cy - 15.0f}, 23.0f, Pal::White, 0.9f);
    textRight(a.SemiBold(), value ? "ON" : "OFF", tr.x - 14.0f, cy - 13.0f, 20.0f,
              value ? accent : Pal::Dim, 0.8f);
    if (over) glow({tr.x - 18.0f, tr.y - 14.0f, tr.width + 36.0f, tr.height + 28.0f}, accent, 0.22f);
    DrawRectangleRounded(tr, 1.0f, 12, value ? Mix(accent, Color{10, 16, 38, 255}, 0.1f) : Color{26, 34, 66, 255});
    DrawRectangleRoundedLinesEx(tr, 1.0f, 12, 1.6f, A(value ? Color{255, 255, 255, 255} : Pal::Dim, 0.55f));
    const float kx = value ? tr.x + tr.width - 15.0f : tr.x + 15.0f;
    DrawCircleV({kx, cy}, 11.0f, value ? Color{8, 12, 28, 255} : Color{146, 160, 194, 255});
    if (value) DrawCircleV({kx - 2.5f, cy - 2.5f}, 3.0f, A(Color{255, 255, 255, 255}, 0.5f));
    return changed;
}

UiResult UIManager::backButton(int id, float time, float y) {
    UiResult res;
    const Rectangle r{64.0f, y, 172.0f, 46.0f};
    if (button(id, r, "<  BACK", Pal::Cyan, false, time, true, 22.0f)) res.action = UiAction::Back;
    // ESC hint next to the button
    keyCap("ESC", {r.x + r.width + 14.0f, r.y + 10.0f}, Pal::Dim, 16.0f);
    return res;
}

} // namespace rr
