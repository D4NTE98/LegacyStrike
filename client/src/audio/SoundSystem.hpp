/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: SoundSystem.hpp
    Module: client / src / audio

    Dependencies:
    - Platform Audio API
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include <memory>
#include <string>

namespace LegacyStrike {

class SoundSystem {
public:
    SoundSystem();
    ~SoundSystem();

    SoundSystem(const SoundSystem&) = delete;
    SoundSystem& operator=(const SoundSystem&) = delete;

    bool initialize();
    void shutdown();
    void setVolume(float volume);
    [[nodiscard]] float volume() const { return volume_; }
    void play(const std::string& assetRelativePath);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    float volume_{0.80f};
};

} 
