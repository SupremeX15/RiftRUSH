#include "AssetManager.h"
#include "Utils.h"
#include "raylib.h"
#include <filesystem>

namespace rr {
namespace fs = std::filesystem;

std::string AssetManager::findRoot() {
    std::vector<fs::path> candidates;
    std::string appDir = GetApplicationDirectory();
    fs::path exeDir = appDir.empty() ? fs::path(".") : fs::path(appDir);
    fs::path cwd = fs::current_path();
    candidates.push_back(exeDir / "assets");
    candidates.push_back(exeDir.parent_path() / "assets");
    candidates.push_back(exeDir.parent_path().parent_path() / "assets");
    candidates.push_back(exeDir.parent_path().parent_path().parent_path() / "assets");
    candidates.push_back(cwd / "assets");
    candidates.push_back(cwd.parent_path() / "assets");
    candidates.push_back(cwd.parent_path().parent_path() / "assets");
    for (const auto& c : candidates) {
        std::error_code ec;
        if (fs::exists(c / "fonts" / "Orbitron-Black.ttf", ec) && fs::exists(c / "textures" / "emblem.png", ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return (exeDir / "assets").string();
}

std::string AssetManager::path(const std::string& relative) const {
    return (fs::path(root_) / relative).string();
}

Font AssetManager::loadFont(const std::string& file, int size) {
    std::string full = path(file);
    Font f = LoadFontEx(full.c_str(), size, nullptr, 0);
    if (f.texture.id == 0 || f.glyphCount == 0) {
        TraceLog(LOG_WARNING, "ASSET: font failed to load: %s", full.c_str());
        return GetFontDefault();
    }
    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    return f;
}

Texture2D AssetManager::loadTexture(const std::string& file) {
    std::string full = path(file);
    Texture2D t = LoadTexture(full.c_str());
    if (t.id == 0) {
        TraceLog(LOG_WARNING, "ASSET: texture failed to load: %s", full.c_str());
        t = Texture2D{0, 0, 1, 1, 0};
    } else {
        SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    }
    return t;
}

bool AssetManager::load() {
    if (loaded_) return true;
    root_ = findRoot();
    TraceLog(LOG_INFO, "ASSET: root = %s", root_.c_str());

    display_ = loadFont("fonts/Orbitron-Black.ttf", 96);
    displayBold_ = loadFont("fonts/Orbitron-Bold.ttf", 64);
    heading_ = loadFont("fonts/Rajdhani-Bold.ttf", 64);
    semiBold_ = loadFont("fonts/Rajdhani-SemiBold.ttf", 48);
    body_ = loadFont("fonts/Rajdhani-Medium.ttf", 44);

    Font* fonts[] = {&display_, &displayBold_, &heading_, &semiBold_, &body_};
    for (Font* f : fonts) if (f->texture.id != GetFontDefault().texture.id) fonts_.push_back(f);

    glow_ = loadTexture("textures/glow.png");
    ring_ = loadTexture("textures/ring.png");
    spark_ = loadTexture("textures/spark.png");
    streak_ = loadTexture("textures/streak.png");
    mote_ = loadTexture("textures/mote.png");
    vignette_ = loadTexture("textures/vignette.png");
    scanlines_ = loadTexture("textures/scanlines.png");
    grain_ = loadTexture("textures/grain.png");
    emblem_ = loadTexture("textures/emblem.png");

    Texture2D* simple[] = {&glow_, &ring_, &spark_, &streak_, &mote_, &vignette_, &scanlines_, &grain_, &emblem_};
    for (Texture2D* t : simple) if (t->id != 0) textures_.push_back(t);

    for (int e = 0; e < ENV_COUNT; ++e) {
        for (int d = 0; d < 2; ++d) {
            std::string suffix = d == 0 ? "n" : "s";
            skyFar_[e][d] = loadTexture("textures/sky_far_" + std::to_string(e) + "_" + suffix + ".png");
            skyNear_[e][d] = loadTexture("textures/sky_near_" + std::to_string(e) + "_" + suffix + ".png");
            if (skyFar_[e][d].id != 0) textures_.push_back(&skyFar_[e][d]);
            if (skyNear_[e][d].id != 0) textures_.push_back(&skyNear_[e][d]);
        }
    }
    loaded_ = true;
    return true;
}

void AssetManager::unload() {
    if (!loaded_) return;
    for (Font* f : fonts_) UnloadFont(*f);
    for (Texture2D* t : textures_) UnloadTexture(*t);
    fonts_.clear();
    textures_.clear();
    loaded_ = false;
}

AssetManager::~AssetManager() {
    unload();
}

const Texture2D& AssetManager::Skyline(int env, int dim, int layer) const {
    env = ClampT(env, 0, ENV_COUNT - 1);
    dim = ClampT(dim, 0, 1);
    return layer == 0 ? skyFar_[env][dim] : skyNear_[env][dim];
}

} // namespace rr
