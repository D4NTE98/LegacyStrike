/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GameMenus.cpp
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

#include "ui/GameMenus.hpp"
#include <imgui.h>

namespace LegacyStrike {

std::optional<std::uint8_t> GameMenus::renderTeamSelect(bool visible) const {
    if (!visible) return std::nullopt;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * .5f, io.DisplaySize.y * .5f), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(520, 310));
    ImGui::Begin("WYBOR DRUZYNY", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::SetWindowFontScale(1.15f);
    ImGui::TextWrapped("Wybierz druzyne. Menu mozesz ponownie otworzyc klawiszem M.");
    ImGui::Separator();
    std::optional<std::uint8_t> out;
    if (ImGui::Button("TERRORYSCI", ImVec2(-1, 78))) out = 1;
    if (ImGui::Button("ANTYTERRORYSCI", ImVec2(-1, 78))) out = 2;
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();
    return out;
}

std::optional<BuySelection> GameMenus::renderBuyMenu(bool visible, double secondsRemaining, bool inBuyZone, int money) const {
    if (!visible) return std::nullopt;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * .5f, io.DisplaySize.y * .52f), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(620, 520));
    ImGui::Begin("KUP BRON / AMUNICJE", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::Text("Gotowka: $%d", money);
    ImGui::Text("Czas kupowania: %.0f s", secondsRemaining > 0 ? secondsRemaining : 0);
    if (!inBuyZone) ImGui::TextColored(ImVec4(1, .4f, .2f, 1), "Musisz byc w strefie spawnu.");
    ImGui::Separator();
    std::optional<BuySelection> out;
    ImGui::BeginDisabled(!inBuyZone || secondsRemaining <= 0);
    ImGui::TextUnformatted("BRONIE");
    if (ImGui::Button("DESERT EAGLE     $700", ImVec2(-1, 55))) out = BuySelection{BuyItemType::Weapon, WeaponId::Deagle};
    if (ImGui::Button("AK-47            $2600", ImVec2(-1, 55))) out = BuySelection{BuyItemType::Weapon, WeaponId::AK47};
    ImGui::Separator();
    ImGui::TextUnformatted("AMUNICJA");
    if (ImGui::Button("AMMO DEAGLE      $40", ImVec2(-1, 55))) out = BuySelection{BuyItemType::Ammo, WeaponId::Deagle};
    if (ImGui::Button("AMMO AK-47       $80", ImVec2(-1, 55))) out = BuySelection{BuyItemType::Ammo, WeaponId::AK47};
    ImGui::EndDisabled();
    ImGui::End();
    return out;
}

} 
