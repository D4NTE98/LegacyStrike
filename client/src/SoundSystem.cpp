#include "SoundSystem.hpp"
#include "LegacyStrike/Map.hpp"

#include <algorithm>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#endif

namespace LegacyStrike {

bool SoundSystem::initialize() {
    return true;
}

void SoundSystem::shutdown() {
    stop();
}

void SoundSystem::setVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
}

void SoundSystem::play(const std::string& assetRelativePath) const {
    if (volume_ <= 0.001f) return;
#if defined(_WIN32)
    const std::string path = assetPath(assetRelativePath);
    PlaySoundA(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
#else
    (void)assetRelativePath;
#endif
}

void SoundSystem::stop() const {
#if defined(_WIN32)
    PlaySoundA(nullptr, nullptr, 0);
#endif
}

} // namespace LegacyStrike
