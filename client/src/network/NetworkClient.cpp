/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: NetworkClient.cpp
    Module: client / src / network

    Dependencies:
    - ENet
    - LegacyStrike Protocol
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "network/NetworkClient.hpp"

#include <algorithm>
#include <cstring>

namespace LegacyStrike {

NetworkClient::~NetworkClient() {
    disconnect();
    if (host_) {
        enet_host_destroy(host_);
        host_ = nullptr;
    }
    initialized_ = false;
}

bool NetworkClient::initialize() {
    if (initialized_) return true;
    host_ = enet_host_create(nullptr, 1, 2, 0, 0);
    initialized_ = host_ != nullptr;
    if (!initialized_) statusText_ = "Could not create ENet client.";
    return initialized_;
}

bool NetworkClient::connectTo(const std::string& host, std::uint16_t port, const std::string& nickname) {
    disconnect();
    if (!initialize()) return false;

    ENetAddress address{};
    address.port = port;
    if (enet_address_set_host(&address, host.c_str()) != 0) {
        statusText_ = "Invalid host.";
        return false;
    }

    peer_ = enet_host_connect(host_, &address, 2, 0);
    if (!peer_) {
        statusText_ = "Could not start connection.";
        return false;
    }

    statusText_ = "Connecting...";
    ENetEvent event{};
    if (enet_host_service(host_, &event, 2500) <= 0 || event.type != ENET_EVENT_TYPE_CONNECT) {
        enet_peer_reset(peer_);
        peer_ = nullptr;
        statusText_ = "Connection timed out.";
        return false;
    }

    connected_ = true;
    statusText_ = "Connected, joining...";

    ClientHelloPacket hello{};
    copyText(hello.name, nickname.c_str());
    ENetPacket* packet = enet_packet_create(&hello, sizeof(hello), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer_, 0, packet);
    enet_host_flush(host_);
    return true;
}

void NetworkClient::disconnect() {
    if (peer_ && connected_) {
        enet_peer_disconnect(peer_, 0);
        ENetEvent event{};
        bool graceful = false;
        for (int i = 0; i < 3; ++i) {
            if (enet_host_service(host_, &event, 100) > 0 && event.type == ENET_EVENT_TYPE_DISCONNECT) {
                graceful = true;
                break;
            }
        }
        if (!graceful) enet_peer_reset(peer_);
    }

    peer_ = nullptr;
    connected_ = false;
    welcomed_ = false;
    localPlayerId_ = 0;
    serverTickRate_ = kServerTickRate;
    snapshotRate_ = kSnapshotRate;
    snapshot_ = ServerSnapshotPacket{};
    chatQueue_.clear();
    eventQueue_.clear();
    consoleQueue_.clear();
    notificationQueue_.clear();
    statusText_ = "Offline";
    mapName_ = "-";
}

void NetworkClient::update() {
    if (!host_) return;

    ENetEvent event{};
    while (enet_host_service(host_, &event, 0) > 0) {
        switch (event.type) {
            case ENET_EVENT_TYPE_RECEIVE:
                handlePacket(event.packet->data, event.packet->dataLength);
                enet_packet_destroy(event.packet);
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
                peer_ = nullptr;
                connected_ = false;
                welcomed_ = false;
                localPlayerId_ = 0;
                statusText_ = "Disconnected.";
                break;
            default:
                break;
        }
    }
}

void NetworkClient::sendInput(const ClientInputPacket& input) {
    if (!peer_ || !connected_ || !welcomed_) return;
    ENetPacket* packet = enet_packet_create(&input, sizeof(input), 0);
    enet_peer_send(peer_, 1, packet);
}

void NetworkClient::sendChat(ChatScope scope, const std::string& text) {
    if (!peer_ || !connected_ || !welcomed_ || text.empty()) return;
    ClientChatPacket chat{};
    chat.scope = static_cast<std::uint8_t>(scope);
    copyText(chat.text, text.c_str());
    ENetPacket* packet = enet_packet_create(&chat, sizeof(chat), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer_, 0, packet);
}

void NetworkClient::sendConsoleCommand(const std::string& command) {
    if (!peer_ || !connected_ || !welcomed_ || command.empty()) return;
    ClientConsoleCommandPacket packetData{};
    copyText(packetData.command, command.c_str());
    ENetPacket* packet = enet_packet_create(&packetData, sizeof(packetData), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer_, 0, packet);
}

void NetworkClient::sendTeamSelect(std::uint8_t team) {
    if (!peer_ || !connected_ || !welcomed_) return;
    ClientTeamSelectPacket data{}; data.team = team == 2 ? 2 : 1;
    ENetPacket* packet = enet_packet_create(&data, sizeof(data), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer_, 0, packet);
}

void NetworkClient::sendBuyRequest(BuyItemType itemType, WeaponId weapon) {
    if (!peer_ || !connected_ || !welcomed_) return;
    ClientBuyRequestPacket data{}; data.itemType = static_cast<std::uint8_t>(itemType); data.weapon = static_cast<std::uint8_t>(weapon);
    ENetPacket* packet = enet_packet_create(&data, sizeof(data), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer_, 0, packet);
}

std::vector<ServerChatPacket> NetworkClient::consumeChatMessages() {
    std::vector<ServerChatPacket> out;
    out.swap(chatQueue_);
    return out;
}

std::vector<ServerGameEventPacket> NetworkClient::consumeGameEvents() {
    std::vector<ServerGameEventPacket> out;
    out.swap(eventQueue_);
    return out;
}

std::vector<std::string> NetworkClient::consumeConsoleOutput() {
    std::vector<std::string> out;
    out.swap(consoleQueue_);
    return out;
}

std::vector<ServerNotificationPacket> NetworkClient::consumeNotifications() {
    std::vector<ServerNotificationPacket> out;
    out.swap(notificationQueue_);
    return out;
}

void NetworkClient::handlePacket(const std::uint8_t* data, std::size_t size) {
    if (!data || size < sizeof(PacketType)) return;
    const auto type = *reinterpret_cast<const PacketType*>(data);

    if (type == PacketType::ServerWelcome && size >= sizeof(ServerWelcomePacket)) {
        const auto* welcome = reinterpret_cast<const ServerWelcomePacket*>(data);
        if (welcome->protocol != kProtocolVersion) {
            statusText_ = "Protocol mismatch.";
            disconnect();
            return;
        }
        localPlayerId_ = welcome->playerId;
        serverTickRate_ = welcome->tickRate;
        snapshotRate_ = welcome->snapshotRate;
        mapName_.assign(welcome->mapName, boundedLength(welcome->mapName, kMapNameLength));
        welcomed_ = true;
        statusText_ = "Online";
    } else if (type == PacketType::ServerSnapshot && size >= offsetof(ServerSnapshotPacket, players)) {
        const auto* incoming = reinterpret_cast<const ServerSnapshotPacket*>(data);
        const std::uint8_t count = static_cast<std::uint8_t>((std::min)(static_cast<int>(incoming->playerCount), kMaxPlayers));
        const std::size_t expectedSize = offsetof(ServerSnapshotPacket, players)
            + static_cast<std::size_t>(count) * sizeof(PlayerSnapshot);
        if (size < expectedSize) return;

        snapshot_ = ServerSnapshotPacket{};
        std::memcpy(&snapshot_, data, expectedSize);
        snapshot_.playerCount = count;
    } else if (type == PacketType::ServerNotice && size >= sizeof(ServerNoticePacket)) {
        const auto* notice = reinterpret_cast<const ServerNoticePacket*>(data);
        statusText_.assign(notice->text, boundedLength(notice->text, sizeof(notice->text)));
    } else if (type == PacketType::ServerChat && size >= sizeof(ServerChatPacket)) {
        chatQueue_.push_back(*reinterpret_cast<const ServerChatPacket*>(data));
        if (chatQueue_.size() > 64) chatQueue_.erase(chatQueue_.begin(), chatQueue_.begin() + 16);
    } else if (type == PacketType::ServerGameEvent && size >= sizeof(ServerGameEventPacket)) {
        eventQueue_.push_back(*reinterpret_cast<const ServerGameEventPacket*>(data));
        if (eventQueue_.size() > 128) eventQueue_.erase(eventQueue_.begin(), eventQueue_.begin() + 32);
    } else if (type == PacketType::ServerNotification && size >= sizeof(ServerNotificationPacket)) {
        notificationQueue_.push_back(*reinterpret_cast<const ServerNotificationPacket*>(data));
        if (notificationQueue_.size() > 64) notificationQueue_.erase(notificationQueue_.begin(), notificationQueue_.begin() + 16);
    } else if (type == PacketType::ServerConsoleOutput && size >= sizeof(ServerConsoleOutputPacket)) {
        const auto* output = reinterpret_cast<const ServerConsoleOutputPacket*>(data);
        consoleQueue_.emplace_back(output->text, boundedLength(output->text, kConsoleTextLength));
        if (consoleQueue_.size() > 128) consoleQueue_.erase(consoleQueue_.begin(), consoleQueue_.begin() + 32);
    }
}

} 
