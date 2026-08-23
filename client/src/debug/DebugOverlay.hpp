/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: DebugOverlay.hpp
    Module: client / src / debug

    Dependencies:
    - Dear ImGui
    - GLM
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include <cstddef>
#include <cstdint>

namespace LegacyStrike {

class NetworkClient;
class Map;

struct DebugOverlayStats {
    float fps{0.0f};
    std::size_t decals{};
    std::size_t particles{};
    std::size_t objects{};
    bool thirdPerson{false};
    bool leftHand{false};
    bool autoGroundStrafe{false};
    bool autoBhop{true};
    bool ducked{false};
    float speed{0.0f};
};

class DebugOverlay {
public:
    void render(const NetworkClient& network, const Map& map, const DebugOverlayStats& stats) const;
};

} 
