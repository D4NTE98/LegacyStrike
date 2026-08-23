/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GameMenus.hpp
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
#include <optional>

namespace LegacyStrike {

struct BuySelection {
    BuyItemType itemType{BuyItemType::Weapon};
    WeaponId weapon{WeaponId::Deagle};
};

class GameMenus {
public:
    std::optional<std::uint8_t> renderTeamSelect(bool visible) const;
    std::optional<BuySelection> renderBuyMenu(bool visible, double secondsRemaining, bool inBuyZone, int money) const;
};

} 
