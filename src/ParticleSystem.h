#pragma once
#include "AssetManager.h"
#include <array>
#include <string>
#include <vector>

namespace rr {

enum class ParticleTex : int { Glow = 0, Spark = 1, Ring = 2, Streak = 3, Mote = 4 };

struct Particle {
    bool active = false;
    Vector2 pos{};
    Vector2 vel{};
    float life = 0.0f;
    float maxLife = 0.0f;
    float size = 16.0f;
    float endSize = 0.0f;
    float rotation = 0.0f;
    float rotSpeed = 0.0f;
    float drag = 0.0f;
    float gravity = 0.0f;
    float fadePower = 1.0f;
    Color color{255, 255, 255, 255};
    ParticleTex tex = ParticleTex::Glow;
    bool additive = true;
    bool front = true;
};

struct FloatingText {
    bool active = false;
    Vector2 pos{};
    float velY = -50.0f;
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 30.0f;
    std::string text;
    Color color{255, 255, 255, 255};
    bool bold = true;
};

struct ParticleSettings {
    int maxParticles = 900;
};

// Fixed-capacity pooled VFX system: particles, shockwave rings and floating score text.
class ParticleSystem {
public:
    ParticleSystem();

    void reset();
    void update(float dt);

    void emitBurst(Vector2 pos, int count, Color color, float speedMin, float speedMax, float lifeMin, float lifeMax,
                   float size, float gravity = 0.0f, ParticleTex tex = ParticleTex::Glow, float drag = 1.5f,
                   float spreadDownBias = 1.0f, bool front = true, float rotSpeed = 0.0f);
    void emitDirectional(Vector2 pos, Vector2 dir, int count, Color color, float speedMin, float speedMax,
                         float lifeMin, float lifeMax, float size, float cone, ParticleTex tex = ParticleTex::Streak,
                         bool front = true);
    void emitRing(Vector2 pos, Color color, float startSize, float endSize, float life, bool front = true);
    void emitCoinBurst(Vector2 pos, Color color, int count = 7);
    void emitShiftBurst(Vector2 pos, Color colors[2], int count = 46);
    void emitTrail(Vector2 pos, Color color, float size = 20.0f, float life = 0.32f);
    void emitSpeedLines(Color color, int count = 3);
    void addFloatText(Vector2 pos, const std::string& text, Color color, float size = 30.0f, float life = 1.0f, bool bold = true);

    void draw(const AssetManager& assets, bool frontPass) const;
    void drawTexts(const AssetManager& assets) const;

    int activeParticles() const { return activeCount_; }
    int activeTexts() const { return activeTextCount_; }
    int capacity() const { return static_cast<int>(particles_.size()); }
    unsigned int emittedTotal() const { return emittedTotal_; }

private:
    Particle& acquire();
    FloatingText& acquireText();
    const Texture2D& textureFor(const AssetManager& assets, ParticleTex tex) const;

    std::vector<Particle> particles_;
    std::array<FloatingText, 64> texts_{};
    size_t cursor_ = 0;
    size_t textCursor_ = 0;
    int activeCount_ = 0;
    int activeTextCount_ = 0;
    unsigned int emittedTotal_ = 0;
};

} // namespace rr
