/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GameClient.cpp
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

#include "app/GameClient.hpp"

#include "LegacyStrike/Protocol.hpp"
#include "LegacyStrike/Ballistics.hpp"
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <glm/geometric.hpp>

namespace LegacyStrike {
namespace {

std::pair<std::string, std::uint16_t> parseAddress(const std::string& value) {
    const auto colon = value.rfind(':');
    if (colon == std::string::npos) return {value, kDefaultPort};
    const std::string host = value.substr(0, colon);
    const int parsed = std::atoi(value.substr(colon + 1).c_str());
    const auto port = static_cast<std::uint16_t>((std::clamp)(parsed, 1, 65535));
    return {host.empty() ? "127.0.0.1" : host, port};
}

std::string readTextFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

glm::vec3 aimDirection(float yawDeg, float pitchDeg) {
    const float yaw = yawDeg * 0.01745329251994329577f;
    const float pitch = pitchDeg * 0.01745329251994329577f;
    glm::vec3 forward(
        std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
        -std::cos(yaw) * std::cos(pitch)
    );
    return glm::length(forward) > 0.0001f ? glm::normalize(forward) : glm::vec3(0.0f, 0.0f, -1.0f);
}

} 

bool GameClient::initialize() {
    if (!glfwInit()) {
        std::cerr << "GLFW initialization failed.\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_SAMPLES, 4);

    const std::string title = std::string(kGameName) + " " + kGameVersion;
    window_ = glfwCreateWindow(1280, 720, title.c_str(), nullptr, nullptr);
    if (!window_) {
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window_);
    ClientConfigData cfg{};
    if (ClientConfig::load(cfg)) {
        sensitivity_ = cfg.sensitivity; reverseMouseY_ = cfg.reverseMouseY; rawMouse_ = cfg.rawMouse;
        vsync_ = cfg.vsync; masterVolume_ = cfg.masterVolume; crosshairSize_ = cfg.crosshairSize; crosshairColor_ = cfg.crosshairColor;
        std::snprintf(nickname_.data(), nickname_.size(), "%s", cfg.nickname.c_str());
    }
    applyVideoSettings();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    menu_.applyStyle();

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 120");

    if (!network_.initialize()) std::cerr << "ENet client creation failed.\n";
    serverBrowser_.initialize();
    serverBrowser_.refresh();
    sound_.initialize();
    sound_.setVolume(masterVolume_);

    if (!map_.load(assetPath("maps/de_dust2.bsp"))) {
        std::cerr << "Could not load maps/de_dust2.bsp, falling back to training map.\n";
        if (!map_.load(assetPath("maps/training.lsmap"))) std::cerr << "Could not load fallback training map.\n";
    }

    predictedMovement_.position = map_.spawnFor(0, 1);
    predictedMovement_.grounded = map_.isGrounded(predictedMovement_.position);
    mapPreviewTexture_ = renderer_.loadBmpTexture(assetPath("maps/de_dust2.bmp"));
    mapDescription_ = readTextFile(assetPath("maps/de_dust2.txt"));
    if (!renderer_.loadGameModels()) {
        std::cerr << "One or more GoldSrc MDL assets could not be loaded; placeholders will be used where necessary.\n";
    }

    weaponController_.reset(glfwGetTime());
    playerAudio_.reset();
    return true;
}

void GameClient::run() {
    double previous = glfwGetTime();
    while (running_ && window_ && !glfwWindowShouldClose(window_)) {
        glfwPollEvents();
        network_.update();

        const double current = glfwGetTime();
        const float dt = static_cast<float>((std::clamp)(current - previous, 0.0, 0.05));
        previous = current;
        if (dt > 0.00001f) {
            const float instant = 1.0f / dt;
            smoothedFps_ = smoothedFps_ <= 1.0f ? instant : smoothedFps_ * 0.92f + instant * 0.08f;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        update(dt);
        render();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window_);
    }
}

void GameClient::shutdown() {
    saveConfig();
    network_.disconnect();
    serverBrowser_.shutdown();
    setMouseCaptured(false);
    sound_.shutdown();
    if (mapPreviewTexture_) {
        renderer_.releaseTexture(mapPreviewTexture_);
        mapPreviewTexture_ = 0;
    }
    renderer_.shutdown();

    if (ImGui::GetCurrentContext()) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
    if (window_) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    glfwTerminate();
}

void GameClient::update(float dt) {
    const double now = glfwGetTime();
    handleNetworkMessages(now);

    if (screen_ == Screen::Servers && network_.welcomed()) {
        const std::uint32_t id = (std::max)(1u, network_.localPlayerId());
        const int team = static_cast<int>(((id - 1u) % 2u) + 1u);
        (void)id;
        (void)team;
        effects_.clear();
        chat_.clear();
        killFeed_.clear();
        notifications_.clear();
        smoothedPlayerInitialized_.fill(false);
        playerAudio_.reset();
        weaponController_.reset(now);
        localRecoilIndex_ = 0;
        lastLocalShotTime_ = 0.0;
        viewPunchYaw_ = 0.0f;
        viewPunchPitch_ = 0.0f;
        lastMatchNumber_ = network_.snapshot().matchNumber;
        joinedServerTime_ = now;
        selectedTeam_ = 0;
        waitingForSpawn_ = true;
        teamMenuOpen_ = true;
        buyMenuOpen_ = false;
        
        
        predictedMovement_ = MovementState{};
        screen_ = Screen::InGame;
        if (!console_.active() && !teamMenuOpen_) setMouseCaptured(true);
    }

    effects_.update(dt);
    weaponController_.update(now, sound_);

    if (screen_ == Screen::InGame) {
        updateInGame(dt);
        updateLocalAudio();
        updateRenderSnapshot(dt);
        if (!network_.connected()) {
            screen_ = Screen::MainMenu;
            chat_.close();
            setMouseCaptured(false);
        }
    } else if (screen_ == Screen::Pause) {
        updateLocalAudio();
        updateRenderSnapshot(dt);
        if (!network_.connected()) {
            screen_ = Screen::MainMenu;
            setMouseCaptured(false);
        }
    }
}

void GameClient::updateInGame(float dt) {
    const double now = glfwGetTime();

    
    
    const float punchDecay = std::exp(-7.5f * (std::clamp)(dt, 0.0f, 0.05f));
    viewPunchYaw_ *= punchDecay;
    viewPunchPitch_ *= punchDecay;

    const bool consoleKeyDown = glfwGetKey(window_, GLFW_KEY_GRAVE_ACCENT) == GLFW_PRESS;
    if (consoleKeyDown && !consoleToggleLatch_) {
        console_.toggle();
        if (console_.active()) { chat_.close(); setMouseCaptured(false); firstMouse_ = true; }
        else { setMouseCaptured(true); firstMouse_ = true; }
    }
    consoleToggleLatch_ = consoleKeyDown;

    
    if (glfwGetKey(window_, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        if (!escapeLatch_) {
            if (console_.active()) {
                console_.close();
                setMouseCaptured(true);
                firstMouse_ = true;
            } else if (chat_.active()) {
                chat_.close();
                firstMouse_ = true;
            } else {
                screen_ = Screen::Pause;
                setMouseCaptured(false);
            }
            escapeLatch_ = true;
        }
    } else {
        escapeLatch_ = false;
    }
    if (screen_ != Screen::InGame) return;

    if (!console_.active() && !teamMenuOpen_ && !buyMenuOpen_) setMouseCaptured(true);

    
    const bool tDown = glfwGetKey(window_, GLFW_KEY_T) == GLFW_PRESS;
    const bool yDown = glfwGetKey(window_, GLFW_KEY_Y) == GLFW_PRESS;
    if (!chat_.active() && !console_.active() && tDown && !teamChatLatch_) chat_.open(ChatScope::Team);
    if (!chat_.active() && !console_.active() && yDown && !globalChatLatch_) chat_.open(ChatScope::Global);
    teamChatLatch_ = tDown;
    globalChatLatch_ = yDown;

    
    const bool hDown = glfwGetKey(window_, GLFW_KEY_H) == GLFW_PRESS;
    if (!chat_.active() && !console_.active() && hDown && !handToggleLatch_) leftHand_ = !leftHand_;
    handToggleLatch_ = hDown;

    
    const bool kDown = glfwGetKey(window_, GLFW_KEY_K) == GLFW_PRESS;
    if (developerMode() && !chat_.active() && !console_.active() && kDown && !cameraToggleLatch_) thirdPerson_ = !thirdPerson_;
    cameraToggleLatch_ = kDown;

    
    
    const bool xDown = glfwGetKey(window_, GLFW_KEY_X) == GLFW_PRESS;
    if (developerMode() && !chat_.active() && !console_.active() && xDown && !autoGroundStrafeLatch_) autoGroundStrafe_ = !autoGroundStrafe_;
    autoGroundStrafeLatch_ = xDown;

    const bool fDown = glfwGetKey(window_, GLFW_KEY_F) == GLFW_PRESS;
    if (!chat_.active() && !console_.active() && fDown && !flashlightLatch_) flashlight_ = !flashlight_;
    flashlightLatch_ = fDown;

    const bool bDown = glfwGetKey(window_, GLFW_KEY_B) == GLFW_PRESS;
    if (!chat_.active() && !console_.active() && bDown && !buyMenuLatch_) {
        const auto* local = localSnapshot();
        const bool canOpen = local && local->buyTimeRemainingMs > 0 && inBuyZone();
        buyMenuOpen_ = canOpen ? !buyMenuOpen_ : false;
        if (!canOpen) notifications_.push(NotificationType::Warning, "Weapon shop is unavailable now.", now);
    }
    buyMenuLatch_ = bDown;

    const bool mDown = glfwGetKey(window_, GLFW_KEY_M) == GLFW_PRESS;
    if (!chat_.active() && !console_.active() && mDown && !teamMenuLatch_) teamMenuOpen_ = !teamMenuOpen_;
    teamMenuLatch_ = mDown;
    if (teamMenuOpen_ || buyMenuOpen_) setMouseCaptured(false);
    else if (!chat_.active() && !console_.active()) setMouseCaptured(true);

    if (!chat_.active() && !console_.active() && !teamMenuOpen_ && !buyMenuOpen_) {
        double mx{}, my{};
        glfwGetCursorPos(window_, &mx, &my);
        if (firstMouse_) {
            lastMouseX_ = mx;
            lastMouseY_ = my;
            firstMouse_ = false;
        }
        const double dx = mx - lastMouseX_;
        const double dy = my - lastMouseY_;
        lastMouseX_ = mx;
        lastMouseY_ = my;

        yaw_ += static_cast<float>(dx) * sensitivity_;
        const float vertical = static_cast<float>(dy) * sensitivity_;
        pitch_ += reverseMouseY_ ? vertical : -vertical;
        pitch_ = (std::clamp)(pitch_, -89.0f, 89.0f);
    } else {
        firstMouse_ = true;
    }

    const bool matchRunning = network_.snapshot().matchPhase == static_cast<std::uint8_t>(MatchPhase::Running);
    const auto* teamPlayer = localSnapshot();
    const bool serverSpawnConfirmed = teamPlayer && teamPlayer->team != 0 && teamPlayer->alive != 0;
    if (serverSpawnConfirmed) {
        selectedTeam_ = teamPlayer->team;
        if (waitingForSpawn_) {
            waitingForSpawn_ = false;
            syncLocalPlayerFromSnapshot();
            weaponController_.reset(now);
            playerAudio_.reset();
            setMouseCaptured(true);
            firstMouse_ = true;
        }
    }
    const bool controlsEnabled = !waitingForSpawn_ && serverSpawnConfirmed
        && !chat_.active() && !console_.active() && !teamMenuOpen_ && !buyMenuOpen_ && matchRunning;

    float forward = 0.0f;
    float right = 0.0f;
    if (controlsEnabled) {
        if (glfwGetKey(window_, GLFW_KEY_W) == GLFW_PRESS) forward += 1.0f;
        if (glfwGetKey(window_, GLFW_KEY_S) == GLFW_PRESS) forward -= 1.0f;
        if (glfwGetKey(window_, GLFW_KEY_D) == GLFW_PRESS) right += 1.0f;
        if (glfwGetKey(window_, GLFW_KEY_A) == GLFW_PRESS) right -= 1.0f;
    }

    const auto* equipped = localSnapshot();
    WeaponId requestedWeapon = equipped ? static_cast<WeaponId>(equipped->weapon) : selectedWeapon_;
    if (controlsEnabled && equipped && (equipped->ownedWeapons & 4u) && glfwGetKey(window_, GLFW_KEY_1) == GLFW_PRESS) requestedWeapon = WeaponId::AK47;
    if (controlsEnabled && equipped && (equipped->ownedWeapons & 2u) && glfwGetKey(window_, GLFW_KEY_2) == GLFW_PRESS) requestedWeapon = WeaponId::Deagle;
    if (controlsEnabled && equipped && (equipped->ownedWeapons & 1u) && glfwGetKey(window_, GLFW_KEY_3) == GLFW_PRESS) requestedWeapon = WeaponId::Knife;
    if (requestedWeapon != selectedWeapon_) {
        const WeaponId previousWeapon = selectedWeapon_;
        selectedWeapon_ = equipped ? static_cast<WeaponId>(equipped->weapon) : requestedWeapon;
        if (previousWeapon != selectedWeapon_) weaponController_.switchWeapon(previousWeapon, selectedWeapon_, now, renderer_, sound_);
    }

    const bool jumpPhysical = controlsEnabled && glfwGetKey(window_, GLFW_KEY_SPACE) == GLFW_PRESS;
    const bool jumpDown = autoBhop_ ? jumpPhysical : (jumpPhysical && !jumpLatch_);
    jumpLatch_ = jumpPhysical;
    const bool duckDown = controlsEnabled && glfwGetKey(window_, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS;
    const bool primaryDown = controlsEnabled && requestedWeapon == selectedWeapon_ && glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    const bool altDown = controlsEnabled && glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    const bool reloadDown = controlsEnabled && requestedWeapon == selectedWeapon_ && selectedWeapon_ != WeaponId::Knife && glfwGetKey(window_, GLFW_KEY_R) == GLFW_PRESS;
    scoreboardHeld_ = !chat_.active() && !console_.active() && glfwGetKey(window_, GLFW_KEY_TAB) == GLFW_PRESS;

    const auto* authoritative = localSnapshot();
    const int fallbackAmmo = selectedWeapon_ == WeaponId::AK47 ? 30 : 7;
    const int fallbackReserve = selectedWeapon_ == WeaponId::AK47 ? 90 : 35;
    const int localAmmo = authoritative ? authoritative->ammo : fallbackAmmo;
    const int localReserve = authoritative ? authoritative->reserveAmmo : fallbackReserve;
    const bool weaponActionAccepted = weaponController_.handleInput(selectedWeapon_, primaryDown, altDown, reloadDown,
        localAmmo, localReserve, now, renderer_, sound_);

    std::uint16_t buttons = 0;
    if (jumpDown) buttons |= ButtonJump;
    if (autoBhop_) buttons |= ButtonAutoBhop;
    if (primaryDown) buttons |= ButtonFire;
    if (altDown) buttons |= ButtonAltFire;
    if (reloadDown) buttons |= ButtonReload;
    if (duckDown) buttons |= ButtonDuck;
    if (developerMode() && autoGroundStrafe_) buttons |= ButtonDevAutoGroundStrafe;

    ClientInputPacket packet{};
    packet.sequence = ++inputSequence_;
    packet.forward = forward;
    packet.right = right;
    packet.yaw = yaw_ + viewPunchYaw_;
    packet.pitch = (std::clamp)(pitch_ + viewPunchPitch_, -89.0f, 89.0f);
    packet.buttons = buttons;
    packet.weapon = static_cast<std::uint8_t>(requestedWeapon);
    packet.shotSeed = packet.sequence * 747796405u + network_.localPlayerId() * 2891336453u;

    
    
    const bool predictedHitscanShot = weaponActionAccepted &&
        (selectedWeapon_ == WeaponId::Deagle || selectedWeapon_ == WeaponId::AK47) &&
        primaryDown && localAmmo > 0;
    if (predictedHitscanShot) {
        const float speed = std::sqrt(predictedMovement_.velocity.x * predictedMovement_.velocity.x + predictedMovement_.velocity.z * predictedMovement_.velocity.z);
        const float spreadRadius = spreadForState(selectedWeapon_, predictedMovement_.grounded, predictedMovement_.ducked, speed);
        const glm::vec2 spread = deterministicSpread(packet.shotSeed, spreadRadius);
        const glm::vec3 direction = applySpreadToAim(packet.yaw, packet.pitch, spread);
        const float eyeHeight = predictedMovement_.ducked ? 1.18f : 1.62f;
        const glm::vec3 origin = predictedMovement_.position + glm::vec3(0.0f, eyeHeight, 0.0f);
        const RaycastHit hit = map_.raycastWorldDetailed(origin, direction, 250.0f);
        if (hit.hit) effects_.addBulletImpact(hit.position, hit.normal);
    }

    network_.sendInput(packet);

    
    
    if (predictedHitscanShot) {
        if (now - lastLocalShotTime_ > (selectedWeapon_ == WeaponId::AK47 ? 0.35 : 0.55)) localRecoilIndex_ = 0;
        const float recoilScale = recoilStanceScale(predictedMovement_.grounded, predictedMovement_.ducked);
        const glm::vec2 kick = deterministicRecoil(selectedWeapon_, packet.shotSeed, localRecoilIndex_++, recoilScale);
        viewPunchYaw_ += kick.x;
        viewPunchPitch_ += kick.y;
        lastLocalShotTime_ = now;
    }

    if (controlsEnabled && authoritative && authoritative->alive) {
        MovementInput localInput{};
        localInput.forward = forward;
        localInput.right = right;
        localInput.yaw = yaw_;
        localInput.jump = jumpDown;
        localInput.duck = duckDown;
        localInput.autoGroundStrafe = developerMode() && autoGroundStrafe_;
        MovementConfig movementConfig{};
        movementConfig.autoBunnyHop = autoBhop_;
        movementConfig.legacyGroundStrafe = localInput.autoGroundStrafe;
        const bool airborne = !predictedMovement_.grounded;
        const float fallSpeed = -predictedMovement_.velocity.y;
        simulateMovement(predictedMovement_, localInput, dt, map_, movementConfig);
        if (airborne && predictedMovement_.grounded && fallSpeed > 3.0f) {
            landingTime_ = glfwGetTime();
            landingStrength_ = (std::min)(0.075f, fallSpeed * 0.003f);
        }
    } else if (!matchRunning) {
        predictedMovement_.velocity = glm::vec3(0.0f);
    }

    if (authoritative && !waitingForSpawn_ && authoritative->team != 0) {
        const glm::vec3 serverPos(authoritative->position.x, authoritative->position.y, authoritative->position.z);
        const glm::vec3 delta = serverPos - predictedMovement_.position;
        const float distance = glm::length(delta);
        if (!authoritative->alive || !matchRunning || distance > 3.0f) {
            predictedMovement_.position = serverPos;
            predictedMovement_.velocity = glm::vec3(authoritative->velocity.x, authoritative->velocity.y, authoritative->velocity.z);
        } else if (distance > 0.45f) {
            
            
            predictedMovement_.position += delta * (std::min)(1.0f, dt * 2.5f);
        }
    }

    const float horizontalSpeed = std::sqrt(predictedMovement_.velocity.x * predictedMovement_.velocity.x
                                          + predictedMovement_.velocity.z * predictedMovement_.velocity.z);
    if (controlsEnabled && horizontalSpeed > 1.4f && predictedMovement_.grounded && now >= nextFootstepSound_) {
        footstepIndex_ = (footstepIndex_ % 4) + 1;
        sound_.play("sounds/pl_step" + std::to_string(footstepIndex_) + ".wav");
        nextFootstepSound_ = now + (horizontalSpeed > 4.2f ? 0.30 : 0.38);
    }
}

void GameClient::updateLocalAudio() {
    const auto* player = localSnapshot();
    if (waitingForSpawn_ || (player && player->team == 0)) return;
    if (playerAudio_.update(player, sound_)) {
        selectedWeapon_ = WeaponId::Deagle;
        weaponController_.reset(glfwGetTime());
        syncLocalPlayerFromSnapshot();
    }
}

void GameClient::updateRenderSnapshot(float dt) {
    renderSnapshot_ = network_.snapshot();
    const float alpha = 1.0f - std::exp(-18.0f * (std::clamp)(dt, 0.0f, 0.05f));

    for (std::uint8_t i = 0; i < renderSnapshot_.playerCount; ++i) {
        auto& player = renderSnapshot_.players[i];
        const std::size_t index = player.id > 0 ? static_cast<std::size_t>(player.id - 1u) : kMaxPlayers;
        if (player.id == network_.localPlayerId()) {
            if (!waitingForSpawn_ && player.team != 0) {
                player.position = {predictedMovement_.position.x, predictedMovement_.position.y, predictedMovement_.position.z};
            }
            continue;
        }
        if (index >= kMaxPlayers) continue;

        const glm::vec3 target(player.position.x, player.position.y, player.position.z);
        if (!smoothedPlayerInitialized_[index] || glm::length(target - smoothedPlayerPositions_[index]) > 4.0f) {
            smoothedPlayerPositions_[index] = target;
            smoothedPlayerInitialized_[index] = true;
        } else {
            smoothedPlayerPositions_[index] += (target - smoothedPlayerPositions_[index]) * alpha;
        }
        player.position = {smoothedPlayerPositions_[index].x, smoothedPlayerPositions_[index].y, smoothedPlayerPositions_[index].z};
    }
}

void GameClient::handleNetworkMessages(double now) {
    for (const auto& line : network_.consumeConsoleOutput()) console_.addLine(line);
    for (const auto& note : network_.consumeNotifications()) notifications_.push(static_cast<NotificationType>(note.notificationType), std::string(note.text, boundedLength(note.text, kNotificationTextLength)), now);
    for (const auto& message : network_.consumeChatMessages()) chat_.add(message, now);

    for (const auto& event : network_.consumeGameEvents()) {
        const auto eventType = static_cast<GameEventType>(event.eventType);
        WeaponId weapon = WeaponId::Deagle;
        if (event.weapon == static_cast<std::uint8_t>(WeaponId::Knife)) weapon = WeaponId::Knife;
        else if (event.weapon == static_cast<std::uint8_t>(WeaponId::AK47)) weapon = WeaponId::AK47;
        const glm::vec3 position(event.position.x, event.position.y, event.position.z);
        const glm::vec3 normal(event.normal.x, event.normal.y, event.normal.z);
        const bool localActor = event.actorId == network_.localPlayerId();

        switch (eventType) {
            case GameEventType::WeaponFire: {
                static double nextRemoteShotSound = 0.0;
                if (!localActor) {
                    const double audioNow = glfwGetTime();
                    if (glm::length(position-predictedMovement_.position)>24.0f || audioNow<nextRemoteShotSound) break;
                    nextRemoteShotSound=audioNow+0.12;
                }
                if (!localActor && weapon == WeaponId::Deagle) {
                    sound_.play("sounds/deagle-1.wav");
                } else if (!localActor && weapon == WeaponId::AK47) {
                    sound_.play((event.serial & 1u) ? "sounds/ak47-1.wav" : "sounds/ak47-2.wav");
                }
                break;
            }
            case GameEventType::ReloadStart:
                if (!localActor && weapon == WeaponId::AK47) sound_.play("sounds/ak47_clipout.wav");
                break;
            case GameEventType::ReloadEnd:
                if (!localActor && weapon == WeaponId::AK47) sound_.play("sounds/ak47_clipin.wav");
                break;
            case GameEventType::KnifeSwing:
                if (!localActor) {
                    sound_.play((event.flags & EventFlagAltFire) != 0 ? "sounds/knife_stab.wav" : "sounds/knife_slash1.wav");
                }
                break;
            case GameEventType::BulletImpact:
                if (weapon == WeaponId::Deagle || weapon == WeaponId::AK47) {
                    if (!localActor) effects_.addBulletImpact(position, normal);
                } else if (localActor) {
                    sound_.play("sounds/knife_hitwall1.wav");
                }
                break;
            case GameEventType::BloodImpact:
                effects_.addBloodImpact(position, normal);
                if (event.targetId == network_.localPlayerId() && !localActor) {
                    for (const auto& actor : renderSnapshot_.players) {
                        if (actor.id != event.actorId) continue;
                        damageDirection_ = glm::vec3(actor.position.x, actor.position.y, actor.position.z) - predictedMovement_.position;
                        directionTime_ = now;
                        break;
                    }
                }
                if (weapon == WeaponId::Knife && localActor) {
                    const int sample = static_cast<int>((event.serial % 4u) + 1u);
                    sound_.play("sounds/knife_hit" + std::to_string(sample) + ".wav");
                }
                break;
            case GameEventType::PlayerKilled:
                killFeed_.add(playerName(event.actorId), playerName(event.targetId), weapon,
                    (event.flags & EventFlagHeadshot) != 0, now);
                break;
            case GameEventType::MatchRestart:
                effects_.clear();
                killFeed_.clear();
                break;
            case GameEventType::BombPlanted:
                notifications_.push(NotificationType::Bomb, playerName(event.actorId) + " planted the bomb.", now);
                break;
            case GameEventType::BombDefused:
                notifications_.push(NotificationType::Bomb, playerName(event.actorId) + " defused the bomb.", now);
                break;
            default:
                break;
        }
    }
}

void GameClient::render() {
    int width{}, height{};
    glfwGetFramebufferSize(window_, &width, &height);

    if (screen_ == Screen::InGame || screen_ == Screen::Pause) {
        const bool overview = waitingForSpawn_ || selectedTeam_ == 0;
        const double visualNow = glfwGetTime();
        if (const auto* local = localSnapshot()) {
            if (!overview && feedbackHealth_ >= 0 && local->health < feedbackHealth_) {
                damageTime_ = visualNow;
                damageStrength_ = (std::min)(0.65f, 0.18f + (feedbackHealth_ - local->health) * 0.012f);
            }
            feedbackHealth_ = local->health;
        } else feedbackHealth_ = -1;
        glm::vec3 camera = overview ? calculateOverviewCameraPosition() : calculateCameraPosition();
        const float landingAge = static_cast<float>(visualNow - landingTime_);
        if (!overview && landingShake_ && landingAge >= 0 && landingAge < 0.35f)
            camera.y -= landingStrength_ * std::sin(landingAge / 0.35f * 3.14159265f);
        renderer_.setGraphicsEffects(ssao_, bloom_, fxaa_, shadows_);
        const float renderYaw = overview ? 0.0f : yaw_ + viewPunchYaw_;
        const float renderPitch = overview ? -89.0f : (std::clamp)(pitch_ + viewPunchPitch_, -89.0f, 89.0f);
        renderer_.begin3D(width, height, fov_, camera, renderYaw, renderPitch);
        renderer_.drawWorld(map_, flashlight_ && !overview && !thirdPerson_);
        renderer_.drawPlayers(renderSnapshot_, network_.localPlayerId(), thirdPerson_ && developerMode());
        renderer_.drawEffects(effects_);
        renderer_.finish3D();
        if (screen_ == Screen::InGame && !overview) {
            if (!thirdPerson_ || !developerMode()) {
                renderer_.drawViewWeapon(selectedWeapon_, weaponController_.playback(glfwGetTime()), leftHand_);
            }
            const float speed = std::sqrt(predictedMovement_.velocity.x * predictedMovement_.velocity.x + predictedMovement_.velocity.z * predictedMovement_.velocity.z);
            float spreadVisual = selectedWeapon_ == WeaponId::Knife ? 0.0f : spreadForState(selectedWeapon_, predictedMovement_.grounded, predictedMovement_.ducked, speed);
            spreadVisual += std::abs(viewPunchPitch_) * 0.20f;
            renderer_.drawCrosshair(width, height, selectedWeapon_, spreadVisual, crosshairSize_, crosshairColor_);

        }

        if (!overview && damageFeedback_) {
            const float fade = (std::max)(0.0f, 1.0f - static_cast<float>(visualNow - damageTime_) / 0.65f);
            const ImVec2 screen = ImGui::GetIO().DisplaySize;
            auto* draw = ImGui::GetBackgroundDrawList();
            const ImU32 red = IM_COL32(180, 12, 8, static_cast<int>(255 * fade * damageStrength_));
            const ImU32 clear = IM_COL32(180, 12, 8, 0);
            const float x = screen.x * 0.15f, y = screen.y * 0.15f;
            draw->AddRectFilledMultiColor(ImVec2(0,0),ImVec2(screen.x,y),red,red,clear,clear);
            draw->AddRectFilledMultiColor(ImVec2(0,screen.y-y),screen,clear,clear,red,red);
            draw->AddRectFilledMultiColor(ImVec2(0,0),ImVec2(x,screen.y),red,clear,clear,red);
            draw->AddRectFilledMultiColor(ImVec2(screen.x-x,0),screen,clear,red,red,clear);
            const float df = (std::max)(0.0f,1.0f-static_cast<float>(visualNow-directionTime_)/0.85f);
            if (df > 0 && glm::length(damageDirection_) > 0.01f) {
                const auto forward = aimDirection(yaw_,0.0f);
                const glm::vec3 right(-forward.z,0,forward.x);
                const float angle = std::atan2(glm::dot(damageDirection_,right),glm::dot(damageDirection_,forward));
                const ImVec2 center(screen.x*0.5f,screen.y*0.5f);
                const float radius = (std::min)(screen.x,screen.y)*0.12f;
                draw->PathArcTo(center,radius,angle-1.5708f-0.24f,angle-1.5708f+0.24f,16);
                draw->PathStroke(IM_COL32(255,55,35,static_cast<int>(df*230)),0,4.0f);
            }
        }
        if (!overview) {
            hud_.renderHud(network_, localSnapshot(), selectedWeapon_);
            radar_.render(mapPreviewTexture_, map_, renderSnapshot_, network_.localPlayerId());
        }
        killFeed_.render(glfwGetTime());
        notifications_.render(glfwGetTime());
        if (!overview && scoreboardHeld_) hud_.renderScoreboard(network_);

        if (!overview && developerMode() && debugEnabled_) {
            DebugOverlayStats stats{};
            stats.fps = smoothedFps_;
            stats.decals = effects_.decalCount();
            stats.particles = effects_.particleCount();
            stats.objects = map_.surfaces().size() + renderSnapshot_.playerCount + stats.decals + stats.particles;
            stats.thirdPerson = thirdPerson_;
            stats.leftHand = leftHand_;
            stats.autoGroundStrafe = autoGroundStrafe_;
            stats.autoBhop = autoBhop_;
            stats.ducked = predictedMovement_.ducked;
            stats.speed = std::sqrt(predictedMovement_.velocity.x * predictedMovement_.velocity.x + predictedMovement_.velocity.z * predictedMovement_.velocity.z);
            debugOverlay_.render(network_, map_, stats);
        }

        if (screen_ == Screen::InGame) {
            if (const auto team = gameMenus_.renderTeamSelect(teamMenuOpen_)) {
                selectedTeam_ = *team;
                waitingForSpawn_ = true;
                network_.sendTeamSelect(*team);
                teamMenuOpen_ = false;
                buyMenuOpen_ = false;
                
                
                setMouseCaptured(false);
                firstMouse_ = true;
            }
            const auto* local = localSnapshot();
            const double buyRemaining = local ? static_cast<double>(local->buyTimeRemainingMs) / 1000.0 : 0.0;
            const int money = local ? local->money : 0;
            if (const auto purchase = gameMenus_.renderBuyMenu(buyMenuOpen_, buyRemaining, inBuyZone(), money)) {
                network_.sendBuyRequest(purchase->itemType, purchase->weapon); buyMenuOpen_ = false; setMouseCaptured(true); firstMouse_ = true;
            }
            if (const auto submission = chat_.render(glfwGetTime())) {
                network_.sendChat(submission->scope, submission->text);
                firstMouse_ = true;
            }
            console_.render([this](const std::string& command) { executeConsoleCommand(command); });
        }
        if (screen_ == Screen::Pause) {
            switch (menu_.renderPauseMenu()) {
                case PauseMenuAction::Resume:
                    screen_ = Screen::InGame;
                    setMouseCaptured(true);
                    break;
                case PauseMenuAction::Settings:
                    openSettings(true);
                    break;
                case PauseMenuAction::Disconnect:
                    network_.disconnect();
                    screen_ = Screen::MainMenu;
                    setMouseCaptured(false);
                    break;
                default: break;
            }
        }
        return;
    }

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    switch (screen_) {
        case Screen::MainMenu: {
            switch (menu_.renderMainMenu(nickname_.data())) {
                case MainMenuAction::Servers: serverBrowser_.refresh(); screen_ = Screen::Servers; break;
                case MainMenuAction::Settings: openSettings(false); break;
                case MainMenuAction::Quit: running_ = false; break;
                default: break;
            }
            break;
        }
        case Screen::Servers: {
            const auto navigation = menu_.renderMainMenu(nickname_.data(), 1);
            if (navigation == MainMenuAction::Quit) { running_ = false; break; }
            if (navigation == MainMenuAction::Home) { network_.disconnect(); screen_ = Screen::MainMenu; break; }
            if (navigation == MainMenuAction::Settings) { openSettings(false); break; }
            const auto action = menu_.renderServers(
                nickname_.data(), nickname_.size(), serverAddress_.data(), serverAddress_.size(),
                serverBrowser_.entries());
            if (action == ServerMenuAction::Connect) connectRequested();
            if (action == ServerMenuAction::Refresh) serverBrowser_.refresh();
            if (action == ServerMenuAction::Back) {
                network_.disconnect();
                screen_ = Screen::MainMenu;
            }
            break;
        }
        case Screen::Settings: {
            if (!settingsFromPause_) {
                const auto navigation = menu_.renderMainMenu(nickname_.data(), 4);
                if (navigation == MainMenuAction::Quit) { running_ = false; break; }
                if (navigation == MainMenuAction::Home) { screen_ = Screen::MainMenu; break; }
                if (navigation == MainMenuAction::Servers) { serverBrowser_.refresh(); screen_ = Screen::Servers; break; }
            }
            const bool oldRawMouse = rawMouse_;
            const bool oldVsync = vsync_;
            const float oldVolume = masterVolume_;
            const MenuSettingsBinding binding{
                nickname_.data(), nickname_.size(), &sensitivity_, &reverseMouseY_, &rawMouse_,
                &masterVolume_, &vsync_, &crosshairSize_, &crosshairColor_.x, &ssao_, &bloom_, &fxaa_, &shadows_, &damageFeedback_, &landingShake_};
            const auto action = menu_.renderSettings(binding);
            if (oldVolume != masterVolume_) sound_.setVolume(masterVolume_);
            if (oldVsync != vsync_) applyVideoSettings();
            if (oldRawMouse != rawMouse_ && mouseCaptured_ && glfwRawMouseMotionSupported()) {
                glfwSetInputMode(window_, GLFW_RAW_MOUSE_MOTION, rawMouse_ ? GLFW_TRUE : GLFW_FALSE);
            }
            if (action == SettingsMenuAction::Apply || action == SettingsMenuAction::Accept) {
                sound_.setVolume(masterVolume_);
                applyVideoSettings();
                saveConfig();
            }
            if (action == SettingsMenuAction::Accept || action == SettingsMenuAction::Cancel) {
                screen_ = settingsFromPause_ ? Screen::Pause : Screen::MainMenu;
            }
            break;
        }
        default: break;
    }
}


void GameClient::setMouseCaptured(bool captured) {
    if (!window_ || mouseCaptured_ == captured) return;
    mouseCaptured_ = captured;
    firstMouse_ = true;
    glfwSetInputMode(window_, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (glfwRawMouseMotionSupported()) {
        glfwSetInputMode(window_, GLFW_RAW_MOUSE_MOTION, (captured && rawMouse_) ? GLFW_TRUE : GLFW_FALSE);
    }
}

void GameClient::connectRequested() {
    saveConfig();
    const auto [host, port] = parseAddress(serverAddress_.data());
    network_.connectTo(host, port, nickname_.data());
}

void GameClient::syncLocalPlayerFromSnapshot() {
    if (const auto* p = localSnapshot()) {
        predictedMovement_.position = glm::vec3(p->position.x, p->position.y, p->position.z);
        predictedMovement_.velocity = glm::vec3(p->velocity.x, p->velocity.y, p->velocity.z);
        predictedMovement_.grounded = map_.isGrounded(predictedMovement_.position);
        predictedMovement_.ducked = p->ducked != 0;
        predictedMovement_.duckAmount = predictedMovement_.ducked ? 1.0f : 0.0f;
        if (p->weapon == static_cast<std::uint8_t>(WeaponId::Knife)) selectedWeapon_ = WeaponId::Knife;
        else if (p->weapon == static_cast<std::uint8_t>(WeaponId::AK47)) selectedWeapon_ = WeaponId::AK47;
        else selectedWeapon_ = WeaponId::Deagle;
    }
}

const PlayerSnapshot* GameClient::localSnapshot() const {
    const auto& snap = network_.snapshot();
    for (std::uint8_t i = 0; i < snap.playerCount; ++i) {
        if (snap.players[i].id == network_.localPlayerId()) return &snap.players[i];
    }
    return nullptr;
}

const PlayerSnapshot* GameClient::playerById(std::uint32_t id) const {
    const auto& snap = network_.snapshot();
    for (std::uint8_t i = 0; i < snap.playerCount; ++i) {
        if (snap.players[i].id == id) return &snap.players[i];
    }
    return nullptr;
}

std::string GameClient::playerName(std::uint32_t id) const {
    if (const auto* player = playerById(id)) {
        return std::string(player->name, boundedLength(player->name, kPlayerNameLength));
    }
    return "Player";
}

glm::vec3 GameClient::calculateCameraPosition() const {
    const float eyeHeight = 1.62f - 0.44f * predictedMovement_.duckAmount;
    const glm::vec3 eye = predictedMovement_.position + glm::vec3(0.0f, eyeHeight, 0.0f);
    if (!thirdPerson_ || !developerMode()) return eye;

    const glm::vec3 forward = aimDirection(yaw_ + viewPunchYaw_, pitch_ + viewPunchPitch_);
    const glm::vec3 target = predictedMovement_.position + glm::vec3(0.0f, 1.42f - 0.44f * predictedMovement_.duckAmount, 0.0f);
    const glm::vec3 desired = target - forward * 3.35f + glm::vec3(0.0f, 0.32f, 0.0f);
    glm::vec3 delta = desired - target;
    const float distance = glm::length(delta);
    if (distance <= 0.001f) return desired;
    delta /= distance;
    const RaycastHit hit = map_.raycastWorldDetailed(target, delta, distance);
    const float allowed = hit.hit ? (std::max)(0.25f, hit.distance - 0.12f) : distance;
    return target + delta * allowed;
}

glm::vec3 GameClient::calculateOverviewCameraPosition() const {
    if (map_.surfaces().empty()) return glm::vec3(0.0f, 24.0f, 0.0f);
    glm::vec3 mn(1.0e9f), mx(-1.0e9f);
    for (const auto& surface : map_.surfaces()) {
        for (const auto& vertex : surface.vertices) {
            mn.x = (std::min)(mn.x, vertex.position.x); mn.y = (std::min)(mn.y, vertex.position.y); mn.z = (std::min)(mn.z, vertex.position.z);
            mx.x = (std::max)(mx.x, vertex.position.x); mx.y = (std::max)(mx.y, vertex.position.y); mx.z = (std::max)(mx.z, vertex.position.z);
        }
    }
    const glm::vec3 center = (mn + mx) * 0.5f;
    const float span = (std::max)(mx.x - mn.x, mx.z - mn.z);
    return glm::vec3(center.x, mx.y + (std::max)(12.0f, span * 0.72f), center.z);
}

bool GameClient::developerMode() const {
    return std::string(nickname_.data()) == "D4NTE";
}

void GameClient::openSettings(bool fromPause) {
    settingsFromPause_ = fromPause;
    screen_ = Screen::Settings;
    setMouseCaptured(false);
}

void GameClient::executeConsoleCommand(const std::string& command) {
    std::istringstream stream(command);
    std::string name; stream >> name;
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    auto readBool = [&stream](bool& out) -> bool {
        std::string v; if (!(stream >> v)) return false;
        std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
        if (v == "true" || v == "1" || v == "on") { out = true; return true; }
        if (v == "false" || v == "0" || v == "off") { out = false; return true; }
        return false;
    };

    if (name == "ls_help") {
        console_.addLine("LegacyStrike commands:");
        console_.addLine("ls_restartgame");
        console_.addLine("ls_autobh true/false");
        console_.addLine("ls_autogs true/false");
        console_.addLine("ls_debug true/false");
        console_.addLine("ls_giveammo <ak47|deagle>");
        console_.addLine("ls_giveweapon <ak47|deagle|knife>");
        console_.addLine("ls_bots - bot command list");
        return;
    }
    if (name == "ls_bots") {
        console_.addLine("Bot commands: ls_bots_addct, ls_bots_addt, ls_bots_removect, ls_bots_removet, ls_bots_ai true/false");
        return;
    }
    if (name == "ls_autobh") { bool v{}; if (readBool(v)) { autoBhop_=v; console_.addLine(std::string("autobh: ")+(v?"true":"false")); } else console_.addLine("usage: ls_autobh true/false"); return; }
    if (name == "ls_autogs") { bool v{}; if (!developerMode()) { console_.addLine("developer command only"); return; } if (readBool(v)) { autoGroundStrafe_=v; console_.addLine(std::string("autogs: ")+(v?"true":"false")); } else console_.addLine("usage: ls_autogs true/false"); return; }
    if (name == "ls_debug") { bool v{}; if (readBool(v)) { debugEnabled_=v; console_.addLine(std::string("debug: ")+(v?"true":"false")); } else console_.addLine("usage: ls_debug true/false"); return; }

    if (name.rfind("ls_", 0) == 0) {
        if (!network_.connected()) console_.addLine("not connected to a server");
        else network_.sendConsoleCommand(command);
        return;
    }
    console_.addLine("Unknown command. Type ls_help.");
}

void GameClient::saveConfig() {
    ClientConfigData cfg{}; cfg.sensitivity=sensitivity_; cfg.reverseMouseY=reverseMouseY_; cfg.rawMouse=rawMouse_; cfg.vsync=vsync_; cfg.masterVolume=masterVolume_; cfg.crosshairSize=crosshairSize_; cfg.crosshairColor=crosshairColor_; cfg.nickname=nickname_.data(); ClientConfig::save(cfg);
}

bool GameClient::inBuyZone() const {
    const auto* p = localSnapshot(); if(!p || p->team==0) return false;
    const glm::vec3 here = predictedMovement_.position;
    for (const auto& sp : map_.spawns()) { if(sp.team!=0 && sp.team!=p->team) continue; glm::vec3 d=here-sp.position; d.y=0.0f; if(glm::length(d)<4.2f) return true; }
    return false;
}

void GameClient::applyVideoSettings() {
    if (window_) glfwSwapInterval(vsync_ ? 1 : 0);
}

} 
