#pragma once

#include <string>

namespace LegacyStrike {

class SoundSystem {
public:
    bool initialize();
    void shutdown();
    void setVolume(float volume);
    [[nodiscard]] float volume() const { return volume_; }
    void play(const std::string& assetRelativePath) const;
    void stop() const;

private:
    float volume_{0.80f};
};

} // namespace LegacyStrike
