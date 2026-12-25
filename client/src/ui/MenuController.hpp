/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: MenuController.hpp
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

#include "network/ServerBrowser.hpp"

#include <cstddef>
#include <string>
#include <vector>
#include <imgui.h>

namespace LegacyStrike {

struct MenuSettingsBinding {
    char* nickname{nullptr};
    std::size_t nicknameCapacity{0};
    float* sensitivity{nullptr};
    bool* reverseMouseY{nullptr};
    bool* rawMouse{nullptr};
    float* masterVolume{nullptr};
    bool* vsync{nullptr};
    float* crosshairSize{nullptr};
    float* crosshairColor{nullptr};
    bool *ssao{}, *bloom{}, *fxaa{}, *shadows{}, *damageFeedback{}, *landingShake{};
};

enum class MainMenuAction { None, Servers, Settings, Quit, Home };
enum class ServerMenuAction { None, Connect, Refresh, Back };
enum class SettingsMenuAction { None, Accept, Cancel, Apply };
enum class PauseMenuAction { None, Resume, Settings, Disconnect };

class MenuController {
public:
    void applyStyle();
    MainMenuAction renderMainMenu(const char* nickname, int activePage = -1);
    ServerMenuAction renderServers(char* nickname, std::size_t nicknameCapacity, char* serverAddress,
        std::size_t serverAddressCapacity, const std::vector<ServerBrowserEntry>& servers);
    SettingsMenuAction renderSettings(MenuSettingsBinding binding);
    PauseMenuAction renderPauseMenu();

private:
    bool classicMenuItem(const char* label, float width = 280.0f);
    bool classicDialogButton(const char* label, const ImVec2& size = ImVec2(120.0f, 32.0f));
    int mainTab_{0};
    int inventorySelection_{0};
    int settingsTab_{0};
    int selectedServer_{0};
};

} 
