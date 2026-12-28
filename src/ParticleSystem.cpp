#include "ParticleSystem.h"
#include "Utils.h"
#include <cmath>

namespace rr {

ParticleSystem::ParticleSystem() {
    particles_.resize(900);
}

void ParticleSystem::reset() {
    for (auto& p : particles_) p.active = false;
    for (auto& t : texts_) t.active = false;
    cursor_ = 0;
    textCursor_ = 0;
    activeCount_ = 0;
    activeTextCount_ = 0;
}

Particle& ParticleSystem::acquire() {
    const size_t n = particles_.size();
    for (size_t i = 0; i < n; ++i) {
        size_t idx = (cursor_ + i) % n;
        if (!particles_[idx].active) {
            cursor_ = (idx + 1) % n;
            particles_[idx] = Particle{};
            particles_[idx].active = true;
            ++activeCount_;
            return particles_[idx];
        }
    }
    // Pool exhausted: recycle the oldest cursor slot instead of allocating.
    size_t idx = cursor_ % n;
    cursor_ = (cursor_ + 1) % n;
    particles_[idx] = Particle{};
    particles_[idx].active = true;
    return particles_[idx];
}

FloatingText& ParticleSystem::acquireText() {
    for (size_t i = 0; i < texts_.size(); ++i) {
        size_t idx = (textCursor_ + i) % texts_.size();
        if (!texts_[idx].active) {
            textCursor_ = (idx + 1) % texts_.size();
            texts_[idx] = FloatingText{};
            texts_[idx].active = true;
            ++activeTextCount_;
            return texts_[idx];
        }
    }
    size_t idx = textCursor_ % texts_.size();
    textCursor_ = (textCursor_ + 1) % texts_.size();
    texts_[idx] = FloatingText{};
    texts_[idx].active = true;
    return texts_[idx];
}

void ParticleSystem::update(float dt) {
    activeCount_ = 0;
    for (auto& p : particles_) {
        if (!p.active) continue;
        p.life -= dt;
        if (p.life <= 0.0f) { p.active = false; continue; }
        if (p.drag > 0.0f) {
            const float k = std::exp(-p.drag * dt);
            p.vel.x *= k;
            p.vel.y *= k;
        }
        p.vel.y += p.gravity * dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.rotation += p.rotSpeed * dt;
        ++activeCount_;
    }
    activeTextCount_ = 0;
    for (auto& t : texts_) {
        if (!t.active) continue;
        t.life -= dt;
        if (t.life <= 0.0f) { t.active = false; continue; }
        t.pos.y += t.velY * dt;
        t.velY *= std::exp(-1.8f * dt);
        ++activeTextCount_;
    }
}

void ParticleSystem::emitBurst(Vector2 pos, int count, Color color, float speedMin, float speedMax, float lifeMin,
                               float lifeMax, float size, float gravity, ParticleTex tex, float drag,
                               float spreadDownBias, bool front, float rotSpeed) {
    for (int i = 0; i < count; ++i) {
        Particle& p = acquire();
        const float ang = static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f * PI;
        const float sp = Lerp(speedMin, speedMax, static_cast<float>(rand()) / static_cast<float>(RAND_MAX));
        p.pos = pos;
        p.vel = {std::cos(ang) * sp, std::sin(ang) * sp - (1.0f - spreadDownBias) * sp * 0.5f};
        p.maxLife = Lerp(lifeMin, lifeMax, static_cast<float>(rand()) / static_cast<float>(RAND_MAX));
        p.life = p.maxLife;
        p.size = size * Lerp(0.6f, 1.25f, static_cast<float>(rand()) / static_cast<float>(RAND_MAX));
        p.endSize = 0.0f;
        p.rotation = ang;
        p.rotSpeed = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5f) * 2.0f * rotSpeed;
        p.drag = drag;
        p.gravity = gravity;
        p.color = color;
        p.tex = tex;
        p.additive = true;
        p.front = front;
        ++emittedTotal_;
    }
}

void ParticleSystem::emitDirectional(Vector2 pos, Vector2 dir, int count, Color color, float speedMin, float speedMax,
                                     float lifeMin, float lifeMax, float size, float cone, ParticleTex tex,
                                     bool front) {
    const float base = std::atan2(dir.y, dir.x);
    for (int i = 0; i < count; ++i) {
        Particle& p = acquire();
        const float r1 = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
        const float r2 = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
        const float ang = base + (r1 - 0.5f) * cone;
        const float sp = Lerp(speedMin, speedMax, r2);
        p.pos = pos;
        p.vel = {std::cos(ang) * sp, std::sin(ang) * sp};
        p.maxLife = Lerp(lifeMin, lifeMax, static_cast<float>(rand()) / static_cast<float>(RAND_MAX));
        p.life = p.maxLife;
        p.size = size * Lerp(0.7f, 1.2f, r2);
        p.endSize = p.size * 0.15f;
        p.rotation = ang;
        p.drag = 1.2f;
        p.color = color;
        p.tex = tex;
        p.additive = true;
        p.front = front;
        ++emittedTotal_;
    }
}

void ParticleSystem::emitRing(Vector2 pos, Color color, float startSize, float endSize, float life, bool front) {
    Particle& p = acquire();
    p.pos = pos;
    p.vel = {0, 0};
    p.life = p.maxLife = life;
    p.size = startSize;
    p.endSize = endSize;
    p.color = color;
    p.tex = ParticleTex::Ring;
    p.additive = true;
    p.front = front;
    p.rotation = static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 6.28f;
    ++emittedTotal_;
}

void ParticleSystem::emitCoinBurst(Vector2 pos, Color color, int count) {
    emitRing(pos, color, 10.0f, 62.0f, 0.28f, false);
    for (int i = 0; i < count; ++i) {
        Particle& p = acquire();
        const float ang = -PI * 0.5f + (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5f) * 2.2f;
        const float sp = 70.0f + static_cast<float>(rand() % 140);
        p.pos = pos;
        p.vel = {std::cos(ang) * sp + 60.0f, std::sin(ang) * sp};
        p.life = p.maxLife = 0.28f + static_cast<float>(rand() % 22) * 0.01f;
        p.size = 9.0f + static_cast<float>(rand() % 6);
        p.endSize = 0.0f;
        p.rotation = ang;
        p.drag = 2.4f;
        p.gravity = 180.0f;
        p.color = color;
        p.tex = ParticleTex::Spark;
        p.front = false;
        ++emittedTotal_;
    }
}

void ParticleSystem::emitShiftBurst(Vector2 pos, Color colors[2], int count) {
    for (int i = 0; i < count; ++i) {
        Particle& p = acquire();
        const float ang = static_cast<float>(rand()) / static_cast<float>(RAND_MAX) * 2.0f * PI;
        const float sp = 120.0f + static_cast<float>(rand() % 520);
        p.pos = pos;
        p.vel = {std::cos(ang) * sp, std::sin(ang) * sp};
        p.life = p.maxLife = 0.35f + static_cast<float>(rand() % 50) * 0.012f;
        p.size = 7.0f + static_cast<float>(rand() % 26);
        p.endSize = 0.0f;
        p.rotation = ang;
        p.drag = 2.0f;
        p.color = colors[i % 2];
        p.tex = (i % 4 == 0) ? ParticleTex::Spark : ((i % 3 == 0) ? ParticleTex::Streak : ParticleTex::Glow);
        p.front = (i % 3 == 0);
        ++emittedTotal_;
    }
    emitRing(pos, colors[0], 30.0f, 360.0f, 0.48f, true);
    emitRing(pos, colors[1], 10.0f, 230.0f, 0.38f, false);
}

void ParticleSystem::emitTrail(Vector2 pos, Color color, float size, float life) {
    Particle& p = acquire();
    p.pos = pos;
    p.vel = {-90.0f - static_cast<float>(rand() % 90), -20.0f + static_cast<float>(rand() % 40)};
    p.life = p.maxLife = life * Lerp(0.7f, 1.25f, static_cast<float>(rand()) / static_cast<float>(RAND_MAX));
    p.size = size * Lerp(0.6f, 1.1f, static_cast<float>(rand()) / static_cast<float>(RAND_MAX));
    p.endSize = 0.0f;
    p.drag = 2.5f;
    p.color = color;
    p.tex = ParticleTex::Glow;
    p.front = false;
    ++emittedTotal_;
}

void ParticleSystem::emitSpeedLines(Color color, int count) {
    for (int i = 0; i < count; ++i) {
        Particle& p = acquire();
        p.pos = {SCREEN_W + 120.0f + static_cast<float>(rand() % 260), 380.0f + static_cast<float>(rand() % 300)};
        p.vel = {-1800.0f - static_cast<float>(rand() % 700), 0.0f};
        p.life = p.maxLife = 0.35f + static_cast<float>(rand() % 30) * 0.01f;
        p.size = 130.0f + static_cast<float>(rand() % 160);
        p.endSize = p.size * 0.5f;
        p.color = color;
        p.tex = ParticleTex::Streak;
        p.front = true;
        ++emittedTotal_;
    }
}

void ParticleSystem::addFloatText(Vector2 pos, const std::string& text, Color color, float size, float life, bool bold) {
    FloatingText& t = acquireText();
    t.pos = pos;
    t.velY = -64.0f;
    t.life = t.maxLife = life;
    t.size = size;
    t.text = text;
    t.color = color;
    t.bold = bold;
}

const Texture2D& ParticleSystem::textureFor(const AssetManager& assets, ParticleTex tex) const {
    switch (tex) {
        case ParticleTex::Spark: return assets.Spark();
        case ParticleTex::Ring: return assets.Ring();
        case ParticleTex::Streak: return assets.Streak();
        case ParticleTex::Mote: return assets.Mote();
        case ParticleTex::Glow:
        default: return assets.Glow();
    }
}

void ParticleSystem::draw(const AssetManager& assets, bool frontPass) const {
    auto drawSet = [&](bool additive) {
        for (const auto& p : particles_) {
            if (!p.active || p.front != frontPass || p.additive != additive) continue;
            const float k = 1.0f - Clamp01(p.life / p.maxLife);
            const float alpha = std::pow(Clamp01(p.life / p.maxLife), p.fadePower);
            const float size = Lerp(p.size, p.endSize, k);
            const Texture2D& tex = textureFor(assets, p.tex);
            if (tex.id == 0 || size <= 0.1f) continue;
            const Rectangle src{0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)};
            const Rectangle dst{p.pos.x - size * 0.5f, p.pos.y - size * 0.5f, size, size};
            const Vector2 origin{size * 0.5f, size * 0.5f};
            Color c = p.color;
            c.a = static_cast<unsigned char>(Clamp01(c.a / 255.0f * alpha) * 255.0f);
            if (p.tex == ParticleTex::Streak) {
                // Streak texture is 16:1; scale height independently.
                Rectangle dst2{p.pos.x - size * 0.5f, p.pos.y - size * 0.05f, size, std::max(3.0f, size * 0.1f)};
                Vector2 origin2{size * 0.5f, std::max(3.0f, size * 0.1f) * 0.5f};
                DrawTexturePro(tex, src, dst2, origin2, p.rotation * RAD2DEG, c);
            } else {
                DrawTexturePro(tex, src, dst, origin, p.rotation * RAD2DEG, c);
            }
        }
    };
    drawSet(false);
    BeginBlendMode(BLEND_ADDITIVE);
    drawSet(true);
    EndBlendMode();
}

void ParticleSystem::drawTexts(const AssetManager& assets) const {
    for (const auto& t : texts_) {
        if (!t.active) continue;
        const float age = 1.0f - Clamp01(t.life / t.maxLife);
        const float pop = age < 0.18f ? EaseOutBack(age / 0.18f) : 1.0f;
        const float alpha = age > 0.68f ? 1.0f - (age - 0.68f) / 0.32f : 1.0f;
        const Font& font = t.bold ? assets.Heading() : assets.SemiBold();
        const float size = t.size * (0.72f + 0.28f * pop);
        const Vector2 sz = MeasureTextEx(font, t.text.c_str(), size, 1.0f);
        const Vector2 pos{t.pos.x - sz.x * 0.5f, t.pos.y - sz.y * 0.5f};
        Color c = t.color;
        Color shadow = ScaleColor(t.color, 0.25f);
        shadow.a = static_cast<unsigned char>(180 * alpha);
        Color main = c;
        main.a = static_cast<unsigned char>(c.a * alpha);
        for (int o = 0; o < 4; ++o) {
            static const int ox[4] = {-2, 2, 0, 0};
            static const int oy[4] = {0, 0, -2, 2};
            Color edge = {4, 6, 18, static_cast<unsigned char>(210 * alpha)};
            DrawTextEx(font, t.text.c_str(), {pos.x + ox[o], pos.y + oy[o] + 2.0f}, size, 1.0f, edge);
        }
        DrawTextEx(font, t.text.c_str(), {pos.x, pos.y + 2.0f}, size, 1.0f, shadow);
        DrawTextEx(font, t.text.c_str(), pos, size, 1.0f, main);
    }
}

} // namespace rr
