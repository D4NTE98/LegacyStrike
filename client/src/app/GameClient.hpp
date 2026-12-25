/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GameClient.hpp
    Module: client / src / app

    Dependencies:
    - LegacyStrike Client Core
    - GLFW
    - GLM
    - Dear ImGui
    - ENet
    - OpenGL
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Movement.hpp"
#include "LegacyStrike/Ballistics.hpp"
#include "audio/SoundSystem.hpp"
#include "config/ClientConfig.hpp"
#include "debug/DebugOverlay.hpp"
#include "effects/EffectsSystem.hpp"
#include "game/PlayerAudioController.hpp"
#include "game/WeaponController.hpp"
#include "network/NetworkClient.hpp"
#include "network/ServerBrowser.hpp"
#include "rendering/Renderer.hpp"
#include "ui/ChatOverlay.hpp"
#include "ui/ConsoleOverlay.hpp"
#include "ui/HudRenderer.hpp"
#include "ui/KillFeed.hpp"
#include "ui/MenuController.hpp"
#include "ui/GameMenus.hpp"
#include "ui/RadarOverlay.hpp"
#include "ui/NotificationCenter.hpp"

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
    void updateRenderSnapshot(float dt);
    void handleNetworkMessages(double now);
    void render();
    void setMouseCaptured(bool captured);
    void connectRequested();
    void syncLocalPlayerFromSnapshot();
    const PlayerSnapshot* localSnapshot() const;
    const PlayerSnapshot* playerById(std::uint32_t id) const;
    std::string playerName(std::uint32_t id) const;
    glm::vec3 calculateCameraPosition() const;
    glm::vec3 calculateOverviewCameraPosition() const;
    bool developerMode() const;
    void openSettings(bool fromPause);
    void applyVideoSettings();
    void executeConsoleCommand(const std::string& command);
    void saveConfig();
    bool inBuyZone() const;

    GLFWwindow* window_{nullptr};
    NetworkClient network_{};
    ServerBrowser serverBrowser_{};
    Renderer renderer_{};
    SoundSystem sound_{};
    WeaponController weaponController_{};
    PlayerAudioController playerAudio_{};
    EffectsSystem effects_{};
    HudRenderer hud_{};
    ChatOverlay chat_{};
    ConsoleOverlay console_{};
    KillFeed killFeed_{};
    MenuController menu_{};
    DebugOverlay debugOverlay_{};
    GameMenus gameMenus_{};
    RadarOverlay radar_{};
    NotificationCenter notifications_{};
    Map map_{};
    MovementState predictedMovement_{};
    ServerSnapshotPacket renderSnapshot_{};
    std::array<glm::vec3, kMaxPlayers> smoothedPlayerPositions_{};
    std::array<bool, kMaxPlayers> smoothedPlayerInitialized_{};

    Screen screen_{Screen::MainMenu};
    bool settingsFromPause_{false};
    bool running_{true};
    bool mouseCaptured_{false};
    bool firstMouse_{true};
    bool scoreboardHeld_{false};
    bool escapeLatch_{false};
    bool reverseMouseY_{false};
    bool rawMouse_{true};
    bool vsync_{true};
    bool damageFeedback_{true};
    bool landingShake_{true};
    bool ssao_{true}, bloom_{true}, fxaa_{true}, shadows_{true};
    int feedbackHealth_{-1};
    double damageTime_{-10.0}, directionTime_{-10.0}, landingTime_{-10.0};
    float damageStrength_{0.0f}, landingStrength_{0.0f};
    glm::vec3 damageDirection_{0.0f};
    bool leftHand_{false};
    bool thirdPerson_{false};
    bool handToggleLatch_{false};
    bool cameraToggleLatch_{false};
    bool autoGroundStrafe_{false};
    bool autoGroundStrafeLatch_{false};
    bool teamChatLatch_{false};
    bool globalChatLatch_{false};
    bool consoleToggleLatch_{false};
    bool debugEnabled_{false};
    bool autoBhop_{true};
    bool jumpLatch_{false};
    bool flashlight_{false};
    bool flashlightLatch_{false};
    bool buyMenuOpen_{false};
    bool buyMenuLatch_{false};
    bool teamMenuOpen_{true};
    bool teamMenuLatch_{false};
    bool waitingForSpawn_{true};
    std::uint8_t selectedTeam_{0};
    double lastMouseX_{0.0};
    double lastMouseY_{0.0};
    float yaw_{0.0f};
    float pitch_{0.0f};
    float viewPunchYaw_{0.0f};
    float viewPunchPitch_{0.0f};
    float sensitivity_{0.10f};
    static constexpr float fov_{85.0f};
    float crosshairSize_{1.0f};
    glm::vec3 crosshairColor_{0.20f, 1.00f, 0.20f};
    float masterVolume_{0.80f};
    float smoothedFps_{0.0f};
    std::uint32_t inputSequence_{0};
    std::uint32_t lastMatchNumber_{0};
    WeaponId selectedWeapon_{WeaponId::Deagle};
    int localRecoilIndex_{0};
    double lastLocalShotTime_{0.0};
    double joinedServerTime_{0.0};

    double nextFootstepSound_{0.0};
    int footstepIndex_{0};

    unsigned int mapPreviewTexture_{0};
    std::string mapDescription_;

    std::array<char, 24> nickname_{"D4NTE"};
    std::array<char, 96> serverAddress_{"127.0.0.1:27015"};
};

} 
