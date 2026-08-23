/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: NotificationCenter.hpp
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

#include <deque>
#include <string>

namespace LegacyStrike {

class NotificationCenter {
public:
    void push(NotificationType type, const std::string& text, double now, double duration = 4.5);
    void render(double now) const;
    void clear();

private:
    struct Entry {
        NotificationType type{NotificationType::Info};
        std::string text{};
        double created{};
        double duration{4.5};
    };

    mutable std::deque<Entry> entries_{};
};

} 
