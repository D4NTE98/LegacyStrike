/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ConsoleOverlay.hpp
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

#include <functional>
#include <string>
#include <vector>

namespace LegacyStrike {

class ConsoleOverlay {
public:
    using CommandHandler = std::function<void(const std::string&)>;

    void toggle();
    void open();
    void close();
    [[nodiscard]] bool active() const { return active_; }
    void addLine(const std::string& line);
    void render(const CommandHandler& handler);

private:
    bool active_{false};
    bool focusInput_{false};
    char input_[192]{};
    std::vector<std::string> lines_;
    std::vector<std::string> history_;
    int historyIndex_{-1};
};

} 
