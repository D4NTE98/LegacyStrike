/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: WeaponController.hpp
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
#include "game/WeaponTypes.hpp"

namespace LegacyStrike {

class Renderer;
class SoundSystem;

class WeaponController {
public:
    void reset(double now = 0.0);
    void switchWeapon(WeaponId previous, WeaponId current, double now, Renderer& renderer, SoundSystem& sound);
    void update(double now, SoundSystem& sound);

    
    bool handleInput(
        WeaponId weapon,
        bool primaryDown,
        bool altDown,
        bool reloadDown,
        int ammo,
        int reserveAmmo,
        double now,
        Renderer& renderer,
        SoundSystem& sound
    );

    [[nodiscard]] ViewModelPlayback playback(double now) const;
    [[nodiscard]] bool busy(double now) const;

private:
    void startAction(ViewModelAction action, WeaponId weapon, double now, Renderer& renderer, double fallbackDuration);
    void playAkShot(SoundSystem& sound);

    ViewModelAction action_{ViewModelAction::Idle};
    WeaponId actionWeapon_{WeaponId::Deagle};
    double actionStarted_{0.0};
    double actionDuration_{0.0};
    double nextPrimaryTime_{0.0};
    double reloadClipInTime_{0.0};
    bool reloadClipInPlayed_{true};
    bool lastPrimary_{false};
    bool lastAlt_{false};
    bool lastReload_{false};
    bool slashAlternate_{false};
    bool akShotAlternate_{false};
};

} 
