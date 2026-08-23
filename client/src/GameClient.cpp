#include "GameClient.hpp"

#include "LegacyStrike/Protocol.hpp"
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace LegacyStrike {
namespace {

std::pair<std::string, std::uint16_t> parseAddress(const std::string& value) {
    const auto colon = value.rfind(':');
    if (colon == std::string::npos) return {value, kDefaultPort};
    const std::string host = value.substr(0, colon);
    const int parsed = std::atoi(value.substr(colon + 1).c_str());
    const auto port = static_cast<std::uint16_t>(std::clamp(parsed, 1, 65535));
    return {host.empty() ? "127.0.0.1" : host, port};
}

std::string readTextFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

const char* weaponName(WeaponId id) {
    return id == WeaponId::Knife ? "NOZ" : "DESERT EAGLE";
}

} // namespace

bool GameClient::initialize() {
    if (!glfwInit()) {
        std::cerr << "GLFW initialization failed.\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_SAMPLES, 4);

    window_ = glfwCreateWindow(1280, 720, "LegacyStrike 0.2.1", nullptr, nullptr);
    if (!window_) {
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window_);
    applyVideoSettings();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    applyStyle();

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 120");

    if (!network_.initialize()) {
        std::cerr << "ENet client creation failed.\n";
    }
    sound_.initialize();
    sound_.setVolume(masterVolume_);

    if (!map_.load(assetPath("maps/de_dust2.bsp"))) {
        std::cerr << "Could not load maps/de_dust2.bsp, falling back to training map.\n";
        if (!map_.load(assetPath("maps/training.lsmap"))) {
            std::cerr << "Could not load fallback training map.\n";
        }
    }

    predictedMovement_.position = map_.spawnFor(0, 1);
    predictedMovement_.grounded = map_.isGrounded(predictedMovement_.position);
    mapPreviewTexture_ = renderer_.loadBmpTexture(assetPath("maps/de_dust2.bmp"));
    mapDescription_ = readTextFile(assetPath("maps/de_dust2.txt"));
    if (!renderer_.loadGameModels()) {
        std::cerr << "One or more GoldSrc MDL assets could not be loaded; placeholders will be used where necessary.\n";
    }
    return true;
}

void GameClient::run() {
    double previous = glfwGetTime();
    while (running_ && window_ && !glfwWindowShouldClose(window_)) {
        glfwPollEvents();
        network_.update();

        const double current = glfwGetTime();
        const float dt = static_cast<float>(std::clamp(current - previous, 0.0, 0.05));
        previous = current;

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
    network_.disconnect();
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
    if (screen_ == Screen::Servers && network_.welcomed()) {
        const std::uint32_t id = std::max<std::uint32_t>(1u, network_.localPlayerId());
        const int team = static_cast<int>(((id - 1u) % 2u) + 1u);
        predictedMovement_.position = map_.spawnFor(id - 1u, team);
        predictedMovement_.grounded = map_.isGrounded(predictedMovement_.position);
        syncLocalPlayerFromSnapshot();
        lastHealth_ = 100;
        lastAlive_ = true;
        screen_ = Screen::InGame;
        setMouseCaptured(true);
    }

    if (screen_ == Screen::InGame) {
        updateInGame(dt);
        updateLocalAudio();
        if (!network_.connected()) {
            screen_ = Screen::MainMenu;
            setMouseCaptured(false);
        }
    } else if (screen_ == Screen::Pause) {
        updateLocalAudio();
        if (!network_.connected()) {
            screen_ = Screen::MainMenu;
            setMouseCaptured(false);
        }
    }
}

void GameClient::updateInGame(float dt) {
    if (glfwGetKey(window_, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        if (!escapeLatch_) {
            screen_ = Screen::Pause;
            firing_ = false;
            altFiring_ = false;
            reloading_ = false;
            setMouseCaptured(false);
            escapeLatch_ = true;
        }
    } else {
        escapeLatch_ = false;
    }

    if (screen_ != Screen::InGame) return;

    setMouseCaptured(true);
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
    pitch_ = std::clamp(pitch_, -89.0f, 89.0f);

    float forward = 0.0f;
    float right = 0.0f;
    if (glfwGetKey(window_, GLFW_KEY_W) == GLFW_PRESS) forward += 1.0f;
    if (glfwGetKey(window_, GLFW_KEY_S) == GLFW_PRESS) forward -= 1.0f;
    if (glfwGetKey(window_, GLFW_KEY_D) == GLFW_PRESS) right += 1.0f;
    if (glfwGetKey(window_, GLFW_KEY_A) == GLFW_PRESS) right -= 1.0f;

    // Classic CS slots: 2 = pistol, 3 = knife. 1 also selects Deagle for convenience
    // while there is no primary weapon in this prototype.
    if (glfwGetKey(window_, GLFW_KEY_1) == GLFW_PRESS || glfwGetKey(window_, GLFW_KEY_2) == GLFW_PRESS) {
        if (selectedWeapon_ != WeaponId::Deagle) sound_.play("sounds/deagle-2.wav");
        selectedWeapon_ = WeaponId::Deagle;
    }
    if (glfwGetKey(window_, GLFW_KEY_3) == GLFW_PRESS) {
        if (selectedWeapon_ != WeaponId::Knife) sound_.play("sounds/knife_deploy1.wav");
        selectedWeapon_ = WeaponId::Knife;
    }

    std::uint16_t buttons = 0;
    if (glfwGetKey(window_, GLFW_KEY_SPACE) == GLFW_PRESS) buttons |= ButtonJump;
    firing_ = glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    altFiring_ = glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    if (firing_) buttons |= ButtonFire;
    if (altFiring_) buttons |= ButtonAltFire;
    reloading_ = selectedWeapon_ == WeaponId::Deagle && glfwGetKey(window_, GLFW_KEY_R) == GLFW_PRESS;
    if (reloading_) buttons |= ButtonReload;
    scoreboardHeld_ = glfwGetKey(window_, GLFW_KEY_TAB) == GLFW_PRESS;

    ClientInputPacket packet{};
    packet.sequence = ++inputSequence_;
    packet.forward = forward;
    packet.right = right;
    packet.yaw = yaw_;
    packet.pitch = pitch_;
    packet.buttons = buttons;
    packet.weapon = static_cast<std::uint8_t>(selectedWeapon_);
    network_.sendInput(packet);

    const auto* authoritative = localSnapshot();
    if (!authoritative || authoritative->alive) {
        MovementInput localInput{};
        localInput.forward = forward;
        localInput.right = right;
        localInput.yaw = yaw_;
        localInput.jump = (buttons & ButtonJump) != 0;
        simulateMovement(predictedMovement_, localInput, dt, map_);
    }

    if (authoritative) {
        const glm::vec3 serverPos(authoritative->position.x, authoritative->position.y, authoritative->position.z);
        const glm::vec3 delta = serverPos - predictedMovement_.position;
        const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        if (!authoritative->alive || distance > 1.5f) predictedMovement_.position = serverPos;
        else predictedMovement_.position += delta * (std::min)(1.0f, dt * 8.0f);
    }

    const double now = glfwGetTime();
    if ((firing_ || altFiring_) && now >= nextLocalWeaponSound_) {
        if (selectedWeapon_ == WeaponId::Deagle) {
            if (firing_ && (!authoritative || authoritative->ammo > 0)) {
                sound_.play("sounds/deagle-1.wav");
                nextLocalWeaponSound_ = now + 0.225;
            }
        } else {
            sound_.play(altFiring_ ? "sounds/knife_stab.wav" : (footstepIndex_ % 2 ? "sounds/knife_slash1.wav" : "sounds/knife_slash2.wav"));
            nextLocalWeaponSound_ = now + (altFiring_ ? 0.85 : 0.42);
        }
    }

    const float horizontalSpeed = std::sqrt(predictedMovement_.velocity.x * predictedMovement_.velocity.x
                                          + predictedMovement_.velocity.z * predictedMovement_.velocity.z);
    if (horizontalSpeed > 1.4f && predictedMovement_.grounded && now >= nextFootstepSound_) {
        footstepIndex_ = (footstepIndex_ % 4) + 1;
        sound_.play("sounds/pl_step" + std::to_string(footstepIndex_) + ".wav");
        nextFootstepSound_ = now + (horizontalSpeed > 4.2f ? 0.30 : 0.38);
    }
}

void GameClient::updateLocalAudio() {
    const auto* p = localSnapshot();
    if (!p) return;

    if (p->alive && p->health < lastHealth_) {
        const int selector = (p->health / 7) % 5;
        static const char* pain[] = {
            "sounds/pl_pain2.wav", "sounds/pl_pain4.wav", "sounds/pl_pain5.wav", "sounds/pl_pain6.wav", "sounds/pl_pain7.wav"
        };
        sound_.play(pain[selector]);
    }
    if (!p->alive && lastAlive_) sound_.play("sounds/die1.wav");
    if (p->alive && !lastAlive_) {
        selectedWeapon_ = WeaponId::Deagle;
        nextLocalWeaponSound_ = 0.0;
    }

    lastHealth_ = p->health;
    lastAlive_ = p->alive != 0;
}

void GameClient::render() {
    int width{}, height{};
    glfwGetFramebufferSize(window_, &width, &height);

    if (screen_ == Screen::InGame || screen_ == Screen::Pause) {
        const glm::vec3 camera = predictedMovement_.position + glm::vec3(0.0f, 1.62f, 0.0f);
        renderer_.begin3D(width, height, fov_, camera, yaw_, pitch_);
        renderer_.drawWorld(map_);
        renderer_.drawPlayers(network_.snapshot(), network_.localPlayerId());
        if (screen_ == Screen::InGame) {
            renderer_.drawViewWeapon(selectedWeapon_, firing_, altFiring_, reloading_);
            renderer_.drawCrosshair(width, height);
        }
        renderHud();
        if (scoreboardHeld_) renderScoreboard();
        if (screen_ == Screen::Pause) renderPauseMenu();
        return;
    }

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    switch (screen_) {
        case Screen::MainMenu: renderMainMenu(); break;
        case Screen::Servers: renderServers(); break;
        case Screen::Settings: renderSettings(); break;
        default: break;
    }
}

bool GameClient::classicMenuItem(const char* label, float width) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float height = 29.0f;
    ImGui::InvisibleButton(label, ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    const bool pressed = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    const ImU32 color = ImGui::GetColorU32(hovered ? ImVec4(0.96f, 0.78f, 0.34f, 1.0f) : ImVec4(0.80f, 0.80f, 0.72f, 1.0f));
    ImGui::GetWindowDrawList()->AddText(ImVec2(pos.x + 2.0f, pos.y + 5.0f), color, label);
    return pressed;
}

bool GameClient::classicDialogButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.25f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.34f, 0.35f, 0.27f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.18f, 0.19f, 0.15f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.52f, 0.53f, 0.42f, 1.0f));
    const bool result = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    return result;
}

void GameClient::renderMainMenu() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##legacy_main", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

    const float blockY = (std::max)(40.0f, io.DisplaySize.y - 285.0f);
    ImGui::SetCursorPos(ImVec2(46.0f, blockY));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.84f, 0.78f, 0.56f, 1.0f));
    ImGui::SetWindowFontScale(1.70f);
    ImGui::TextUnformatted("LEGACYSTRIKE");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();
    ImGui::SetCursorPosX(48.0f);
    ImGui::TextColored(ImVec4(0.48f, 0.49f, 0.42f, 1.0f), "classic tactical multiplayer");
    ImGui::Dummy(ImVec2(0.0f, 8.0f));

    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("GRAJ / SERWERY")) screen_ = Screen::Servers;
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("USTAWIENIA")) openSettings(false);
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("WYJSCIE")) running_ = false;

    ImGui::SetCursorPos(ImVec2(48.0f, io.DisplaySize.y - 30.0f));
    ImGui::TextColored(ImVec4(0.36f, 0.37f, 0.32f, 1.0f), "LegacyStrike 0.2.1  |  open source prototype");
    ImGui::End();
}

void GameClient::renderServers() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(760.0f, 500.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.105f, 0.11f, 0.085f, 0.985f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.47f, 0.48f, 0.37f, 1.0f));
    ImGui::Begin("##servers", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    ImGui::TextColored(ImVec4(0.88f, 0.86f, 0.72f, 1.0f), "SERWERY");
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.68f, 0.69f, 0.56f, 1.0f), "Bezposrednie polaczenie");
    ImGui::Dummy(ImVec2(0, 5));

    ImGui::BeginChild("##server_left", ImVec2(370, 360), true);
    ImGui::TextUnformatted("Nazwa gracza:");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##nick", nickname_.data(), nickname_.size());
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextUnformatted("Adres serwera:");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##server", serverAddress_.data(), serverAddress_.size());
    ImGui::TextDisabled("np. 127.0.0.1:27015");
    ImGui::Dummy(ImVec2(0, 12));
    ImGui::Text("Mapa: %s", map_.name().c_str());
    ImGui::Text("Status: %s", network_.statusText().c_str());
    ImGui::Dummy(ImVec2(0, 10));
    ImGui::TextWrapped("%s", mapDescription_.empty() ? "de_dust2.bsp" : mapDescription_.c_str());
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##server_right", ImVec2(340, 360), true);
    ImGui::TextUnformatted("de_dust2");
    if (mapPreviewTexture_) {
        ImGui::Image(reinterpret_cast<ImTextureID>(static_cast<intptr_t>(mapPreviewTexture_)), ImVec2(320, 240));
    } else {
        ImGui::Dummy(ImVec2(320, 240));
        ImGui::TextDisabled("Brak podgladu mapy");
    }
    ImGui::TextDisabled("BSP30 / GoldSrc compatible asset");
    ImGui::EndChild();

    ImGui::Separator();
    if (classicDialogButton("POLACZ", ImVec2(105, 27))) connectRequested();
    ImGui::SameLine();
    if (classicDialogButton("WSTECZ", ImVec2(105, 27))) {
        network_.disconnect();
        screen_ = Screen::MainMenu;
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
}

void GameClient::renderSettings() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(690.0f, 485.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.105f, 0.11f, 0.085f, 0.985f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.47f, 0.48f, 0.37f, 1.0f));
    ImGui::Begin("##options", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    ImGui::TextColored(ImVec4(0.88f, 0.86f, 0.72f, 1.0f), "OPCJE");
    ImGui::Separator();

    const char* tabs[] = {"MULTIPLAYER", "KLAWIATURA", "MYSZ", "DZWIEK", "WIDEO"};
    for (int i = 0; i < 5; ++i) {
        if (i) ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, i == settingsTab_ ? ImVec4(0.34f, 0.35f, 0.27f, 1.0f) : ImVec4(0.20f, 0.21f, 0.17f, 1.0f));
        if (ImGui::Button(tabs[i], ImVec2(122, 26))) settingsTab_ = i;
        ImGui::PopStyleColor();
    }

    ImGui::Dummy(ImVec2(0, 8));
    ImGui::BeginChild("##option_body", ImVec2(0, 335), true);
    if (settingsTab_ == 0) {
        ImGui::TextUnformatted("Nazwa gracza");
        ImGui::SetNextItemWidth(310);
        ImGui::InputText("##settings_nick", nickname_.data(), nickname_.size());
        ImGui::Dummy(ImVec2(0, 12));
        ImGui::TextDisabled("Ustawienia sieciowe i avatar pojawia sie w kolejnych wersjach.");
    } else if (settingsTab_ == 1) {
        if (ImGui::BeginTable("##binds", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupColumn("AKCJA");
            ImGui::TableSetupColumn("KLAWISZ");
            const char* binds[][2] = {
                {"Do przodu", "W"}, {"Do tylu", "S"}, {"W lewo", "A"}, {"W prawo", "D"},
                {"Skok", "SPACE"}, {"Przeladowanie", "R"}, {"Pistolet", "2"}, {"Noz", "3"}, {"Tabela wynikow", "TAB"}
            };
            for (const auto& row : binds) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(row[0]);
                ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(row[1]);
            }
            ImGui::EndTable();
        }
    } else if (settingsTab_ == 2) {
        ImGui::TextUnformatted("Czulosc myszy");
        ImGui::SetNextItemWidth(360);
        ImGui::SliderFloat("##sensitivity", &sensitivity_, 0.02f, 0.30f, "%.2f");
        ImGui::Checkbox("Odwroc os pionowa myszy", &reverseMouseY_);
        if (ImGui::Checkbox("Surowe wejscie myszy (raw input)", &rawMouse_)) {
            if (mouseCaptured_ && glfwRawMouseMotionSupported())
                glfwSetInputMode(window_, GLFW_RAW_MOUSE_MOTION, rawMouse_ ? GLFW_TRUE : GLFW_FALSE);
        }
        ImGui::Dummy(ImVec2(0, 10));
        ImGui::TextDisabled("Domyslnie: ruch myszy w lewo/prawo i gora/dol odpowiada temu samemu kierunkowi kamery.");
    } else if (settingsTab_ == 3) {
        ImGui::TextUnformatted("Glosnosc glowna");
        ImGui::SetNextItemWidth(360);
        float volumePercent = masterVolume_ * 100.0f;
        if (ImGui::SliderFloat("##volume", &volumePercent, 0.0f, 100.0f, "%.0f%%", ImGuiSliderFlags_None)) {
            masterVolume_ = volumePercent / 100.0f;
            sound_.setVolume(masterVolume_);
        }
        ImGui::TextDisabled("W v0.2.1 dzwieki WAV sa obslugiwane natywnie na Windows.");
    } else if (settingsTab_ == 4) {
        ImGui::TextUnformatted("Pole widzenia (FOV)");
        ImGui::SetNextItemWidth(360);
        ImGui::SliderFloat("##fov", &fov_, 70.0f, 110.0f, "%.0f");
        if (ImGui::Checkbox("Synchronizacja pionowa (VSync)", &vsync_)) applyVideoSettings();
        ImGui::Text("Rozdzielczosc okna: dynamiczna");
        ImGui::TextDisabled("Pelny wybor rozdzielczosci i fullscreen dodamy w kolejnym kroku.");
    }
    ImGui::EndChild();

    if (classicDialogButton("OK", ImVec2(95, 27))) {
        sound_.setVolume(masterVolume_);
        applyVideoSettings();
        screen_ = settingsFromPause_ ? Screen::Pause : Screen::MainMenu;
    }
    ImGui::SameLine();
    if (classicDialogButton("ANULUJ", ImVec2(95, 27))) screen_ = settingsFromPause_ ? Screen::Pause : Screen::MainMenu;
    ImGui::SameLine();
    if (classicDialogButton("ZASTOSUJ", ImVec2(105, 27))) {
        sound_.setVolume(masterVolume_);
        applyVideoSettings();
    }

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
}

void GameClient::renderPauseMenu() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::SetNextWindowBgAlpha(0.30f);
    ImGui::Begin("##pause_overlay", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    const float blockY = (std::max)(40.0f, io.DisplaySize.y - 235.0f);
    ImGui::SetCursorPos(ImVec2(48.0f, blockY));
    ImGui::TextColored(ImVec4(0.84f, 0.78f, 0.56f, 1.0f), "LEGACYSTRIKE");
    ImGui::Dummy(ImVec2(0, 5));
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("WROC DO GRY")) {
        screen_ = Screen::InGame;
        setMouseCaptured(true);
    }
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("USTAWIENIA")) openSettings(true);
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("ROZLACZ")) {
        network_.disconnect();
        screen_ = Screen::MainMenu;
        setMouseCaptured(false);
    }
    ImGui::End();
}

void GameClient::renderHud() {
    const auto* player = localSnapshot();
    if (!player) return;

    ImGuiIO& io = ImGui::GetIO();
    const ImVec4 hudColor(0.92f, 0.72f, 0.22f, 1.0f);

    ImGui::SetNextWindowPos(ImVec2(22.0f, io.DisplaySize.y - 72.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##hudleft", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
    ImGui::SetWindowFontScale(1.35f);
    ImGui::TextColored(hudColor, "+  %d", player->health);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 245.0f, io.DisplaySize.y - 84.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##hudright", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
    ImGui::TextColored(hudColor, "%s", weaponName(selectedWeapon_));
    if (selectedWeapon_ == WeaponId::Deagle) {
        ImGui::SetWindowFontScale(1.35f);
        ImGui::TextColored(hudColor, "%d  |  %d", player->ammo, player->reserveAmmo);
        ImGui::SetWindowFontScale(1.0f);
    } else {
        ImGui::TextColored(hudColor, "LPM: cios   PPM: pchniecie");
    }
    ImGui::End();

    ImGui::SetNextWindowPos(ImVec2(12.0f, 10.0f));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::Begin("##hudtop", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
    ImGui::TextColored(ImVec4(0.70f, 0.72f, 0.62f, 1.0f), "%s   %u ms", network_.mapName().c_str(), network_.ping());
    ImGui::End();

    if (!player->alive) {
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.42f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowBgAlpha(0.0f);
        ImGui::Begin("##dead", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
        ImGui::TextColored(hudColor, "ZGINALES - odrodzenie za chwile...");
        ImGui::End();
    }
}

void GameClient::renderScoreboard() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.42f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(680.0f, 420.0f));
    ImGui::SetNextWindowBgAlpha(0.90f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##score", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    ImGui::TextColored(ImVec4(0.88f, 0.86f, 0.72f, 1.0f), "LegacyStrike - %s", network_.mapName().c_str());
    ImGui::Separator();
    if (ImGui::BeginTable("players", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("GRACZ", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("DRUZYNA", ImGuiTableColumnFlags_WidthFixed, 85);
        ImGui::TableSetupColumn("K", ImGuiTableColumnFlags_WidthFixed, 45);
        ImGui::TableSetupColumn("D", ImGuiTableColumnFlags_WidthFixed, 45);
        ImGui::TableSetupColumn("HP", ImGuiTableColumnFlags_WidthFixed, 55);
        ImGui::TableSetupColumn("BRON", ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableHeadersRow();
        const auto& snap = network_.snapshot();
        for (std::uint8_t i = 0; i < snap.playerCount; ++i) {
            const auto& p = snap.players[i];
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0); ImGui::Text("%s%s", p.name, p.id == network_.localPlayerId() ? " (TY)" : "");
            ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(p.team == 1 ? "T" : "CT");
            ImGui::TableSetColumnIndex(2); ImGui::Text("%d", p.frags);
            ImGui::TableSetColumnIndex(3); ImGui::Text("%d", p.deaths);
            ImGui::TableSetColumnIndex(4); ImGui::Text("%d", p.health);
            ImGui::TableSetColumnIndex(5); ImGui::TextUnformatted(p.weapon == static_cast<std::uint8_t>(WeaponId::Knife) ? "NOZ" : "DEAGLE");
        }
        ImGui::EndTable();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void GameClient::applyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 0.0f;
    style.GrabRounding = 0.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(6.0f, 4.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);

    auto& c = style.Colors;
    c[ImGuiCol_Text] = ImVec4(0.82f, 0.82f, 0.74f, 1.0f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.46f, 0.47f, 0.41f, 1.0f);
    c[ImGuiCol_WindowBg] = ImVec4(0.105f, 0.11f, 0.085f, 0.98f);
    c[ImGuiCol_ChildBg] = ImVec4(0.075f, 0.080f, 0.064f, 0.70f);
    c[ImGuiCol_Border] = ImVec4(0.47f, 0.48f, 0.37f, 1.0f);
    c[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.16f, 0.13f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.20f, 0.21f, 0.17f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.23f, 0.24f, 0.19f, 1.0f);
    c[ImGuiCol_Button] = ImVec4(0.24f, 0.25f, 0.20f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.34f, 0.35f, 0.27f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.18f, 0.19f, 0.15f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.27f, 0.28f, 0.22f, 1.0f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.36f, 0.37f, 0.28f, 1.0f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.68f, 0.62f, 0.35f, 1.0f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.85f, 0.72f, 0.33f, 1.0f);
    c[ImGuiCol_CheckMark] = ImVec4(0.90f, 0.74f, 0.30f, 1.0f);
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
    const auto [host, port] = parseAddress(serverAddress_.data());
    network_.connectTo(host, port, nickname_.data());
}

void GameClient::syncLocalPlayerFromSnapshot() {
    if (const auto* p = localSnapshot()) {
        predictedMovement_.position = glm::vec3(p->position.x, p->position.y, p->position.z);
        predictedMovement_.velocity = glm::vec3(p->velocity.x, p->velocity.y, p->velocity.z);
        predictedMovement_.grounded = map_.isGrounded(predictedMovement_.position);
        selectedWeapon_ = p->weapon == static_cast<std::uint8_t>(WeaponId::Knife) ? WeaponId::Knife : WeaponId::Deagle;
    }
}

const PlayerSnapshot* GameClient::localSnapshot() const {
    const auto& snap = network_.snapshot();
    for (std::uint8_t i = 0; i < snap.playerCount; ++i) {
        if (snap.players[i].id == network_.localPlayerId()) return &snap.players[i];
    }
    return nullptr;
}

void GameClient::openSettings(bool fromPause) {
    settingsFromPause_ = fromPause;
    screen_ = Screen::Settings;
    setMouseCaptured(false);
}

void GameClient::applyVideoSettings() {
    if (window_) glfwSwapInterval(vsync_ ? 1 : 0);
}

} // namespace LegacyStrike
