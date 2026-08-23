/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: PlayerAudioController.hpp
    Module: client / src / game

    Dependencies:
    - LegacyStrike Protocol
    - GLM
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include "LegacyStrike/Protocol.hpp"

namespace LegacyStrike {

class SoundSystem;

class PlayerAudioController {
public:
    void reset();
    bool update(const PlayerSnapshot* player, SoundSystem& sound);

private:
    int lastHealth_{100};
    bool lastAlive_{true};
};

} 
