/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: NotificationCenter.cpp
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

#include "ui/NotificationCenter.hpp"

#include <imgui.h>

namespace LegacyStrike {
namespace {
ImVec4 notificationColor(NotificationType type) {
    switch (type) {
        case NotificationType::Success: return ImVec4(0.48f, 0.86f, 0.34f, 1.0f);
        case NotificationType::Warning: return ImVec4(1.00f, 0.48f, 0.22f, 1.0f);
        case NotificationType::Economy: return ImVec4(0.95f, 0.72f, 0.18f, 1.0f);
        case NotificationType::PlayerJoin: return ImVec4(0.45f, 0.80f, 1.00f, 1.0f);
        case NotificationType::PlayerLeave: return ImVec4(0.70f, 0.70f, 0.70f, 1.0f);
        case NotificationType::Bomb: return ImVec4(1.00f, 0.30f, 0.20f, 1.0f);
        default: return ImVec4(0.92f, 0.90f, 0.72f, 1.0f);
    }
}
}

void NotificationCenter::push(NotificationType type, const std::string& text, double now, double duration) {
    if (text.empty()) return;
    entries_.push_back(Entry{type, text, now, duration});
    while (entries_.size() > 8) entries_.pop_front();
}

void NotificationCenter::render(double now) const {
    while (!entries_.empty() && now - entries_.front().created > entries_.front().duration) entries_.pop_front();
    if (entries_.empty()) return;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(250.0f, 24.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##legacy_notifications", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
    ImGui::SetWindowFontScale(1.08f);
    for (const auto& entry : entries_) {
        const double age = now - entry.created;
        float alpha = 1.0f;
        if (entry.duration - age < 0.75) alpha = static_cast<float>((entry.duration - age) / 0.75);
        ImVec4 color = notificationColor(entry.type);
        color.w *= (std::max)(0.0f, alpha);
        ImGui::TextColored(color, "%s", entry.text.c_str());
    }
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();
    (void)io;
}

void NotificationCenter::clear() {
    entries_.clear();
}

} 
