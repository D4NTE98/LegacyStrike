/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: SoundSystem.cpp
    Module: client / src / audio

    Dependencies:
    - Platform Audio API
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "audio/SoundSystem.hpp"
#include "LegacyStrike/Map.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#endif

namespace LegacyStrike {

struct SoundSystem::Impl {
#if defined(_WIN32)
    struct Clip {
        WAVEFORMATEX format{};
        std::vector<std::uint8_t> pcm;
    };

    std::mutex mutex;
    std::unordered_map<std::string, std::shared_ptr<Clip>> cache;

    std::shared_ptr<Clip> load(const std::string& path) {
        {
            std::scoped_lock lock(mutex);
            const auto it = cache.find(path);
            if (it != cache.end()) return it->second;
        }

        std::ifstream in(path, std::ios::binary);
        if (!in) return {};

        char riff[4]{};
        std::uint32_t riffSize{};
        char wave[4]{};
        in.read(riff, 4);
        in.read(reinterpret_cast<char*>(&riffSize), 4);
        in.read(wave, 4);
        if (!in || std::string(riff, 4) != "RIFF" || std::string(wave, 4) != "WAVE") return {};

        auto clip = std::make_shared<Clip>();
        bool hasFormat = false;
        bool hasData = false;

        while (in && (!hasFormat || !hasData)) {
            char chunkId[4]{};
            std::uint32_t chunkSize{};
            in.read(chunkId, 4);
            in.read(reinterpret_cast<char*>(&chunkSize), 4);
            if (!in) break;

            const std::string id(chunkId, 4);
            if (id == "fmt ") {
                if (chunkSize < 16) return {};
                std::uint16_t formatTag{}, channels{}, blockAlign{}, bitsPerSample{};
                std::uint32_t samplesPerSec{}, avgBytesPerSec{};
                in.read(reinterpret_cast<char*>(&formatTag), 2);
                in.read(reinterpret_cast<char*>(&channels), 2);
                in.read(reinterpret_cast<char*>(&samplesPerSec), 4);
                in.read(reinterpret_cast<char*>(&avgBytesPerSec), 4);
                in.read(reinterpret_cast<char*>(&blockAlign), 2);
                in.read(reinterpret_cast<char*>(&bitsPerSample), 2);
                if (!in || formatTag != WAVE_FORMAT_PCM) return {};

                clip->format.wFormatTag = WAVE_FORMAT_PCM;
                clip->format.nChannels = channels;
                clip->format.nSamplesPerSec = samplesPerSec;
                clip->format.nAvgBytesPerSec = avgBytesPerSec;
                clip->format.nBlockAlign = blockAlign;
                clip->format.wBitsPerSample = bitsPerSample;
                clip->format.cbSize = 0;
                if (chunkSize > 16) in.seekg(static_cast<std::streamoff>(chunkSize - 16), std::ios::cur);
                hasFormat = true;
            } else if (id == "data") {
                clip->pcm.resize(chunkSize);
                if (chunkSize > 0) in.read(reinterpret_cast<char*>(clip->pcm.data()), static_cast<std::streamsize>(chunkSize));
                if (!in) return {};
                hasData = true;
            } else {
                in.seekg(static_cast<std::streamoff>(chunkSize), std::ios::cur);
            }

            if ((chunkSize & 1u) != 0u) in.seekg(1, std::ios::cur);
        }

        if (!hasFormat || !hasData || clip->pcm.empty()) return {};
        {
            std::scoped_lock lock(mutex);
            cache[path] = clip;
        }
        return clip;
    }
#endif
};

SoundSystem::SoundSystem() : impl_(std::make_unique<Impl>()) {}
SoundSystem::~SoundSystem() = default;

bool SoundSystem::initialize() {
    return true;
}

void SoundSystem::shutdown() {
#if defined(_WIN32)
    if (impl_) {
        std::scoped_lock lock(impl_->mutex);
        impl_->cache.clear();
    }
#endif
}

void SoundSystem::setVolume(float volume) {
    volume_ = (std::clamp)(volume, 0.0f, 1.0f);
}

void SoundSystem::play(const std::string& assetRelativePath) {
    if (volume_ <= 0.001f || assetRelativePath.empty()) return;
#if defined(_WIN32)
    const auto clip = impl_->load(assetPath(assetRelativePath));
    if (!clip) return;
    const float volume = volume_;

    
    
    
    std::thread([clip, volume]() {
        HWAVEOUT device{};
        WAVEFORMATEX format = clip->format;
        if (waveOutOpen(&device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;

        const DWORD channel = static_cast<DWORD>((std::clamp)(volume, 0.0f, 1.0f) * 65535.0f);
        waveOutSetVolume(device, channel | (channel << 16u));

        WAVEHDR header{};
        header.lpData = reinterpret_cast<LPSTR>(clip->pcm.data());
        header.dwBufferLength = static_cast<DWORD>(clip->pcm.size());
        if (waveOutPrepareHeader(device, &header, sizeof(header)) != MMSYSERR_NOERROR) {
            waveOutClose(device);
            return;
        }
        if (waveOutWrite(device, &header, sizeof(header)) != MMSYSERR_NOERROR) {
            waveOutUnprepareHeader(device, &header, sizeof(header));
            waveOutClose(device);
            return;
        }

        while ((header.dwFlags & WHDR_DONE) == 0u) Sleep(2);
        waveOutUnprepareHeader(device, &header, sizeof(header));
        waveOutClose(device);
    }).detach();
#else
    (void)assetRelativePath;
#endif
}

} 
