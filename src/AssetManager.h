#pragma once
#include "Constants.h"
#include <array>
#include <string>
#include <vector>

namespace rr {

// Owns every GPU/CPU resource loaded from the assets folder.
// Search order keeps the game runnable from bin/, the project root, or an IDE working directory.
class AssetManager {
public:
    AssetManager() = default;
    ~AssetManager();
    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;

    bool load();
    void unload();
    bool loaded() const { return loaded_; }
    const std::string& root() const { return root_; }
    std::string path(const std::string& relative) const;

    const Font& Display() const { return display_; }       // Orbitron Black (logo / big numbers)
    const Font& DisplayBold() const { return displayBold_; } // Orbitron Bold (headings)
    const Font& Heading() const { return heading_; }       // Rajdhani Bold
    const Font& SemiBold() const { return semiBold_; }     // Rajdhani SemiBold
    const Font& Body() const { return body_; }             // Rajdhani Medium

    const Texture2D& Glow() const { return glow_; }
    const Texture2D& Ring() const { return ring_; }
    const Texture2D& Spark() const { return spark_; }
    const Texture2D& Streak() const { return streak_; }
    const Texture2D& Mote() const { return mote_; }
    const Texture2D& Vignette() const { return vignette_; }
    const Texture2D& Scanlines() const { return scanlines_; }
    const Texture2D& Grain() const { return grain_; }
    const Texture2D& Emblem() const { return emblem_; }
    // env 0..3, dim 0 normal / 1 shadow, layer 0 far / 1 near
    const Texture2D& Skyline(int env, int dim, int layer) const;

private:
    static std::string findRoot();
    Font loadFont(const std::string& file, int size);
    Texture2D loadTexture(const std::string& file);

    std::string root_;
    bool loaded_ = false;

    Font display_{};
    Font displayBold_{};
    Font heading_{};
    Font semiBold_{};
    Font body_{};
    Texture2D glow_{};
    Texture2D ring_{};
    Texture2D spark_{};
    Texture2D streak_{};
    Texture2D mote_{};
    Texture2D vignette_{};
    Texture2D scanlines_{};
    Texture2D grain_{};
    Texture2D emblem_{};
    Texture2D skyFar_[ENV_COUNT][2]{};
    Texture2D skyNear_[ENV_COUNT][2]{};
    std::vector<Font*> fonts_;
    std::vector<Texture2D*> textures_;
};

} // namespace rr
