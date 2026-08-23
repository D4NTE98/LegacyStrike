#pragma once

#include "LegacyStrike/Protocol.hpp"

#include <array>
#include <cstdint>
#include <enet/enet.h>
#include <string>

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

    [[nodiscard]] bool connected() const { return connected_; }
    [[nodiscard]] bool welcomed() const { return welcomed_; }
    [[nodiscard]] std::uint32_t localPlayerId() const { return localPlayerId_; }
    [[nodiscard]] const ServerSnapshotPacket& snapshot() const { return snapshot_; }
    [[nodiscard]] std::uint32_t ping() const { return peer_ ? peer_->roundTripTime : 0; }
    [[nodiscard]] const std::string& statusText() const { return statusText_; }
    [[nodiscard]] const std::string& mapName() const { return mapName_; }

private:
    void handlePacket(const std::uint8_t* data, std::size_t size);

    ENetHost* host_{nullptr};
    ENetPeer* peer_{nullptr};
    bool initialized_{false};
    bool connected_{false};
    bool welcomed_{false};
    std::uint32_t localPlayerId_{0};
    ServerSnapshotPacket snapshot_{};
    std::string statusText_{"Offline"};
    std::string mapName_{"-"};
};

} // namespace LegacyStrike
