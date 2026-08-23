/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: HudRenderer.hpp
    Module: client / src / ui

    Dependencies:
    - Dear ImGui
    - LegacyStrike Client Core
    - LegacyStrike Protocol
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include "LegacyStrike/Protocol.hpp"

namespace LegacyStrike {

class NetworkClient;

class HudRenderer {
public:
    void renderHud(const NetworkClient& network, const PlayerSnapshot* player, WeaponId selectedWeapon) const;
    void renderScoreboard(const NetworkClient& network) const;
};

} 
