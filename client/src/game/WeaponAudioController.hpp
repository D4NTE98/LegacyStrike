#pragma once

#include "LegacyStrike/Protocol.hpp"

namespace LegacyStrike {

class SoundSystem;

class WeaponAudioController {
public:
    void reset();
    void onWeaponChanged(WeaponId previous, WeaponId current, SoundSystem& sound);
    void updateWeaponAction(WeaponId weapon, bool primaryFire, bool altFire, int ammo, double now, SoundSystem& sound);
    bool updatePlayerState(const PlayerSnapshot* player, SoundSystem& sound);

private:
    double nextWeaponSound_{0.0};
    int lastHealth_{100};
    bool lastAlive_{true};
};

} // namespace LegacyStrike
