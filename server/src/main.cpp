/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: main.cpp
    Module: server / src

    Dependencies:
    - ENet
    - GLM
    - LegacyStrike Shared Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "app/DedicatedServer.hpp"
#include "database/Database.hpp"
#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Protocol.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <enet/enet.h>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    using namespace LegacyStrike;

    std::uint16_t port = kDefaultPort;
    int maxPlayers = 16;
    std::string mapFile = assetPath("maps/de_dust2.bsp");

    bool deathmatch = true;
    int botCount = 10;
    const auto configPath = std::filesystem::absolute(argv[0]).parent_path() / "server.ini";
    if (!std::filesystem::exists(configPath)) {
        std::ofstream config(configPath);
        config << "[server]\nmode=deathmatch\nbots=10\n";
    }
    std::ifstream config(configPath);
    std::string line, section;
    while (std::getline(config, line)) {
        const auto comment = line.find_first_of(";#");
        if (comment != std::string::npos) line.erase(comment);
        auto trim = [](std::string value) {
            const auto first = value.find_first_not_of(" \t\r");
            if (first == std::string::npos) return std::string{};
            return value.substr(first, value.find_last_not_of(" \t\r") - first + 1);
        };
        line = trim(line);
        if (!line.empty() && line.front() == '[') { section = line; continue; }
        if (section != "[server]") continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const auto key = trim(line.substr(0,eq)), value = trim(line.substr(eq+1));
        if (key == "mode") {
            if (value == "deathmatch") deathmatch = true;
            else if (value == "matchmaking") deathmatch = false;
            else { std::cerr << "Invalid server mode: " << value << '\n'; return 1; }
        } else if (key == "bots") {
            try { botCount = std::clamp(std::stoi(value),0,kMaxPlayers-1); }
            catch (...) { std::cerr << "Invalid bots setting\n"; return 1; }
        }
    }

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) port = static_cast<std::uint16_t>(std::atoi(argv[++i]));
        else if (arg == "--maxplayers" && i + 1 < argc) maxPlayers = std::atoi(argv[++i]);
        else if (arg == "--map" && i + 1 < argc) mapFile = argv[++i];
        else if (arg == "--help") {
            std::cout << "legacystrike_server [--port 27015] [--maxplayers 16] [--map assets/maps/de_dust2.bsp]\n";
            return 0;
        }
    }

    Database database;
    if (!database.connect(argv[0])) return 1;

    if (enet_initialize() != 0) {
        std::cerr << "Failed to initialize ENet.\n";
        return 1;
    }

    DedicatedServer server;
    if (!server.start(port, maxPlayers, mapFile, deathmatch, botCount)) {
        enet_deinitialize();
        return 1;
    }

    server.run();
    enet_deinitialize();
    return 0;
}
