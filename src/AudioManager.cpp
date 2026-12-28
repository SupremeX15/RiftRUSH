#include "AudioManager.h"
#include "Utils.h"
#include "raylib.h"
#include <cmath>

namespace rr {

const char* AudioManager::sfxFile(Sfx id) {
    switch (id) {
        case Sfx::Hover: return "ui_hover.wav";
        case Sfx::Click: return "ui_click.wav";
        case Sfx::Back: return "ui_back.wav";
        case Sfx::Jump: return "jump.wav";
        case Sfx::Slide: return "slide.wav";
        case Sfx::Land: return "land.wav";
        case Sfx::Coin: return "coin.wav";
        case Sfx::Energy: return "energy.wav";
        case Sfx::Prism: return "prism.wav";
        case Sfx::PowerUp: return "powerup.wav";
        case Sfx::ShieldBreak: return "shield_break.wav";
        case Sfx::Shift: return "shift.wav";
        case Sfx::ShiftDenied: return "shift_denied.wav";
        case Sfx::NearMiss: return "near_miss.wav";
        case Sfx::Dash: return "dash.wav";
        case Sfx::Hit: return "hit.wav";
        case Sfx::GameOver: return "game_over.wav";
        case Sfx::Unlock: return "unlock.wav";
        case Sfx::Achievement: return "achievement.wav";
        case Sfx::MissionClaim: return "mission_claim.wav";
        case Sfx::ComboUp: return "combo_up.wav";
        default: return "";
    }
}

float AudioManager::baseVolume(Sfx id) {
    switch (id) {
        case Sfx::Hover: return 0.28f;
        case Sfx::Click: return 0.60f;
        case Sfx::Back: return 0.48f;
        case Sfx::Jump: return 0.58f;
        case Sfx::Slide: return 0.50f;
        case Sfx::Land: return 0.36f;
        case Sfx::Coin: return 0.50f;
        case Sfx::Energy: return 0.64f;
        case Sfx::Prism: return 0.78f;
        case Sfx::PowerUp: return 0.72f;
        case Sfx::ShieldBreak: return 0.86f;
        case Sfx::Shift: return 0.72f;
        case Sfx::ShiftDenied: return 0.45f;
        case Sfx::NearMiss: return 0.55f;
        case Sfx::Dash: return 0.55f;
        case Sfx::Hit: return 0.90f;
        case Sfx::GameOver: return 0.82f;
        case Sfx::Unlock: return 0.80f;
        case Sfx::Achievement: return 0.82f;
        case Sfx::MissionClaim: return 0.72f;
        case Sfx::ComboUp: return 0.42f;
        default: return 0.5f;
    }
}

bool AudioManager::load(const AssetManager& assets) {
    if (loaded_) return true;
    settings_ = SettingsData{};
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        const Sfx id = static_cast<Sfx>(i);
        std::string full = assets.path(std::string("audio/") + sfxFile(id));
        Sound s = LoadSound(full.c_str());
        sounds_[static_cast<size_t>(i)] = s;
        baseVolumes_[static_cast<size_t>(i)] = baseVolume(id);
        if (s.frameCount > 0) ++loadedSounds_;
        else TraceLog(LOG_WARNING, "AUDIO: missing sound %s", full.c_str());
    }
    const char* musicFiles[] = {"audio/menu_theme.ogg", "audio/run_normal.ogg", "audio/run_shadow.ogg"};
    for (int i = 0; i < static_cast<int>(MusicTrack::Count); ++i) {
        std::string full = assets.path(musicFiles[i]);
        Music m = LoadMusicStream(full.c_str());
        music_[static_cast<size_t>(i)] = m;
        musicLoaded_[static_cast<size_t>(i)] = m.frameCount > 0 && m.ctxData != nullptr;
        if (musicLoaded_[static_cast<size_t>(i)]) {
            m.looping = true;
            music_[static_cast<size_t>(i)] = m;
            PlayMusicStream(music_[static_cast<size_t>(i)]);
            SetMusicVolume(music_[static_cast<size_t>(i)], 0.0f);
            ++loadedMusic_;
        } else {
            TraceLog(LOG_WARNING, "AUDIO: missing music %s", full.c_str());
        }
        musicGain_[static_cast<size_t>(i)] = 0.0f;
        musicTarget_[static_cast<size_t>(i)] = (i == 0) ? 1.0f : 0.0f;
    }
    targetTrack_ = MusicTrack::Menu;
    // Fade menu track in immediately rather than starting silent.
    musicGain_[0] = 1.0f;
    loaded_ = true;
    applySettings(settings_);
    return true;
}

void AudioManager::unload() {
    if (!loaded_) return;
    for (auto& s : sounds_) {
        if (s.frameCount > 0) UnloadSound(s);
        s = Sound{};
    }
    for (int i = 0; i < static_cast<int>(MusicTrack::Count); ++i) {
        if (musicLoaded_[static_cast<size_t>(i)]) {
            StopMusicStream(music_[static_cast<size_t>(i)]);
            UnloadMusicStream(music_[static_cast<size_t>(i)]);
        }
        musicLoaded_[static_cast<size_t>(i)] = false;
        music_[static_cast<size_t>(i)] = Music{};
    }
    loaded_ = false;
    loadedSounds_ = 0;
    loadedMusic_ = 0;
}

AudioManager::~AudioManager() { unload(); }

void AudioManager::applySettings(const SettingsData& settings) {
    settings_ = settings;
    settings_.masterVolume = Clamp01(settings_.masterVolume);
    settings_.musicVolume = Clamp01(settings_.musicVolume);
    settings_.sfxVolume = Clamp01(settings_.sfxVolume);
    const float sfx = settings_.masterVolume * settings_.sfxVolume;
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        if (sounds_[static_cast<size_t>(i)].frameCount > 0)
            SetSoundVolume(sounds_[static_cast<size_t>(i)], baseVolumes_[static_cast<size_t>(i)] * sfx);
    }
}

bool AudioManager::soundAvailable(Sfx id) const {
    const auto idx = static_cast<size_t>(id);
    return idx < sounds_.size() && sounds_[idx].frameCount > 0;
}

void AudioManager::play(Sfx id, float pitch) {
    const auto idx = static_cast<size_t>(id);
    if (idx >= sounds_.size() || sounds_[idx].frameCount <= 0) return;
    SetSoundPitch(sounds_[idx], ClampT(pitch, 0.5f, 2.0f));
    PlaySound(sounds_[idx]);
}

void AudioManager::setMusic(MusicTrack track) {
    targetTrack_ = track;
    for (int i = 0; i < static_cast<int>(MusicTrack::Count); ++i)
        musicTarget_[static_cast<size_t>(i)] = (i == static_cast<int>(track)) ? 1.0f : 0.0f;
}

void AudioManager::update(float dt, bool ducked) {
    if (!loaded_) return;
    const float master = settings_.masterVolume * settings_.musicVolume * (ducked ? 0.35f : 1.0f);
    for (int i = 0; i < static_cast<int>(MusicTrack::Count); ++i) {
        const auto idx = static_cast<size_t>(i);
        if (!musicLoaded_[idx]) continue;
        const float target = musicTarget_[idx];
        // Move toward target; fade-in a little slower than fade-out for a smoother handoff.
        const float rate = target > musicGain_[idx] ? 3.0f : 4.5f;
        if (musicGain_[idx] < target) musicGain_[idx] = std::min(target, musicGain_[idx] + rate * dt);
        else if (musicGain_[idx] > target) musicGain_[idx] = std::max(target, musicGain_[idx] - rate * dt);
        UpdateMusicStream(music_[idx]);
        SetMusicVolume(music_[idx], musicGain_[idx] * master);
    }
}

} // namespace rr
