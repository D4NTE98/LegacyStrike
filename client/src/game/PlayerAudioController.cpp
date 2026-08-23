/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: PlayerAudioController.cpp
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

#include "game/PlayerAudioController.hpp"
#include "audio/SoundSystem.hpp"

namespace LegacyStrike {

void PlayerAudioController::reset() {
    lastHealth_ = 100;
    lastAlive_ = true;
}

bool PlayerAudioController::update(const PlayerSnapshot* player, SoundSystem& sound) {
    if (!player) return false;

    
    
    if (player->team == 0) {
        lastHealth_ = 100;
        lastAlive_ = false;
        return false;
    }

    if (player->alive && player->health < lastHealth_) {
        const int selector = (player->health / 7) % 5;
        static const char* pain[] = {
            "sounds/pl_pain2.wav",
            "sounds/pl_pain4.wav",
            "sounds/pl_pain5.wav",
            "sounds/pl_pain6.wav",
            "sounds/pl_pain7.wav"
        };
        sound.play(pain[selector]);
    }
    if (!player->alive && lastAlive_) sound.play("sounds/die1.wav");

    const bool respawned = player->alive && !lastAlive_;
    lastHealth_ = player->health;
    lastAlive_ = player->alive != 0;
    return respawned;
}

} 
