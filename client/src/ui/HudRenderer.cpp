/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: HudRenderer.cpp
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

#include "ui/HudRenderer.hpp"
#include "network/NetworkClient.hpp"

#include <imgui.h>
#include <algorithm>

namespace LegacyStrike {
namespace {

const ImVec4 kHudColor(0.95f, 0.68f, 0.12f, 1.0f);
const ImVec4 kHudDimColor(0.66f, 0.60f, 0.42f, 1.0f);
const ImVec4 kCtColor(0.45f, 0.72f, 1.00f, 1.0f);
const ImVec4 kTColor(0.95f, 0.62f, 0.22f, 1.0f);

const char* weaponName(WeaponId id) {
    if (id == WeaponId::Knife) return "NOZ";
    if (id == WeaponId::AK47) return "AK-47";
    return "DESERT EAGLE";
}

void renderPlayerRows(const NetworkClient& network, int team) {
    const auto& snap = network.snapshot();
    for (std::uint8_t i = 0; i < snap.playerCount; ++i) {
        const auto& p = snap.players[i];
        if (p.team != team) continue;
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0); ImGui::Text("%s%s", p.name, p.id == network.localPlayerId() ? "  <TY>" : "");
        ImGui::TableSetColumnIndex(1); ImGui::Text("%d", p.frags);
        ImGui::TableSetColumnIndex(2); ImGui::Text("%d", p.deaths);
        ImGui::TableSetColumnIndex(3); ImGui::Text("$%d", p.money);
        ImGui::TableSetColumnIndex(4); ImGui::Text("%ums", p.ping);
        ImGui::TableSetColumnIndex(5); ImGui::TextUnformatted(p.alive ? "ZYJE" : "DEAD");
    }
}

} 

void HudRenderer::renderHud(const NetworkClient& network, const PlayerSnapshot* player, WeaponId selectedWeapon) const {
    if (!player) return;
    ImGuiIO& io = ImGui::GetIO();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground;

    ImGui::SetNextWindowPos(ImVec2(22.0f, io.DisplaySize.y - 66.0f));
    ImGui::Begin("##legacy_hud_left", nullptr, flags);
    ImGui::SetWindowFontScale(1.80f);
    ImGui::TextColored(kHudColor, "HP %3d    AP %3d", player->health, player->armor);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 18.0f, io.DisplaySize.y - 96.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::Begin("##legacy_hud_right", nullptr, flags);
    ImGui::SetWindowFontScale(1.12f);
    ImGui::TextColored(kHudDimColor, "%s", weaponName(selectedWeapon));
    if (selectedWeapon != WeaponId::Knife) {
        ImGui::SetWindowFontScale(2.00f);
        ImGui::TextColored(kHudColor, "%d | %d", player->ammo, player->reserveAmmo);
    }
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(22.0f, 246.0f));
    ImGui::Begin("##legacy_money", nullptr, flags);
    ImGui::SetWindowFontScale(1.55f);
    ImGui::TextColored(kHudColor, "$ %d", player->money);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();

    const auto& snap = network.snapshot();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 12.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::Begin("##legacy_match_timer", nullptr, flags);
    const std::uint32_t mapSeconds = (snap.matchTimeRemainingMs + 999u) / 1000u;
    const std::uint32_t roundSeconds = (snap.roundTimeRemainingMs + 999u) / 1000u;
    ImGui::SetWindowFontScale(1.42f);
    ImGui::TextColored(kHudColor, "%02u:%02u   |   ROUND %u/%u", mapSeconds / 60u, mapSeconds % 60u, snap.roundNumber, kRoundsPerMatch);
    ImGui::SetWindowFontScale(1.25f);
    ImGui::TextColored(kCtColor, "%u CT", snap.ctScore);
    ImGui::SameLine(); ImGui::TextColored(kHudDimColor, " | "); ImGui::SameLine(); ImGui::TextColored(kTColor, "%u TT", snap.tScore);
    if (snap.matchPhase == static_cast<std::uint8_t>(MatchPhase::Running)) {
        ImGui::SameLine(); ImGui::TextColored(kHudDimColor, "   %02u:%02u", roundSeconds / 60u, roundSeconds % 60u);
    } else if (snap.matchPhase == static_cast<std::uint8_t>(MatchPhase::RoundRestarting)) {
        ImGui::SameLine(); ImGui::TextColored(kHudColor, "   KONIEC RUNDY");
    } else {
        ImGui::SameLine(); ImGui::TextColored(kHudColor, "   RESTART MECZU");
    }
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();

    if (!player->alive && player->team != 0) {
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.42f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::Begin("##legacy_dead", nullptr, flags);
        ImGui::SetWindowFontScale(1.35f);
        ImGui::TextColored(kHudColor, "ZGINALES - czekaj na kolejna runde");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::End();
    }
}

void HudRenderer::renderScoreboard(const NetworkClient& network) const {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.46f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(900.0f, 560.0f));
    ImGui::SetNextWindowBgAlpha(0.94f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##legacy_score", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    const auto& snap = network.snapshot();
    ImGui::SetWindowFontScale(1.12f);
    ImGui::TextColored(ImVec4(0.88f, 0.86f, 0.72f, 1.0f), "LegacyStrike  |  %s  |  Round %u/%u  |  CT %u : %u T", network.mapName().c_str(), snap.roundNumber, kRoundsPerMatch, snap.ctScore, snap.tScore);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();

    auto teamTable = [&](const char* id, const char* title, int team, const ImVec4& color) {
        ImGui::TextColored(color, "%s", title);
        if (ImGui::BeginTable(id, 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("GRACZ", ImGuiTableColumnFlags_WidthStretch, 3.0f);
            ImGui::TableSetupColumn("K", ImGuiTableColumnFlags_WidthFixed, 55);
            ImGui::TableSetupColumn("D", ImGuiTableColumnFlags_WidthFixed, 55);
            ImGui::TableSetupColumn("HAJS", ImGuiTableColumnFlags_WidthFixed, 110);
            ImGui::TableSetupColumn("PING", ImGuiTableColumnFlags_WidthFixed, 90);
            ImGui::TableSetupColumn("STATUS", ImGuiTableColumnFlags_WidthFixed, 95);
            ImGui::TableHeadersRow();
            renderPlayerRows(network, team);
            ImGui::EndTable();
        }
    };

    teamTable("##ct_table", "ANTYTERRORYSCI", 2, kCtColor);
    ImGui::Dummy(ImVec2(0, 14));
    teamTable("##t_table", "TERRORYSCI", 1, kTColor);
    ImGui::End();
    ImGui::PopStyleVar();
}

} 
