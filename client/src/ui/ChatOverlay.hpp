/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ChatOverlay.hpp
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

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace LegacyStrike {

struct ChatSubmission {
    ChatScope scope{ChatScope::Global};
    std::string text;
};

class ChatOverlay {
public:
    void clear();
    void open(ChatScope scope);
    void close();
    [[nodiscard]] bool active() const { return active_; }
    [[nodiscard]] ChatScope scope() const { return scope_; }

    void add(const ServerChatPacket& packet, double now);
    std::optional<ChatSubmission> render(double now);

private:
    struct Message {
        ChatScope scope{ChatScope::Global};
        std::string name;
        std::string text;
        double createdAt{};
    };

    std::vector<Message> messages_;
    std::array<char, kChatTextLength> input_{};
    ChatScope scope_{ChatScope::Global};
    bool active_{false};
    bool focusNext_{false};
};

} 
