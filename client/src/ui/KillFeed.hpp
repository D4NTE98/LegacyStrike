/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: KillFeed.hpp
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

#include <string>
#include <vector>

namespace LegacyStrike {

class KillFeed {
public:
    void clear();
    void add(const std::string& killer, const std::string& victim, WeaponId weapon, bool headshot, double now);
    void render(double now) const;

private:
    struct Entry {
        std::string killer;
        std::string victim;
        WeaponId weapon{WeaponId::Deagle};
        bool headshot{false};
        double createdAt{};
    };
    std::vector<Entry> entries_;
};

} 
