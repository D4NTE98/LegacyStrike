#include "game/WeaponAudioController.hpp"
#include "audio/SoundSystem.hpp"

namespace LegacyStrike {

void WeaponAudioController::reset() {
    nextWeaponSound_ = 0.0;
    lastHealth_ = 100;
    lastAlive_ = true;
}

void WeaponAudioController::onWeaponChanged(WeaponId previous, WeaponId current, SoundSystem& sound) {
    if (previous == current) return;

    // In the current asset pack only the knife has a real deploy sound.
    // Do not reuse deagle-2.wav as a deploy sound: it is a gunshot sample.
    if (current == WeaponId::Knife) {
        sound.play("sounds/knife_deploy1.wav");
    }

    nextWeaponSound_ = 0.0;
}

void WeaponAudioController::updateWeaponAction(
    WeaponId weapon,
    bool primaryFire,
    bool altFire,
    int ammo,
    double now,
    SoundSystem& sound) {

    if ((!primaryFire && !altFire) || now < nextWeaponSound_) return;

    if (weapon == WeaponId::Deagle) {
        if (primaryFire && ammo > 0) {
            sound.play("sounds/deagle-1.wav");
            nextWeaponSound_ = now + 0.225;
        }
        return;
    }

    if (altFire) {
        sound.play("sounds/knife_stab.wav");
        nextWeaponSound_ = now + 0.85;
    } else if (primaryFire) {
        static bool alternateSlash = false;
        alternateSlash = !alternateSlash;
        sound.play(alternateSlash ? "sounds/knife_slash1.wav" : "sounds/knife_slash2.wav");
        nextWeaponSound_ = now + 0.42;
    }
}

bool WeaponAudioController::updatePlayerState(const PlayerSnapshot* player, SoundSystem& sound) {
    if (!player) return false;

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

    if (!player->alive && lastAlive_) {
        sound.play("sounds/die1.wav");
    }

    const bool respawned = player->alive && !lastAlive_;
    lastHealth_ = player->health;
    lastAlive_ = player->alive != 0;
    return respawned;
}

} // namespace LegacyStrike
