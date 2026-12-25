/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: WeaponController.cpp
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

#include "game/WeaponController.hpp"

#include "audio/SoundSystem.hpp"
#include "rendering/Renderer.hpp"

#include <algorithm>

namespace LegacyStrike {

void WeaponController::reset(double now) {
    action_ = ViewModelAction::Idle;
    actionWeapon_ = WeaponId::Deagle;
    actionStarted_ = now;
    actionDuration_ = 0.0;
    nextPrimaryTime_ = now;
    reloadClipInTime_ = 0.0;
    reloadClipInPlayed_ = true;
    lastPrimary_ = false;
    lastAlt_ = false;
    lastReload_ = false;
    slashAlternate_ = false;
    akShotAlternate_ = false;
}

void WeaponController::startAction(
    ViewModelAction action,
    WeaponId weapon,
    double now,
    Renderer& renderer,
    double fallbackDuration
) {
    action_ = action;
    actionWeapon_ = weapon;
    actionStarted_ = now;
    const double modelDuration = static_cast<double>(renderer.viewModelActionDuration(weapon, action));
    actionDuration_ = (std::max)(modelDuration, fallbackDuration);
}

void WeaponController::switchWeapon(
    WeaponId previous,
    WeaponId current,
    double now,
    Renderer& renderer,
    SoundSystem& sound
) {
    if (previous == current) return;

    startAction(ViewModelAction::Deploy, current, now, renderer,
        current == WeaponId::Knife ? 0.55 : (current == WeaponId::AK47 ? 1.0 : 0.45));

    if (current == WeaponId::Knife) {
        sound.play("sounds/knife_deploy1.wav");
    } else if (current == WeaponId::AK47) {
        sound.play("sounds/ak47_boltpull.wav");
    }

    nextPrimaryTime_ = now + (current == WeaponId::AK47 ? 1.0 : current == WeaponId::Knife ? 0.35 : 0.45);
    reloadClipInPlayed_ = true;

    
    lastPrimary_ = false;
    lastAlt_ = false;
    lastReload_ = false;
}

void WeaponController::update(double now, SoundSystem& sound) {
    if (!reloadClipInPlayed_ && action_ == ViewModelAction::Reload &&
        actionWeapon_ == WeaponId::AK47 && now >= reloadClipInTime_) {
        sound.play("sounds/ak47_clipin.wav");
        reloadClipInPlayed_ = true;
    }

    if (action_ != ViewModelAction::Idle && now - actionStarted_ >= actionDuration_) {
        action_ = ViewModelAction::Idle;
        actionStarted_ = now;
        actionDuration_ = 0.0;
    }
}

bool WeaponController::busy(double now) const {
    return action_ != ViewModelAction::Idle && now - actionStarted_ < actionDuration_;
}

void WeaponController::playAkShot(SoundSystem& sound) {
    akShotAlternate_ = !akShotAlternate_;
    sound.play(akShotAlternate_ ? "sounds/ak47-1.wav" : "sounds/ak47-2.wav");
}

bool WeaponController::handleInput(
    WeaponId weapon,
    bool primaryDown,
    bool altDown,
    bool reloadDown,
    int ammo,
    int reserveAmmo,
    double now,
    Renderer& renderer,
    SoundSystem& sound
) {
    update(now, sound);

    const bool primaryPressed = primaryDown && !lastPrimary_;
    const bool altPressed = altDown && !lastAlt_;
    const bool reloadPressed = reloadDown && !lastReload_;
    lastPrimary_ = primaryDown;
    lastAlt_ = altDown;
    lastReload_ = reloadDown;

    if (weapon == WeaponId::AK47) {
        if (reloadPressed && ammo < 30 && reserveAmmo > 0 &&
            action_ != ViewModelAction::Reload && action_ != ViewModelAction::Deploy) {
            startAction(ViewModelAction::Reload, weapon, now, renderer, 2.43243);
            sound.play("sounds/ak47_clipout.wav");
            reloadClipInTime_ = now + (std::max)(0.55, actionDuration_ - 0.08);
            reloadClipInPlayed_ = false;
            nextPrimaryTime_ = now + 2.43243;
            return true;
        }

        
        
        
        if (primaryDown && ammo > 0 && now >= nextPrimaryTime_ &&
            (action_ != ViewModelAction::Reload || now >= nextPrimaryTime_)) {
            startAction(ViewModelAction::Fire, weapon, now, renderer, 0.80);
            nextPrimaryTime_ = now + 0.100;
            playAkShot(sound);
            return true;
        }
        return false;
    }

    if (now < nextPrimaryTime_) return false;

    if (weapon == WeaponId::Deagle) {
        if (reloadPressed && ammo < 7 && reserveAmmo > 0) {
            startAction(ViewModelAction::Reload, weapon, now, renderer, 2.16667);
            nextPrimaryTime_ = now + 2.16667;
            return true;
        }
        if (primaryPressed && ammo > 0) {
            startAction(ViewModelAction::Fire, weapon, now, renderer, 0.18);
            nextPrimaryTime_ = now + 0.42;
            sound.play("sounds/deagle-1.wav");
            return true;
        }
        return false;
    }

    if (altDown) {
        startAction(ViewModelAction::Stab, weapon, now, renderer, 0.85);
        nextPrimaryTime_ = now + 1.0;
        sound.play("sounds/knife_slash1.wav");
        return true;
    }
    if (primaryDown) {
        slashAlternate_ = !slashAlternate_;
        startAction(ViewModelAction::Slash, weapon, now, renderer, 0.42);
        nextPrimaryTime_ = now + 0.4;
        sound.play(slashAlternate_ ? "sounds/knife_slash1.wav" : "sounds/knife_slash2.wav");
        return true;
    }
    return false;
}

ViewModelPlayback WeaponController::playback(double now) const {
    ViewModelPlayback out{};
    if (action_ != ViewModelAction::Idle && now - actionStarted_ < actionDuration_) {
        out.action = action_;
        out.elapsed = static_cast<float>((std::max)(0.0, now - actionStarted_));
    } else {
        out.action = ViewModelAction::Idle;
        out.elapsed = static_cast<float>((std::max)(0.0, now - actionStarted_));
    }
    return out;
}

} 
