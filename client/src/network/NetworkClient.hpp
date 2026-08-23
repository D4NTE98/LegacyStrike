/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: NetworkClient.hpp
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
#include <enet/enet.h>
#include <string>
#include <vector>

namespace LegacyStrike {

class NetworkClient {
public:
    NetworkClient() = default;
    ~NetworkClient();

    bool initialize();
    bool connectTo(const std::string& host, std::uint16_t port, const std::string& nickname);
    void disconnect();
    void update();
    void sendInput(const ClientInputPacket& input);
    void sendChat(ChatScope scope, const std::string& text);
    void sendConsoleCommand(const std::string& command);
    void sendTeamSelect(std::uint8_t team);
    void sendBuyRequest(BuyItemType itemType, WeaponId weapon);

    [[nodiscard]] bool connected() const { return connected_; }
    [[nodiscard]] bool welcomed() const { return welcomed_; }
    [[nodiscard]] std::uint32_t localPlayerId() const { return localPlayerId_; }
    [[nodiscard]] const ServerSnapshotPacket& snapshot() const { return snapshot_; }
    [[nodiscard]] std::uint32_t ping() const { return peer_ ? peer_->roundTripTime : 0; }
    [[nodiscard]] const std::string& statusText() const { return statusText_; }
    [[nodiscard]] const std::string& mapName() const { return mapName_; }
    [[nodiscard]] std::uint16_t serverTickRate() const { return serverTickRate_; }
    [[nodiscard]] std::uint16_t snapshotRate() const { return snapshotRate_; }

    std::vector<ServerChatPacket> consumeChatMessages();
    std::vector<ServerGameEventPacket> consumeGameEvents();
    std::vector<std::string> consumeConsoleOutput();
    std::vector<ServerNotificationPacket> consumeNotifications();

private:
    void handlePacket(const std::uint8_t* data, std::size_t size);

    ENetHost* host_{nullptr};
    ENetPeer* peer_{nullptr};
    bool initialized_{false};
    bool connected_{false};
    bool welcomed_{false};
    std::uint32_t localPlayerId_{0};
    std::uint16_t serverTickRate_{kServerTickRate};
    std::uint16_t snapshotRate_{kSnapshotRate};
    ServerSnapshotPacket snapshot_{};
    std::vector<ServerChatPacket> chatQueue_;
    std::vector<ServerGameEventPacket> eventQueue_;
    std::vector<std::string> consoleQueue_;
    std::vector<ServerNotificationPacket> notificationQueue_;
    std::string statusText_{"Offline"};
    std::string mapName_{"-"};
};

} 
