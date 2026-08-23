#pragma once

#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Movement.hpp"
#include "NetworkClient.hpp"
#include "Renderer.hpp"
#include "SoundSystem.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <array>
#include <cstdint>
#include <string>

namespace LegacyStrike {

class GameClient {
public:
    bool initialize();
    void run();
    void shutdown();

private:
    enum class Screen {
        MainMenu,
        Servers,
        Settings,
        InGame,
        Pause
    };

    void update(float dt);
    void updateInGame(float dt);
    void updateLocalAudio();
    void render();
    void renderMainMenu();
    void renderServers();
    void renderSettings();
    void renderPauseMenu();
    void renderHud();
    void renderScoreboard();
    void applyStyle();
    void setMouseCaptured(bool captured);
    void connectRequested();
    void syncLocalPlayerFromSnapshot();
    const PlayerSnapshot* localSnapshot() const;
    bool classicMenuItem(const char* label, float width = 230.0f);
    bool classicDialogButton(const char* label, const ImVec2& size = ImVec2(100.0f, 26.0f));
    void openSettings(bool fromPause);
    void applyVideoSettings();

    GLFWwindow* window_{nullptr};
    NetworkClient network_{};
    Renderer renderer_{};
    SoundSystem sound_{};
    Map map_{};
    MovementState predictedMovement_{};

    Screen screen_{Screen::MainMenu};
    bool settingsFromPause_{false};
    bool running_{true};
    bool mouseCaptured_{false};
    bool firstMouse_{true};
    bool scoreboardHeld_{false};
    bool firing_{false};
    bool altFiring_{false};
    bool reloading_{false};
    bool escapeLatch_{false};
    bool reverseMouseY_{false};
    bool rawMouse_{true};
    bool vsync_{true};
    double lastMouseX_{0.0};
    double lastMouseY_{0.0};
    float yaw_{0.0f};
    float pitch_{0.0f};
    float sensitivity_{0.10f};
    float fov_{90.0f};
    float masterVolume_{0.80f};
    std::uint32_t inputSequence_{0};
    WeaponId selectedWeapon_{WeaponId::Deagle};
    int settingsTab_{0};

    double nextLocalWeaponSound_{0.0};
    double nextFootstepSound_{0.0};
    int footstepIndex_{0};
    int lastHealth_{100};
    bool lastAlive_{true};

    unsigned int mapPreviewTexture_{0};
    std::string mapDescription_;

    std::array<char, 24> nickname_{"D4NTE"};
    std::array<char, 96> serverAddress_{"127.0.0.1:27015"};
};

} // namespace LegacyStrike
