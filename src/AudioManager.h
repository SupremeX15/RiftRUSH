#pragma once
#include "AssetManager.h"
#include "Types.h"
#include <array>
#include <string>

namespace rr {

enum class Sfx : int {
    Hover, Click, Back, Jump, Slide, Land, Coin, Energy, Prism, PowerUp, ShieldBreak,
    Shift, ShiftDenied, NearMiss, Dash, Hit, GameOver, Unlock, Achievement, MissionClaim, ComboUp, Count
};

enum class MusicTrack : int { Menu = 0, Normal = 1, Shadow = 2, Count = 3 };

// Loads all audio, applies user volume settings and runs the music crossfader.
class AudioManager {
public:
    AudioManager() = default;
    ~AudioManager();
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    bool load(const AssetManager& assets);
    void unload();

    void applySettings(const SettingsData& settings);
    void play(Sfx id, float pitch = 1.0f);
    void setMusic(MusicTrack track);
    void update(float dt, bool ducked = false);
    MusicTrack currentMusic() const { return targetTrack_; }
    bool soundAvailable(Sfx id) const;
    int loadedSoundCount() const { return loadedSounds_; }
    bool musicAvailable(int track) const { return musicLoaded_[track] && music_[track].frameCount > 0; }

private:
    static const char* sfxFile(Sfx id);
    static float baseVolume(Sfx id);

    std::array<Sound, static_cast<size_t>(Sfx::Count)> sounds_{};
    std::array<Music, static_cast<size_t>(MusicTrack::Count)> music_{};
    std::array<float, static_cast<size_t>(MusicTrack::Count)> musicGain_{};
    std::array<float, static_cast<size_t>(MusicTrack::Count)> musicTarget_{};
    std::array<bool, static_cast<size_t>(MusicTrack::Count)> musicLoaded_{};
    std::array<float, static_cast<size_t>(Sfx::Count)> baseVolumes_{};
    SettingsData settings_{};
    MusicTrack targetTrack_ = MusicTrack::Menu;
    int loadedSounds_ = 0;
    int loadedMusic_ = 0;
    bool loaded_ = false;
};

} // namespace rr
