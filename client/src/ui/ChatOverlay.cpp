/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ChatOverlay.cpp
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

#include "ui/ChatOverlay.hpp"

#include <imgui.h>

namespace LegacyStrike {

void ChatOverlay::clear() {
    messages_.clear();
    input_.fill('\0');
    active_ = false;
    focusNext_ = false;
}

void ChatOverlay::open(ChatScope scope) {
    scope_ = scope;
    active_ = true;
    focusNext_ = true;
    input_.fill('\0');
}

void ChatOverlay::close() {
    active_ = false;
    focusNext_ = false;
    input_.fill('\0');
}

void ChatOverlay::add(const ServerChatPacket& packet, double now) {
    Message message{};
    message.scope = packet.scope == static_cast<std::uint8_t>(ChatScope::Team) ? ChatScope::Team : ChatScope::Global;
    message.name.assign(packet.playerName, boundedLength(packet.playerName, kPlayerNameLength));
    message.text.assign(packet.text, boundedLength(packet.text, kChatTextLength));
    message.createdAt = now;
    messages_.push_back(std::move(message));
    if (messages_.size() > 48) messages_.erase(messages_.begin(), messages_.begin() + 12);
}

std::optional<ChatSubmission> ChatOverlay::render(double now) {
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground;

    ImGui::SetNextWindowPos(ImVec2(18.0f, io.DisplaySize.y - 250.0f));
    ImGui::SetNextWindowSize(ImVec2(620.0f, 180.0f));
    ImGui::Begin("##legacy_chat_history", nullptr, flags | ImGuiWindowFlags_NoInputs);

    const double visibleFor = active_ ? 30.0 : 7.5;
    for (const auto& message : messages_) {
        if (now - message.createdAt > visibleFor) continue;
        const ImVec4 scopeColor = message.scope == ChatScope::Team
            ? ImVec4(0.58f, 0.76f, 0.93f, 1.0f)
            : ImVec4(0.78f, 0.82f, 0.66f, 1.0f);
        ImGui::TextColored(scopeColor, "%s%s >", message.scope == ChatScope::Team ? "(TEAM) " : "", message.name.c_str());
        ImGui::SameLine(0.0f, 5.0f);
        ImGui::TextWrapped("%s", message.text.c_str());
    }
    ImGui::End();

    if (!active_) return std::nullopt;

    ImGui::SetNextWindowPos(ImVec2(18.0f, io.DisplaySize.y - 66.0f));
    ImGui::SetNextWindowSize(ImVec2(620.0f, 42.0f));
    ImGui::SetNextWindowBgAlpha(0.72f);
    ImGui::Begin("##legacy_chat_input", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);

    ImGui::TextColored(
        scope_ == ChatScope::Team ? ImVec4(0.58f, 0.76f, 0.93f, 1.0f) : ImVec4(0.88f, 0.76f, 0.34f, 1.0f),
        "%s:", scope_ == ChatScope::Team ? "TEAM" : "GLOBAL"
    );
    ImGui::SameLine();
    ImGui::SetNextItemWidth(520.0f);
    if (focusNext_) {
        ImGui::SetKeyboardFocusHere();
        focusNext_ = false;
    }
    const bool submitted = ImGui::InputText("##chat_text", input_.data(), input_.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::End();

    if (!submitted) return std::nullopt;

    ChatSubmission out{};
    out.scope = scope_;
    out.text = input_.data();
    close();
    if (out.text.empty()) return std::nullopt;
    return out;
}

} 
