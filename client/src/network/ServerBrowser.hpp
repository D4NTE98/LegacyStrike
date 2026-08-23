/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ServerBrowser.hpp
    Module: client / src / network

    Dependencies:
    - ENet
    - LegacyStrike Protocol
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include "LegacyStrike/Protocol.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace LegacyStrike {

struct ServerBrowserEntry {
    std::string name{"LegacyStrike - official DM"};
    std::string address{"127.0.0.1:27015"};
    std::string gameMode{"Deathmatch"};
    std::string location{"Polska"};
    std::string map{"de_dust2"};
    std::uint8_t players{};
    std::uint8_t maxPlayers{16};
    std::uint32_t ping{};
    bool online{};
};

class ServerBrowser {
public:
    bool initialize();
    void shutdown();
    void refresh();
    [[nodiscard]] const std::vector<ServerBrowserEntry>& entries() const { return entries_; }

private:
    ServerBrowserEntry query(const std::string& host, std::uint16_t port, const ServerBrowserEntry& fallback);
    std::vector<ServerBrowserEntry> entries_{};
    bool initialized_{false};
};

} 
