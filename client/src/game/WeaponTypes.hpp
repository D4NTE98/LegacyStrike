/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: WeaponTypes.hpp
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

namespace LegacyStrike {

enum class ViewModelAction {
    Idle,
    Deploy,
    Fire,
    Reload,
    Slash,
    Stab
};

struct ViewModelPlayback {
    ViewModelAction action{ViewModelAction::Idle};
    float elapsed{0.0f};
};

} 
