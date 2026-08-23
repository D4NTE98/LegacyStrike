/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: KillFeed.cpp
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

#include "ui/KillFeed.hpp"

#include <imgui.h>

namespace LegacyStrike {

void KillFeed::clear() {
    entries_.clear();
}

void KillFeed::add(const std::string& killer, const std::string& victim, WeaponId weapon, bool headshot, double now) {
    entries_.push_back({killer, victim, weapon, headshot, now});
    if (entries_.size() > 8) entries_.erase(entries_.begin());
}

void KillFeed::render(double now) const {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 20.0f, 58.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##legacy_killfeed", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);

    for (const auto& entry : entries_) {
        if (now - entry.createdAt > 6.0) continue;
        ImGui::TextColored(ImVec4(0.88f, 0.84f, 0.69f, 1.0f), "%s", entry.killer.c_str());
        ImGui::SameLine();
        const char* weaponTag = entry.weapon == WeaponId::Knife ? "[KNIFE]"
            : (entry.weapon == WeaponId::AK47 ? "[AK47]" : "[DEAGLE]");
        ImGui::TextColored(ImVec4(0.96f, 0.67f, 0.15f, 1.0f), "%s%s",
            weaponTag, entry.headshot ? " [HS]" : "");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.84f, 0.84f, 0.84f, 1.0f), "%s", entry.victim.c_str());
    }
    ImGui::End();
}

} 
