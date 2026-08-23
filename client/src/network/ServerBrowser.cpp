/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ServerBrowser.cpp
    Module: client / src / network

    Dependencies:
    - ENet
    - LegacyStrike Protocol
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "network/ServerBrowser.hpp"

#include <enet/enet.h>
#include <chrono>
#include <algorithm>

namespace LegacyStrike {

bool ServerBrowser::initialize() {
    initialized_ = true;
    if (entries_.empty()) {
        entries_.push_back(ServerBrowserEntry{});
    }
    return true;
}

void ServerBrowser::shutdown() {
    entries_.clear();
    initialized_ = false;
}

ServerBrowserEntry ServerBrowser::query(const std::string& host, std::uint16_t port, const ServerBrowserEntry& fallback) {
    ServerBrowserEntry result = fallback;
    result.online = false;
    result.ping = 0;

    ENetHost* client = enet_host_create(nullptr, 1, 2, 0, 0);
    if (!client) return result;

    ENetAddress address{};
    address.port = port;
    if (enet_address_set_host(&address, host.c_str()) != 0) {
        enet_host_destroy(client);
        return result;
    }

    ENetPeer* peer = enet_host_connect(client, &address, 2, 0);
    if (!peer) {
        enet_host_destroy(client);
        return result;
    }

    const auto started = std::chrono::steady_clock::now();
    ENetEvent event{};
    bool sent = false;
    bool done = false;

    while (!done) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
        if (elapsed > 650) break;
        if (enet_host_service(client, &event, 20) <= 0) continue;

        if (event.type == ENET_EVENT_TYPE_CONNECT && !sent) {
            ClientServerQueryPacket queryPacket{};
            ENetPacket* packet = enet_packet_create(&queryPacket, sizeof(queryPacket), ENET_PACKET_FLAG_RELIABLE);
            enet_peer_send(peer, 0, packet);
            enet_host_flush(client);
            sent = true;
        } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            if (event.packet->dataLength >= sizeof(ServerInfoResponsePacket)) {
                const auto* info = reinterpret_cast<const ServerInfoResponsePacket*>(event.packet->data);
                if (info->type == PacketType::ServerInfoResponse && info->protocol == kProtocolVersion) {
                    result.name.assign(info->serverName, boundedLength(info->serverName, kServerNameLength));
                    result.map.assign(info->mapName, boundedLength(info->mapName, kMapNameLength));
                    result.gameMode.assign(info->gameMode, boundedLength(info->gameMode, kGameModeLength));
                    result.location.assign(info->location, boundedLength(info->location, kLocationLength));
                    result.players = info->players;
                    result.maxPlayers = info->maxPlayers;
                    result.ping = static_cast<std::uint32_t>((std::max<std::int64_t>)(1, elapsed));
                    result.online = true;
                    done = true;
                }
            }
            enet_packet_destroy(event.packet);
        } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
            done = true;
        }
    }

    if (peer) { enet_peer_disconnect_now(peer, 0); enet_host_flush(client); }
    enet_host_destroy(client);
    return result;
}

void ServerBrowser::refresh() {
    if (!initialized_) initialize();
    ServerBrowserEntry local{};
    local.name = "LegacyStrike - official DM";
    local.address = "127.0.0.1:27015";
    local.gameMode = "Deathmatch";
    local.location = "Polska";
    local.map = "de_dust2";
    local.maxPlayers = 16;
    entries_.clear();
    entries_.push_back(query("127.0.0.1", kDefaultPort, local));
}

} 
