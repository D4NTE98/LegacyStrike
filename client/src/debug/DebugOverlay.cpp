/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: DebugOverlay.cpp
    Module: client / src / debug

    Dependencies:
    - Dear ImGui
    - GLM
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "debug/DebugOverlay.hpp"

#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Protocol.hpp"
#include "LegacyStrike/Movement.hpp"
#include "network/NetworkClient.hpp"

#include <imgui.h>

namespace LegacyStrike {

void DebugOverlay::render(const NetworkClient& network, const Map& map, const DebugOverlayStats& stats) const {
    ImGui::SetNextWindowPos(ImVec2(20.0f, 250.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##legacy_dev_overlay", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);

    ImGui::TextColored(ImVec4(0.88f, 0.78f, 0.46f, 1.0f), "%s %s", kGameName, kGameVersion);
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.72f, 0.84f, 0.62f, 1.0f), "| %.0f FPS", stats.fps);
    ImGui::TextDisabled("players: %u/%d   ping: %u ms   server: %u tick   snapshots: %u Hz",
        network.snapshot().playerCount, kMaxPlayers, network.ping(), network.serverTickRate(), network.snapshotRate());
    ImGui::TextDisabled("objects: %zu   map: %s   surfaces: %zu   textures: %zu", stats.objects, map.name().c_str(), map.surfaces().size(), map.textures().size());
    ImGui::TextDisabled("decals: %zu   particles: %zu   camera: %s   hand: %s",
        stats.decals, stats.particles, stats.thirdPerson ? "third" : "first", stats.leftHand ? "left" : "right");
    ImGui::TextDisabled("speed: %.1f u/s   duck: %s   autoGS [X]: %s   autobhop: %s",
        stats.speed * MovementConfig::goldSrcUnitsPerWorldUnit, stats.ducked ? "yes" : "no", stats.autoGroundStrafe ? "ON" : "OFF", stats.autoBhop ? "ON" : "OFF");
    ImGui::End();
}

} 
