/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ConsoleOverlay.cpp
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

#include "ui/ConsoleOverlay.hpp"

#include <imgui.h>
#include <algorithm>
#include <cstring>

namespace LegacyStrike {

void ConsoleOverlay::toggle() { active_ ? close() : open(); }
void ConsoleOverlay::open() { active_ = true; focusInput_ = true; }
void ConsoleOverlay::close() { active_ = false; input_[0] = '\0'; historyIndex_ = -1; }

void ConsoleOverlay::addLine(const std::string& line) {
    if (line.empty()) return;
    lines_.push_back(line);
    if (lines_.size() > 256) lines_.erase(lines_.begin(), lines_.begin() + 64);
}

void ConsoleOverlay::render(const CommandHandler& handler) {
    if (!active_) return;

    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, io.DisplaySize.y * 0.46f));
    ImGui::SetNextWindowBgAlpha(0.94f);
    ImGui::Begin("LegacyStrike Console", nullptr,
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings);

    ImGui::TextColored(ImVec4(0.88f, 0.78f, 0.46f, 1.0f), "LegacyStrike developer console");
    ImGui::Separator();
    ImGui::BeginChild("##console_scrollback", ImVec2(0, -34), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);
    for (const auto& line : lines_) ImGui::TextUnformatted(line.c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 8.0f) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();

    ImGui::PushItemWidth(-1);
    if (focusInput_) { ImGui::SetKeyboardFocusHere(); focusInput_ = false; }
    const bool submitted = ImGui::InputText("##console_input", input_, sizeof(input_), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopItemWidth();
    if (submitted) {
        std::string cmd(input_);
        input_[0] = '\0';
        if (!cmd.empty()) {
            addLine("] " + cmd);
            history_.push_back(cmd);
            if (history_.size() > 64) history_.erase(history_.begin());
            historyIndex_ = -1;
            if (handler) handler(cmd);
        }
        focusInput_ = true;
    }
    ImGui::End();
}

} 
