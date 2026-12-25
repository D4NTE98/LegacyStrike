/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: DedicatedServer.cpp
    Module: server / src / app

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
#include "LegacyStrike/Ballistics.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>
#include <random>
#include <glm/geometric.hpp>

namespace LegacyStrike {
namespace {

constexpr double kDeagleFireInterval = 0.42; 
constexpr double kDeagleReloadTime = 2.16667; 
constexpr double kAk47FireInterval = 0.100;
constexpr double kAk47ReloadTime = 2.43243;
constexpr double kAk47DeployTime = 1.0;
constexpr double kKnifeSlashInterval = 0.4; 
constexpr double kKnifeStabInterval = 1.0; 
constexpr double kRespawnDelay = 4.0;
constexpr double kSpawnProtection = 5.0;
constexpr int kDeagleBodyDamage = 54;
constexpr int kDeagleHeadDamage = 160;
constexpr int kAk47BodyDamage = 36;
constexpr int kKnifeSlashDamage = 35;
constexpr int kKnifeStabDamage = 65;

float clampPitch(float pitch) {
    return (std::clamp)(pitch, -89.0f, 89.0f);
}

glm::vec3 aimDirection(float yawDeg, float pitchDeg) {
    const float yaw = yawDeg * 0.01745329251994329577f;
    const float pitch = clampPitch(pitchDeg) * 0.01745329251994329577f;
    glm::vec3 dir;
    dir.x = std::sin(yaw) * std::cos(pitch);
    dir.y = std::sin(pitch);
    dir.z = -std::cos(yaw) * std::cos(pitch);
    return glm::normalize(dir);
}

bool raySphere(const glm::vec3& origin, const glm::vec3& dir, const glm::vec3& center, float radius, float& t) {
    const glm::vec3 oc = origin - center;
    const float b = glm::dot(oc, dir);
    const float c = glm::dot(oc, oc) - radius * radius;
    const float discriminant = b * b - c;
    if (discriminant < 0.0f) return false;
    const float root = std::sqrt(discriminant);
    float hit = -b - root;
    if (hit < 0.0f) hit = -b + root;
    if (hit < 0.0f) return false;
    t = hit;
    return true;
}

WeaponId sanitizeWeapon(std::uint8_t value) {
    if (value == static_cast<std::uint8_t>(WeaponId::Knife)) return WeaponId::Knife;
    if (value == static_cast<std::uint8_t>(WeaponId::AK47)) return WeaponId::AK47;
    return WeaponId::Deagle;
}

const char* weaponLogName(WeaponId weapon) {
    switch (weapon) {
        case WeaponId::Knife: return "knife";
        case WeaponId::AK47: return "ak47";
        default: return "deagle";
    }
}

ChatScope sanitizeScope(std::uint8_t value) {
    return value == static_cast<std::uint8_t>(ChatScope::Team) ? ChatScope::Team : ChatScope::Global;
}

std::string sanitizeChatText(const char* text, std::size_t maxLength) {
    std::string out;
    const std::size_t length = boundedLength(text, maxLength);
    out.reserve(length);
    for (std::size_t i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 32u && c != 127u) out.push_back(static_cast<char>(c));
    }
    while (!out.empty() && std::isspace(static_cast<unsigned char>(out.front()))) out.erase(out.begin());
    while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back()))) out.pop_back();
    return out;
}

} 

DedicatedServer::~DedicatedServer() {
    stop();
}

bool DedicatedServer::start(std::uint16_t port, int maxPlayers, const std::string& mapFile, bool deathmatch, int botCount) {
    deathmatch_ = deathmatch;
    maxPlayers_ = (std::clamp)(maxPlayers, 1, kMaxPlayers);
    mapFile_ = mapFile;

    if (!map_.load(mapFile_)) {
        std::cerr << "[server] Failed to load map: " << mapFile_ << '\n';
        return false;
    }

    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = port;

    host_ = enet_host_create(&address, static_cast<size_t>(maxPlayers_), 2, 0, 0);
    if (!host_) {
        std::cerr << "[server] enet_host_create failed\n";
        return false;
    }

    startTime_ = std::chrono::steady_clock::now();
    matchEndTime_ = (deathmatch_ ? 1800.0 : static_cast<double>(kRoundsPerMatch) * 153.0 + 5.0);
    roundEndTime_ = (deathmatch_ ? 1800.0 : static_cast<double>(kRoundDurationMs) / 1000.0);
    buyEndTime_ = static_cast<double>(kBuyDurationMs) / 1000.0;
    running_ = true;
    std::cout << "[server] " << kGameName << " dedicated server v" << kGameVersion << '\n'
              << "[server] Map: " << map_.name() << '\n'
              << "[server] Port: " << port << '\n'
              << "[server] Slots: " << maxPlayers_ << '\n'
              << "[server] Tickrate: " << kServerTickRate << " | snapshots: " << kSnapshotRate << " Hz\n"
              << "[server] Mode: " << (deathmatch_ ? "Deathmatch (30:00)" : "Matchmaking (2:30 per round)") << '\n';
    for (int i=0; i<(std::min)(botCount,maxPlayers_-1); ++i) addBot(1+i%2);
    return true;
}

void DedicatedServer::run() {
    constexpr double tickStep = 1.0 / static_cast<double>(kServerTickRate);
    constexpr double snapshotStep = 1.0 / static_cast<double>(kSnapshotRate);
    double previous = nowSeconds();
    double accumulator = 0.0;
    double snapshotAccumulator = 0.0;

    while (running_) {
        serviceNetwork();

        const double current = nowSeconds();
        double frame = current - previous;
        previous = current;
        frame = (std::clamp)(frame, 0.0, 0.1);
        accumulator += frame;
        snapshotAccumulator += frame;

        while (accumulator >= tickStep) {
            tick(static_cast<float>(tickStep));
            accumulator -= tickStep;
        }

        while (snapshotAccumulator >= snapshotStep) {
            broadcastSnapshot();
            snapshotAccumulator -= snapshotStep;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void DedicatedServer::stop() {
    if (host_) {
        for (auto& client : clients_) {
            if (client.active && client.peer) enet_peer_disconnect_now(client.peer, 0);
        }
        enet_host_destroy(host_);
        host_ = nullptr;
    }
    running_ = false;
}

void DedicatedServer::serviceNetwork() {
    ENetEvent event{};
    while (host_ && enet_host_service(host_, &event, 0) > 0) {
        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT: {
                ClientSlot* slot = allocateSlot(event.peer);
                if (!slot) {
                    sendNotice(event.peer, "Server is full.");
                    enet_peer_disconnect_later(event.peer, 0);
                }
                break;
            }
            case ENET_EVENT_TYPE_RECEIVE:
                handlePacket(event.peer, event.packet->data, event.packet->dataLength);
                enet_packet_destroy(event.packet);
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
                releaseSlot(event.peer);
                break;
            default:
                break;
        }
    }
}

DedicatedServer::ClientSlot* DedicatedServer::allocateSlot(ENetPeer* peer) {
    int occupied = 0;
    for (const auto& c : clients_) if (c.active) ++occupied;
    for (const auto& b : bots_) if (b.active) ++occupied;
    if (occupied >= maxPlayers_) return nullptr;
    for (int i = 0; i < maxPlayers_; ++i) {
        auto& slot = clients_[static_cast<size_t>(i)];
        if (slot.active) continue;

        slot = ClientSlot{};
        slot.active = true;
        slot.peer = peer;
        slot.id = static_cast<std::uint32_t>(i + 1);
        slot.team = 0;
        slot.alive = false;
        slot.movement.position = map_.spawnFor(static_cast<size_t>(i), 0);
        slot.movement.grounded = map_.isGrounded(slot.movement.position);
        slot.lastInputTime = nowSeconds();
        slot.joinedTime = nowSeconds();
        slot.buyUntilTime = slot.joinedTime + static_cast<double>(kBuyDurationMs) / 1000.0;
        peer->data = &slot;
        std::cout << "[server] Connection opened in slot " << slot.id << '\n';
        return &slot;
    }
    return nullptr;
}

DedicatedServer::ClientSlot* DedicatedServer::slotForPeer(ENetPeer* peer) {
    if (!peer || !peer->data) return nullptr;
    return static_cast<ClientSlot*>(peer->data);
}

void DedicatedServer::releaseSlot(ENetPeer* peer) {
    ClientSlot* slot = slotForPeer(peer);
    if (!slot) return;
    std::cout << "[server] " << slot->name << " disconnected\n";
    if (slot->welcomed) broadcastNotification(NotificationType::PlayerLeave, slot->name + " left the server.");
    *slot = ClientSlot{};
    peer->data = nullptr;
}

void DedicatedServer::handlePacket(ENetPeer* peer, const std::uint8_t* data, std::size_t size) {
    if (!data || size < sizeof(PacketType)) return;
    ClientSlot* slot = slotForPeer(peer);
    if (!slot) return;

    const auto type = *reinterpret_cast<const PacketType*>(data);
    if (type == PacketType::ClientServerQuery && size >= sizeof(ClientServerQueryPacket)) {
        sendServerInfo(peer);
        return;
    }
    if (type == PacketType::ClientHello && size >= sizeof(ClientHelloPacket)) {
        const auto* hello = reinterpret_cast<const ClientHelloPacket*>(data);
        if (hello->protocol != kProtocolVersion) {
            sendNotice(peer, "Protocol mismatch.");
            enet_peer_disconnect_later(peer, 0);
            return;
        }

        slot->name.assign(hello->name, boundedLength(hello->name, kPlayerNameLength));
        if (slot->name.empty()) slot->name = "Player";
        slot->welcomed = true;

        ServerWelcomePacket welcome{};
        welcome.playerId = slot->id;
        welcome.tickRate = kServerTickRate;
        welcome.snapshotRate = kSnapshotRate;
        copyText(welcome.mapName, map_.name().c_str());
        ENetPacket* packet = enet_packet_create(&welcome, sizeof(welcome), ENET_PACKET_FLAG_RELIABLE);
        enet_peer_send(peer, 0, packet);
        std::cout << "[server] " << slot->name << " joined as #" << slot->id << " [waiting for team]\n";
        broadcastNotification(NotificationType::PlayerJoin, slot->name + " joined the server.");
    } else if (type == PacketType::ClientInput && size >= sizeof(ClientInputPacket) && slot->welcomed) {
        std::memcpy(&slot->input, data, sizeof(ClientInputPacket));
        slot->input.forward = (std::clamp)(slot->input.forward, -1.0f, 1.0f);
        slot->input.right = (std::clamp)(slot->input.right, -1.0f, 1.0f);
        slot->input.pitch = clampPitch(slot->input.pitch);
        slot->input.weapon = static_cast<std::uint8_t>(sanitizeWeapon(slot->input.weapon));
        slot->lastProcessedInput = slot->input.sequence;
        slot->lastInputTime = nowSeconds();
    } else if (type == PacketType::ClientChat && size >= sizeof(ClientChatPacket) && slot->welcomed) {
        handleChat(*slot, *reinterpret_cast<const ClientChatPacket*>(data));
    } else if (type == PacketType::ClientConsoleCommand && size >= sizeof(ClientConsoleCommandPacket) && slot->welcomed) {
        handleConsoleCommand(*slot, *reinterpret_cast<const ClientConsoleCommandPacket*>(data));
    } else if (type == PacketType::ClientTeamSelect && size >= sizeof(ClientTeamSelectPacket) && slot->welcomed) {
        const auto* req = reinterpret_cast<const ClientTeamSelectPacket*>(data);
        const bool firstTeam = slot->team == 0;
        slot->team = req->team == 2 ? 2 : 1;
        if (firstTeam) { slot->money = kStartingMoney; slot->hasKnife = true; slot->hasDeagle = true; slot->hasAk47 = false; slot->buyUntilTime = nowSeconds() + static_cast<double>(kBuyDurationMs) / 1000.0; }
        
        
        slot->input = ClientInputPacket{};
        slot->previousButtons = 0;
        slot->lastProcessedInput = 0;
        respawn(*slot, false);
        slot->lastInputTime = nowSeconds();
        sendNotice(peer, slot->team == 2 ? "Dolaczono do CT." : "Dolaczono do T.");
        std::cout << "[team] " << slot->name << " -> " << (slot->team==2?"CT":"T") << '\n';
    } else if (type == PacketType::ClientBuyRequest && size >= sizeof(ClientBuyRequestPacket) && slot->welcomed) {
        if (slot->team == 0 || !slot->alive) return;
        const double now = nowSeconds();
        if (now > slot->buyUntilTime) { sendNotification(peer, NotificationType::Warning, "Weapon shop is no longer available."); return; }
        bool inZone = false;
        for (const auto& sp : map_.spawns()) {
            if (sp.team != 0 && sp.team != slot->team) continue;
            glm::vec3 d = slot->movement.position - sp.position;
            d.y = 0.0f;
            if (glm::length(d) < 4.2f) { inZone = true; break; }
        }
        if (!inZone) { sendNotification(peer, NotificationType::Warning, "You must be inside the spawn buy zone."); return; }

        const auto* req = reinterpret_cast<const ClientBuyRequestPacket*>(data);
        const WeaponId weapon = sanitizeWeapon(req->weapon);
        const BuyItemType itemType = req->itemType == static_cast<std::uint8_t>(BuyItemType::Ammo) ? BuyItemType::Ammo : BuyItemType::Weapon;
        int price = 0;
        std::string itemName;

        if (itemType == BuyItemType::Weapon) {
            if (weapon == WeaponId::AK47) { price = kAk47Price; itemName = "AK-47"; }
            else if (weapon == WeaponId::Deagle) { price = kDeaglePrice; itemName = "Desert Eagle"; }
            else return;
        } else {
            if (weapon == WeaponId::AK47) { price = kAk47AmmoPrice; itemName = "AK-47 ammo"; }
            else if (weapon == WeaponId::Deagle) { price = kDeagleAmmoPrice; itemName = "Deagle ammo"; }
            else return;
        }

        if (itemType == BuyItemType::Weapon && ((weapon == WeaponId::AK47 && slot->hasAk47) || (weapon == WeaponId::Deagle && slot->hasDeagle))) {
            sendNotification(peer, NotificationType::Warning, "Weapon already owned. Buy ammunition instead.");
            return;
        }
        if (slot->money < price) { sendNotification(peer, NotificationType::Warning, "Not enough money."); return; }
        slot->money -= price;

        if (itemType == BuyItemType::Weapon) {
            if (weapon == WeaponId::AK47) { slot->hasAk47 = true; slot->akAmmo = 30; slot->akReserve = 0; }
            if (weapon == WeaponId::Deagle) { slot->hasDeagle = true; slot->deagleAmmo = 7; slot->deagleReserve = 0; }
            slot->reloadFinish = 0.0;
            slot->weapon = weapon;
            slot->input.weapon = static_cast<std::uint8_t>(weapon);
            slot->ammo = weapon == WeaponId::AK47 ? slot->akAmmo : slot->deagleAmmo;
            slot->reserveAmmo = weapon == WeaponId::AK47 ? slot->akReserve : slot->deagleReserve;
        } else if (weapon == WeaponId::AK47 && slot->hasAk47) {
            slot->akReserve = (std::min)(slot->akReserve + 30, 90);
            if (slot->weapon == WeaponId::AK47) slot->reserveAmmo = slot->akReserve;
        } else if (weapon == WeaponId::Deagle && slot->hasDeagle) {
            slot->deagleReserve = (std::min)(slot->deagleReserve + 7, 35);
            if (slot->weapon == WeaponId::Deagle) slot->reserveAmmo = slot->deagleReserve;
        } else {
            slot->money += price;
            sendNotification(peer, NotificationType::Warning, "Buy the weapon first.");
            return;
        }

        sendNotification(peer, NotificationType::Success, "Purchased " + itemName + " for $" + std::to_string(price) + ".");
    }
}

void DedicatedServer::handleChat(ClientSlot& sender, const ClientChatPacket& chat) {
    const ChatScope scope = sanitizeScope(chat.scope);
    const std::string text = sanitizeChatText(chat.text, kChatTextLength);
    if (text.empty()) return;

    ServerChatPacket out{};
    out.playerId = sender.id;
    out.scope = static_cast<std::uint8_t>(scope);
    copyText(out.playerName, sender.name.c_str());
    copyText(out.text, text.c_str());

    for (auto& client : clients_) {
        if (!client.active || !client.welcomed || !client.peer) continue;
        if (scope == ChatScope::Team && client.team != sender.team) continue;
        ENetPacket* packet = enet_packet_create(&out, sizeof(out), ENET_PACKET_FLAG_RELIABLE);
        enet_peer_send(client.peer, 0, packet);
    }

    std::cout << "[chat] " << sender.name << " > " << text
              << (scope == ChatScope::Team ? " [team]" : " [global]") << '\n';
}

void DedicatedServer::tick(float dt) {
    ++serverTick_;
    const double now = nowSeconds();
    updateMatch(now);

    for (auto& client : clients_) {
        if (!client.active || !client.welcomed) continue;
        if (client.team == 0) { client.movement.velocity = glm::vec3(0.0f); continue; }

        if (matchPhase_ != MatchPhase::Running) {
            client.movement.velocity = glm::vec3(0.0f);
            client.previousButtons = client.input.buttons;
            continue;
        }

        if (!client.alive && deathmatch_) { if (now >= client.respawnTime) respawn(client); continue; }
        if (!client.alive) {
            client.previousButtons = client.input.buttons;
            continue;
        }

        if (now - client.lastInputTime > 0.25) {
            client.input.forward = 0.0f;
            client.input.right = 0.0f;
            client.input.buttons = 0;
        }

        MovementInput input{};
        input.forward = client.input.forward;
        input.right = client.input.right;
        input.yaw = client.input.yaw;
        input.jump = (client.input.buttons & ButtonJump) != 0;
        input.duck = (client.input.buttons & ButtonDuck) != 0;
        input.autoGroundStrafe = client.name == "D4NTE" && (client.input.buttons & ButtonDevAutoGroundStrafe) != 0;
        MovementConfig movementConfig{};
        movementConfig.autoBunnyHop = (client.input.buttons & ButtonAutoBhop) != 0;
        movementConfig.legacyGroundStrafe = input.autoGroundStrafe;
        const bool airborne = !client.movement.grounded;
        const float impactSpeed = -client.movement.velocity.y + movementConfig.svGravity * dt;
        simulateMovement(client.movement, input, dt, map_, movementConfig);
        if (airborne && client.movement.grounded && impactSpeed > 580.0f / MovementConfig::goldSrcUnitsPerWorldUnit) {
            const int damage = (std::min)(100, static_cast<int>((impactSpeed * MovementConfig::goldSrcUnitsPerWorldUnit - 580.0f) * 100.0f / 444.0f));
            if (damage > 0) {
                client.health = (std::max)(0, client.health - damage);
                sendNotification(client.peer, NotificationType::Warning, "Fall damage: " + std::to_string(damage));
                if (client.health == 0) {
                    client.alive = false;
                    client.deaths++;
                    client.respawnTime = now + kRespawnDelay;
                    client.previousButtons = client.input.buttons;
                    continue;
                }
            }
        }

        if (now - client.lastShotTime > 0.90) client.recoilIndex = 0;
        const std::uint16_t pressed = static_cast<std::uint16_t>(client.input.buttons & ~client.previousButtons);
        processWeapon(client, now, pressed);
        client.previousButtons = client.input.buttons;
    }
    tickBots(dt, now);
}

void DedicatedServer::updateMatch(double now) {
    if (matchPhase_ == MatchPhase::MatchRestarting) {
        if (now >= matchRestartTime_) resetMatch(now);
        return;
    }
    if (deathmatch_) { if (now >= matchEndTime_) beginMatchRestart(now); return; }
    if (matchPhase_ == MatchPhase::RoundRestarting) {
        if (now >= roundRestartTime_) startNextRound(now);
        return;
    }

    if (now >= matchEndTime_ || roundNumber_ > kRoundsPerMatch) {
        beginMatchRestart(now);
        return;
    }

    int tAlive = 0, ctAlive = 0, tTotal = 0, ctTotal = 0;
    for (const auto& client : clients_) {
        if (!client.active || !client.welcomed || client.team == 0) continue;
        if (client.team == 1) { ++tTotal; if (client.alive) ++tAlive; }
        else { ++ctTotal; if (client.alive) ++ctAlive; }
    }
    for (const auto& bot : bots_) {
        if (!bot.active) continue;
        if (bot.team == 1) { ++tTotal; if (bot.alive) ++tAlive; }
        else { ++ctTotal; if (bot.alive) ++ctAlive; }
    }

    if (tTotal > 0 && ctTotal > 0) {
        if (tAlive == 0 && ctAlive > 0) { finishRound(2, now); return; }
        if (ctAlive == 0 && tAlive > 0) { finishRound(1, now); return; }
    }

    if (now >= roundEndTime_) {
        int winner = 0;
        if (tAlive > ctAlive) winner = 1;
        else if (ctAlive > tAlive) winner = 2;
        finishRound(winner, now);
    }
}

void DedicatedServer::finishRound(int winnerTeam, double now) {
    if (matchPhase_ != MatchPhase::Running) return;
    if (winnerTeam == 1) ++tScore_;
    else if (winnerTeam == 2) ++ctScore_;

    matchPhase_ = MatchPhase::RoundRestarting;
    roundRestartTime_ = now + static_cast<double>(kRoundRestartDelayMs) / 1000.0;
    for (auto& client : clients_) {
        if (!client.active || !client.welcomed) continue;
        client.movement.velocity = glm::vec3(0.0f);
        client.input.forward = 0.0f;
        client.input.right = 0.0f;
        client.input.buttons = 0;
        client.previousButtons = 0;
    }
    broadcastEvent(GameEventType::RoundEnd, WeaponId::Deagle, 0, 0, glm::vec3(0.0f), glm::vec3(0.0f), EventFlagNone, true);
    const std::string winnerText = winnerTeam == 1 ? "T win the round." : winnerTeam == 2 ? "CT win the round." : "Round draw.";
    broadcastNotification(NotificationType::Info, winnerText);
    std::cout << "[round] " << static_cast<int>(roundNumber_) << "/" << static_cast<int>(kRoundsPerMatch)
              << " finished. " << winnerText << " Score CT " << static_cast<int>(ctScore_) << " : " << static_cast<int>(tScore_) << " T\n";
}

void DedicatedServer::startNextRound(double now) {
    if (roundNumber_ == kSideSwapAfterRound) swapSides();
    ++roundNumber_;
    if (roundNumber_ > kRoundsPerMatch) {
        beginMatchRestart(now);
        return;
    }

    matchPhase_ = MatchPhase::Running;
    roundEndTime_ = now + (deathmatch_ ? 1800.0 : static_cast<double>(kRoundDurationMs) / 1000.0);
    buyEndTime_ = now + static_cast<double>(kBuyDurationMs) / 1000.0;
    roundRestartTime_ = 0.0;

    for (auto& client : clients_) {
        if (!client.active || !client.welcomed || client.team == 0) continue;
        client.buyUntilTime = now + static_cast<double>(kBuyDurationMs) / 1000.0;
        respawn(client, false);
    }
    for (auto& bot : bots_) if (bot.active) respawnBot(bot);

    broadcastEvent(GameEventType::RoundStart, WeaponId::Deagle, 0, 0, glm::vec3(0.0f), glm::vec3(0.0f), EventFlagNone, true);
    broadcastNotification(NotificationType::Info, "Round " + std::to_string(roundNumber_) + "/" + std::to_string(kRoundsPerMatch) + " started.");
}

void DedicatedServer::swapSides() {
    for (auto& client : clients_) {
        if (!client.active || !client.welcomed || client.team == 0) continue;
        client.team = client.team == 1 ? 2 : 1;
    }
    for (auto& bot : bots_) if (bot.active) bot.team = bot.team == 1 ? 2 : 1;
    broadcastNotification(NotificationType::Info, "Halftime - teams have switched sides.");
    std::cout << "[round] Halftime side swap.\n";
}

void DedicatedServer::beginMatchRestart(double now) {
    matchPhase_ = MatchPhase::MatchRestarting;
    matchRestartTime_ = now + static_cast<double>(kMatchRestartDelayMs) / 1000.0;
    for (auto& client : clients_) {
        if (!client.active || !client.welcomed) continue;
        client.movement.velocity = glm::vec3(0.0f);
        client.input.forward = 0.0f;
        client.input.right = 0.0f;
        client.input.buttons = 0;
        client.previousButtons = 0;
    }
    broadcastEvent(GameEventType::MatchRestart, WeaponId::Deagle, 0, 0, glm::vec3(0.0f), glm::vec3(0.0f), EventFlagNone, true);
    broadcastNotification(NotificationType::Info, "Match finished. New match starts shortly.");
}

void DedicatedServer::resetMatch(double now) {
    ++matchNumber_;
    matchPhase_ = MatchPhase::Running;
    matchEndTime_ = now + (deathmatch_ ? 1800.0 : static_cast<double>(kRoundsPerMatch) * 153.0 + 5.0);
    roundEndTime_ = now + (deathmatch_ ? 1800.0 : static_cast<double>(kRoundDurationMs) / 1000.0);
    buyEndTime_ = now + static_cast<double>(kBuyDurationMs) / 1000.0;
    matchRestartTime_ = 0.0;
    roundRestartTime_ = 0.0;
    roundNumber_ = 1;
    ctScore_ = 0;
    tScore_ = 0;

    for (auto& client : clients_) {
        if (!client.active || !client.welcomed) continue;
        client.frags = 0;
        client.deaths = 0;
        client.money = kStartingMoney;
        client.hasKnife = true;
        client.hasDeagle = true;
        client.hasAk47 = false;
        client.buyUntilTime = now + static_cast<double>(kBuyDurationMs) / 1000.0;
        if (client.team == 0) {
            client.alive = false;
            client.health = 100;
            client.movement.velocity = glm::vec3(0.0f);
            continue;
        }
        respawn(client, false);
    }
    for (auto& bot : bots_) if (bot.active) { bot.frags = 0; bot.deaths = 0; respawnBot(bot); }
    broadcastNotification(NotificationType::Info, deathmatch_ ? "New 30-minute Deathmatch started." : "New 16-round match started. Starting money: $800.");
    std::cout << "[match] Match #" << matchNumber_ << " started. 16 rounds, halftime after round 8.\n";
}

void DedicatedServer::processWeapon(ClientSlot& shooter, double now, std::uint16_t pressedButtons) {
    WeaponId requested = sanitizeWeapon(shooter.input.weapon);
    if (requested == WeaponId::AK47 && !shooter.hasAk47) requested = shooter.weapon;
    if (requested == WeaponId::Deagle && !shooter.hasDeagle) requested = shooter.weapon;
    if (requested == WeaponId::Knife && !shooter.hasKnife) requested = shooter.weapon;
    if (requested != shooter.weapon) {
        
        if (shooter.weapon == WeaponId::Deagle) {
            shooter.deagleAmmo = shooter.ammo;
            shooter.deagleReserve = shooter.reserveAmmo;
        } else if (shooter.weapon == WeaponId::AK47) {
            shooter.akAmmo = shooter.ammo;
            shooter.akReserve = shooter.reserveAmmo;
        }

        shooter.weapon = requested;
        if (shooter.weapon == WeaponId::Deagle) {
            shooter.ammo = shooter.deagleAmmo;
            shooter.reserveAmmo = shooter.deagleReserve;
        } else if (shooter.weapon == WeaponId::AK47) {
            shooter.ammo = shooter.akAmmo;
            shooter.reserveAmmo = shooter.akReserve;
        } else {
            shooter.ammo = 0;
            shooter.reserveAmmo = 0;
        }

        shooter.reloadFinish = 0.0;
        shooter.recoilIndex = 0;
        shooter.nextFireTime = (std::max)(shooter.nextFireTime,
            now + (shooter.weapon == WeaponId::AK47 ? kAk47DeployTime : shooter.weapon == WeaponId::Knife ? 0.35 : 0.45));
        return;
    }

    if (shooter.weapon == WeaponId::Deagle) {
        if (shooter.reloadFinish > 0.0 && now >= shooter.reloadFinish) {
            const int need = 7 - shooter.ammo;
            const int amount = (std::min)(need, shooter.reserveAmmo);
            shooter.ammo += amount;
            shooter.reserveAmmo -= amount;
            shooter.deagleAmmo = shooter.ammo;
            shooter.deagleReserve = shooter.reserveAmmo;
            shooter.reloadFinish = 0.0;
        }

        if ((pressedButtons & ButtonReload) != 0 && shooter.reloadFinish <= 0.0 &&
            shooter.ammo < 7 && shooter.reserveAmmo > 0) {
            shooter.reloadFinish = now + kDeagleReloadTime;
            broadcastEvent(GameEventType::ReloadStart, WeaponId::Deagle, shooter.id, 0,
                shooter.movement.position, glm::vec3(0.0f), EventFlagNone, false);
            return;
        }

        if ((pressedButtons & ButtonFire) == 0) return;
        if (shooter.reloadFinish > 0.0 || shooter.ammo <= 0 || now < shooter.nextFireTime) return;

        shooter.nextFireTime = now + kDeagleFireInterval;
        shooter.lastShotTime = now;
        ++shooter.recoilIndex;
        --shooter.ammo;
        shooter.deagleAmmo = shooter.ammo;
        broadcastEvent(GameEventType::WeaponFire, WeaponId::Deagle, shooter.id, 0,
            shooter.movement.position + glm::vec3(0.0f, shooter.movement.ducked ? 1.18f : 1.62f, 0.0f),
            aimDirection(shooter.input.yaw, shooter.input.pitch));
        fireDeagle(shooter);
        return;
    }

    if (shooter.weapon == WeaponId::AK47) {
        if (shooter.reloadFinish > 0.0 && now >= shooter.reloadFinish) {
            const int need = 30 - shooter.ammo;
            const int amount = (std::min)(need, shooter.reserveAmmo);
            shooter.ammo += amount;
            shooter.reserveAmmo -= amount;
            shooter.akAmmo = shooter.ammo;
            shooter.akReserve = shooter.reserveAmmo;
            shooter.reloadFinish = 0.0;
            broadcastEvent(GameEventType::ReloadEnd, WeaponId::AK47, shooter.id, 0,
                shooter.movement.position, glm::vec3(0.0f), EventFlagNone, false);
        }

        if ((pressedButtons & ButtonReload) != 0 && shooter.reloadFinish <= 0.0 &&
            shooter.ammo < 30 && shooter.reserveAmmo > 0) {
            shooter.reloadFinish = now + kAk47ReloadTime;
            broadcastEvent(GameEventType::ReloadStart, WeaponId::AK47, shooter.id, 0,
                shooter.movement.position, glm::vec3(0.0f), EventFlagNone, false);
            return;
        }

        
        if ((shooter.input.buttons & ButtonFire) == 0) return;
        if (shooter.reloadFinish > 0.0 || shooter.ammo <= 0 || now < shooter.nextFireTime) return;

        shooter.nextFireTime = now + kAk47FireInterval;
        shooter.lastShotTime = now;
        ++shooter.recoilIndex;
        --shooter.ammo;
        shooter.akAmmo = shooter.ammo;
        broadcastEvent(GameEventType::WeaponFire, WeaponId::AK47, shooter.id, 0,
            shooter.movement.position + glm::vec3(0.0f, shooter.movement.ducked ? 1.18f : 1.62f, 0.0f),
            aimDirection(shooter.input.yaw, shooter.input.pitch));
        fireAk47(shooter);
        return;
    }

    const bool alt = (shooter.input.buttons & ButtonAltFire) != 0;
    const bool primary = (shooter.input.buttons & ButtonFire) != 0;
    if (!alt && !primary) return;
    if (now < shooter.nextFireTime) return;

    shooter.nextFireTime = now + (alt ? kKnifeStabInterval : kKnifeSlashInterval);
    broadcastEvent(GameEventType::KnifeSwing, WeaponId::Knife, shooter.id, 0,
        shooter.movement.position + glm::vec3(0.0f, 1.30f, 0.0f),
        aimDirection(shooter.input.yaw, shooter.input.pitch * 0.35f),
        alt ? EventFlagAltFire : EventFlagNone);
    fireKnife(shooter, alt);
}

void DedicatedServer::fireDeagle(ClientSlot& shooter) {
    fireHitscan(shooter, WeaponId::Deagle, kDeagleBodyDamage);
}

void DedicatedServer::fireAk47(ClientSlot& shooter) {
    fireHitscan(shooter, WeaponId::AK47, kAk47BodyDamage);
}

void DedicatedServer::fireHitscan(ClientSlot& shooter, WeaponId weapon, int bodyDamage) {
    shooter.spawnProtectedUntil = 0.0;
    const float eyeHeight = shooter.movement.ducked ? 1.18f : 1.62f;
    const glm::vec3 origin = shooter.movement.position + glm::vec3(0.0f, eyeHeight, 0.0f);

    const float speed = std::sqrt(shooter.movement.velocity.x * shooter.movement.velocity.x +
                                  shooter.movement.velocity.z * shooter.movement.velocity.z);
    const float spreadRadius = spreadForState(weapon, shooter.movement.grounded, shooter.movement.ducked, speed);

    const std::uint32_t seed = shooter.input.shotSeed
        ? shooter.input.shotSeed
        : (shooter.input.sequence ^ shooter.id * 0x9E3779B9u);
    const glm::vec2 spread = deterministicSpread(seed, spreadRadius);
    const glm::vec3 dir = applySpreadToAim(shooter.input.yaw, shooter.input.pitch, spread);
    const RaycastHit wall = map_.raycastWorldDetailed(origin, dir, 250.0f);

    ClientSlot* bestTarget = nullptr;
    float bestDistance = wall.hit ? wall.distance : 250.0f;
    bool headshot = false;
    float damageScale = 1.0f;

    for (auto& target : clients_) {
        if (!target.active || !target.welcomed || !target.alive || target.spawnProtectedUntil > nowSeconds() || target.id == shooter.id || (!deathmatch_ && target.team == shooter.team)) continue;
        for (const auto& hitbox : buildPlayerHitboxes(target.movement.position, target.movement.ducked)) {
            float t{};
            if (rayAabb(origin, dir, hitbox.center, hitbox.halfExtents, t) && t < bestDistance) {
                bestDistance = t;
                bestTarget = &target;
                headshot = hitbox.head;
                damageScale = hitbox.damageScale;
            }
        }
    }

    BotSlot* bestBot = nullptr;
    for (auto& bot : bots_) {
        if (!bot.active || !bot.alive || bot.spawnProtectedUntil > nowSeconds() || (!deathmatch_ && bot.team == shooter.team)) continue;
        for (const auto& hitbox : buildPlayerHitboxes(bot.movement.position, bot.movement.ducked)) {
            float t{};
            if (rayAabb(origin, dir, hitbox.center, hitbox.halfExtents, t) && t < bestDistance) {
                bestDistance = t; bestTarget = nullptr; bestBot = &bot; headshot = hitbox.head; damageScale = hitbox.damageScale;
            }
        }
    }

    if (bestBot) {
        const glm::vec3 hitPos = origin + dir * bestDistance;
        const int damage = static_cast<int>(std::round(bodyDamage * damageScale));
        damageBot(shooter, *bestBot, damage, headshot, hitPos, -dir);
    } else if (bestTarget) {
        const glm::vec3 hitPos = origin + dir * bestDistance;
        const int damage = static_cast<int>(std::round(bodyDamage * damageScale));
        damageTarget(shooter, *bestTarget, damage, headshot, hitPos, -dir);
    } else if (wall.hit) {
        broadcastEvent(GameEventType::BulletImpact, weapon, shooter.id, 0, wall.position, wall.normal);
    }
}

void DedicatedServer::fireKnife(ClientSlot& shooter, bool altFire) {
    shooter.spawnProtectedUntil = 0.0;
    const glm::vec3 origin = shooter.movement.position + glm::vec3(0.0f, 1.30f, 0.0f);
    const glm::vec3 dir = aimDirection(shooter.input.yaw, shooter.input.pitch * 0.35f);
    const float range = altFire ? 1.55f : 1.85f;
    const RaycastHit wall = map_.raycastWorldDetailed(origin, dir, range);

    ClientSlot* bestTarget = nullptr;
    float bestDistance = wall.hit ? (std::min)(range, wall.distance) : range;
    for (auto& target : clients_) {
        if (!target.active || !target.welcomed || !target.alive || target.spawnProtectedUntil > nowSeconds() || target.id == shooter.id || (!deathmatch_ && target.team == shooter.team)) continue;
        float t{};
        const glm::vec3 body = target.movement.position + glm::vec3(0.0f, 1.05f, 0.0f);
        if (raySphere(origin, dir, body, 0.52f, t) && t < bestDistance) {
            bestDistance = t;
            bestTarget = &target;
        }
    }

    if (bestTarget) {
        const glm::vec3 hitPos = origin + dir * bestDistance;
        damageTarget(shooter, *bestTarget, altFire ? kKnifeStabDamage : kKnifeSlashDamage, false, hitPos, -dir);
    } else if (wall.hit) {
        broadcastEvent(GameEventType::BulletImpact, WeaponId::Knife, shooter.id, 0, wall.position, wall.normal,
            altFire ? EventFlagAltFire : EventFlagNone);
    }
}

void DedicatedServer::damageTarget(
    ClientSlot& shooter,
    ClientSlot& target,
    int damage,
    bool headshot,
    const glm::vec3& hitPosition,
    const glm::vec3& hitNormal
) {
    target.health -= damage;
    broadcastEvent(GameEventType::BloodImpact, shooter.weapon, shooter.id, target.id,
        hitPosition, hitNormal, headshot ? EventFlagHeadshot : EventFlagNone);

    if (target.health > 0) return;

    target.health = 0;
    target.alive = false;
    target.hasAk47 = false;
    target.hasDeagle = true;
    target.deaths++;
    target.respawnTime = nowSeconds() + kRespawnDelay;
    shooter.frags++;
    const int reward = headshot ? kHeadshotReward : kKillReward;
    shooter.money = (std::min)(kMaxMoney, shooter.money + reward);
    sendNotification(shooter.peer, NotificationType::Economy, "+$" + std::to_string(reward) + (headshot ? " headshot kill." : " enemy kill."));

    broadcastEvent(GameEventType::PlayerKilled, shooter.weapon, shooter.id, target.id,
        hitPosition, hitNormal, headshot ? EventFlagHeadshot : EventFlagNone, true);

    std::cout << "[kill] " << shooter.name << " > " << target.name
              << " [" << weaponLogName(shooter.weapon) << "]"
              << (headshot ? " [headshot]" : "") << '\n';
}

glm::vec3 DedicatedServer::randomSpawn() {
    static std::mt19937 rng(std::random_device{}());
    const auto& spawns = map_.spawns();
    if (spawns.empty()) return map_.spawnFor(0,0);
    std::uniform_int_distribution<std::size_t> pick(0,spawns.size()-1);
    std::uniform_real_distribution<float> offset(-24.0f,24.0f);
    glm::vec3 fallback = spawns[pick(rng)].position;
    float bestScore = -1.0f;
    auto evaluate = [&](const glm::vec3& candidate) {
        if (map_.isPlayerSolid(candidate) || !map_.isGrounded(candidate)) return;
        float nearest = 1000.0f;
        int exposed = 0;
        auto check = [&](const glm::vec3& pos) {
            const float distance = glm::length(pos-candidate);
            nearest = (std::min)(nearest,distance);
            if (distance > 25.0f || distance < 0.01f) return;
            const auto ray = map_.raycastWorldDetailed(candidate+glm::vec3(0,1.3f,0),(pos-candidate)/distance,distance);
            if (!ray.hit || ray.distance >= distance-0.15f) ++exposed;
        };
        for (const auto& c:clients_) if(c.active&&c.alive) check(c.movement.position);
        for (const auto& b:bots_) if(b.active&&b.alive) check(b.movement.position);
        const float score = (std::min)(nearest,60.0f) / (1.0f+exposed*2.0f);
        if (score > bestScore) { bestScore=score; fallback=candidate; }
    };
    for (const auto& spawn:spawns) evaluate(spawn.position);
    for (int i=0;i<128;++i) {
        const auto base = spawns[pick(rng)].position;
        const auto candidate = base + glm::vec3(offset(rng),0,offset(rng));
        if (glm::length(map_.tracePlayerMove(base,candidate)-candidate)>0.1f) continue;
        evaluate(candidate);
    }
    return fallback;
}

void DedicatedServer::respawn(ClientSlot& slot, bool resetScore) {
    slot.alive = false;
    slot.spawnProtectedUntil = deathmatch_ ? nowSeconds() + kSpawnProtection : 0.0;
    slot.health = 100;
    slot.armor = 0;
    slot.deagleAmmo = 7;
    if (!slot.hasDeagle) slot.deagleReserve = 0;
    if (slot.hasAk47) slot.akAmmo = 30;
    else { slot.akAmmo = 0; slot.akReserve = 0; }
    slot.weapon = slot.hasDeagle ? WeaponId::Deagle : WeaponId::Knife;
    slot.ammo = slot.weapon == WeaponId::Deagle ? slot.deagleAmmo : 0;
    slot.reserveAmmo = slot.weapon == WeaponId::Deagle ? slot.deagleReserve : 0;
    if (deathmatch_) {
        slot.hasKnife = slot.hasDeagle = slot.hasAk47 = true;
        slot.deagleAmmo=7; slot.deagleReserve=35;
        slot.akAmmo=30; slot.akReserve=90;
        slot.weapon=WeaponId::AK47; slot.ammo=30; slot.reserveAmmo=90;
    }
    slot.reloadFinish = 0.0;
    slot.nextFireTime = 0.0;
    slot.previousButtons = 0;
    slot.input = ClientInputPacket{};
    slot.input.weapon = static_cast<std::uint8_t>(slot.weapon);
    slot.recoilIndex = 0;
    slot.lastShotTime = 0.0;
    if (resetScore) {
        slot.frags = 0;
        slot.deaths = 0;
    }
    slot.movement = MovementState{};
    slot.movement.position = deathmatch_ ? randomSpawn() : map_.spawnFor(static_cast<size_t>(slot.id - 1), slot.team > 0 ? slot.team : 0);
    slot.alive = true;
    slot.movement.grounded = map_.isGrounded(slot.movement.position);
}

void DedicatedServer::broadcastSnapshot() {
    if (!host_) return;

    ServerSnapshotPacket snapshot{};
    snapshot.serverTick = serverTick_;
    snapshot.matchNumber = matchNumber_;
    snapshot.matchPhase = static_cast<std::uint8_t>(matchPhase_);
    snapshot.roundNumber = roundNumber_;
    snapshot.ctScore = ctScore_;
    snapshot.tScore = tScore_;
    const double now = nowSeconds();
    snapshot.matchTimeRemainingMs = static_cast<std::uint32_t>((std::max)(0.0, matchEndTime_ - now) * 1000.0);
    snapshot.roundTimeRemainingMs = matchPhase_ == MatchPhase::Running ? static_cast<std::uint32_t>((std::max)(0.0, roundEndTime_ - now) * 1000.0) : 0u;
    snapshot.buyTimeRemainingMs = matchPhase_ == MatchPhase::Running ? static_cast<std::uint32_t>((std::max)(0.0, buyEndTime_ - now) * 1000.0) : 0u;

    for (const auto& client : clients_) {
        if (!client.active || !client.welcomed || snapshot.playerCount >= kMaxPlayers) continue;

        auto& out = snapshot.players[snapshot.playerCount++];
        out.id = client.id;
        copyText(out.name, client.name.c_str());
        out.position = {client.movement.position.x, client.movement.position.y, client.movement.position.z};
        out.velocity = {client.movement.velocity.x, client.movement.velocity.y, client.movement.velocity.z};
        out.yaw = client.input.yaw;
        out.pitch = client.input.pitch;
        out.lastProcessedInput = client.lastProcessedInput;
        out.health = static_cast<std::int16_t>(client.health);
        out.armor = static_cast<std::int16_t>(client.armor);
        out.ammo = static_cast<std::int16_t>(client.ammo);
        out.reserveAmmo = static_cast<std::int16_t>(client.reserveAmmo);
        out.frags = static_cast<std::int16_t>(client.frags);
        out.deaths = static_cast<std::int16_t>(client.deaths);
        out.money = client.money;
        out.buyTimeRemainingMs = static_cast<std::uint32_t>((std::max)(0.0, client.buyUntilTime - now) * 1000.0);
        out.ping = client.peer ? static_cast<std::uint16_t>((std::min)(client.peer->roundTripTime, 65535u)) : 0;
        out.team = static_cast<std::uint8_t>(client.team);
        out.alive = client.alive ? 1 : 0;
        out.ownedWeapons = (client.hasKnife ? 1u : 0u) | (client.hasDeagle ? 2u : 0u) | (client.hasAk47 ? 4u : 0u);
        out.weapon = static_cast<std::uint8_t>(client.weapon);
        out.ducked = client.movement.ducked ? 1u : 0u;
    }

    for (const auto& bot : bots_) {
        if (!bot.active || snapshot.playerCount >= kMaxPlayers) continue;
        auto& out = snapshot.players[snapshot.playerCount++];
        out.id = bot.id; copyText(out.name, bot.name.c_str());
        out.position = {bot.movement.position.x, bot.movement.position.y, bot.movement.position.z};
        out.velocity = {bot.movement.velocity.x, bot.movement.velocity.y, bot.movement.velocity.z};
        out.yaw = bot.yaw; out.pitch = bot.pitch; out.health = static_cast<std::int16_t>(bot.health);
        out.armor = static_cast<std::int16_t>(bot.armor); out.ammo = static_cast<std::int16_t>(bot.ammo);
        out.reserveAmmo = static_cast<std::int16_t>(bot.reserveAmmo); out.frags = static_cast<std::int16_t>(bot.frags);
        out.deaths = static_cast<std::int16_t>(bot.deaths); out.money = 0; out.ping = 0; out.team = static_cast<std::uint8_t>(bot.team);
        out.alive = bot.alive ? 1u : 0u; out.weapon = static_cast<std::uint8_t>(bot.weapon); out.ducked = bot.movement.ducked ? 1u : 0u;
    }

    const std::size_t packetSize = offsetof(ServerSnapshotPacket, players)
        + static_cast<std::size_t>(snapshot.playerCount) * sizeof(PlayerSnapshot);
    ENetPacket* packet = enet_packet_create(&snapshot, packetSize, 0);
    enet_host_broadcast(host_, 1, packet);
}

void DedicatedServer::broadcastEvent(
    GameEventType type,
    WeaponId weapon,
    std::uint32_t actorId,
    std::uint32_t targetId,
    const glm::vec3& position,
    const glm::vec3& normal,
    std::uint8_t flags,
    bool reliable
) {
    if (!host_) return;
    ServerGameEventPacket event{};
    event.serial = ++eventSerial_;
    event.eventType = static_cast<std::uint8_t>(type);
    event.weapon = static_cast<std::uint8_t>(weapon);
    event.flags = flags;
    event.actorId = actorId;
    event.targetId = targetId;
    event.position = {position.x, position.y, position.z};
    event.normal = {normal.x, normal.y, normal.z};
    ENetPacket* packet = enet_packet_create(&event, sizeof(event), reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
    enet_host_broadcast(host_, reliable ? 0 : 1, packet);
}

void DedicatedServer::sendConsoleOutput(ENetPeer* peer, const std::string& text) {
    if (!peer) return;
    ServerConsoleOutputPacket out{}; copyText(out.text, text.c_str());
    ENetPacket* packet = enet_packet_create(&out, sizeof(out), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer, 0, packet);
}

void DedicatedServer::handleConsoleCommand(ClientSlot& sender, const ClientConsoleCommandPacket& packet) {
    std::string command(packet.command, boundedLength(packet.command, kConsoleTextLength));
    std::istringstream ss(command); std::string name; ss >> name;
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    const bool dev = sender.name == "D4NTE";
    auto requireDev = [&]() { if (!dev) { sendConsoleOutput(sender.peer, "Developer command only."); return false; } return true; };
    if (name == "ls_restartgame") { if (!requireDev()) return; resetMatch(nowSeconds()); sendConsoleOutput(sender.peer, "Game restarted."); return; }
    if (name == "ls_giveammo") {
        if (!requireDev()) return; std::string w; ss >> w;
        if (w == "ak47") { sender.akReserve += 90; if (sender.weapon == WeaponId::AK47) sender.reserveAmmo = sender.akReserve; sendConsoleOutput(sender.peer, "AK-47 ammo added."); }
        else if (w == "deagle") { sender.deagleReserve += 35; if (sender.weapon == WeaponId::Deagle) sender.reserveAmmo = sender.deagleReserve; sendConsoleOutput(sender.peer, "Deagle ammo added."); }
        else sendConsoleOutput(sender.peer, "usage: ls_giveammo <ak47|deagle>");
        return;
    }
    if (name == "ls_giveweapon") {
        if (!requireDev()) return; std::string w; ss >> w;
        if (w == "ak47") { sender.hasAk47 = true; sender.reloadFinish = 0.0; sender.weapon = WeaponId::AK47; sender.akAmmo = 30; sender.akReserve = 90; sender.ammo=30; sender.reserveAmmo=90; }
        else if (w == "deagle") { sender.hasDeagle = true; sender.reloadFinish = 0.0; sender.weapon = WeaponId::Deagle; sender.deagleAmmo=7; sender.deagleReserve=35; sender.ammo=7; sender.reserveAmmo=35; }
        else if (w == "knife") { sender.hasKnife = true; sender.reloadFinish = 0.0; sender.weapon = WeaponId::Knife; sender.ammo=0; sender.reserveAmmo=0; }
        else { sendConsoleOutput(sender.peer, "usage: ls_giveweapon <ak47|deagle|knife>"); return; }
        sender.input.weapon = static_cast<std::uint8_t>(sender.weapon); sendConsoleOutput(sender.peer, "Weapon granted."); return;
    }
    if (name == "ls_bots_addct") { if (!requireDev()) return; sendConsoleOutput(sender.peer, addBot(2) ? "CT bot added." : "No free bot slot."); return; }
    if (name == "ls_bots_addt") { if (!requireDev()) return; sendConsoleOutput(sender.peer, addBot(1) ? "T bot added." : "No free bot slot."); return; }
    if (name == "ls_bots_removect") { if (!requireDev()) return; sendConsoleOutput(sender.peer, removeBot(2) ? "CT bot removed." : "No CT bot to remove."); return; }
    if (name == "ls_bots_removet") { if (!requireDev()) return; sendConsoleOutput(sender.peer, removeBot(1) ? "T bot removed." : "No T bot to remove."); return; }
    if (name == "ls_bots_ai") {
        if (!requireDev()) return; std::string v; ss >> v; std::transform(v.begin(),v.end(),v.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        if (v=="true"||v=="1"||v=="on") botsAiEnabled_=true; else if (v=="false"||v=="0"||v=="off") botsAiEnabled_=false; else { sendConsoleOutput(sender.peer,"usage: ls_bots_ai true/false"); return; }
        sendConsoleOutput(sender.peer, std::string("bots ai: ") + (botsAiEnabled_?"true":"false")); return;
    }
    sendConsoleOutput(sender.peer, "Unknown server command.");
}

DedicatedServer::BotSlot* DedicatedServer::addBot(int team) {
    for (auto& bot : bots_) if (!bot.active) {
        bot = BotSlot{}; bot.active=true; bot.id=nextBotId_++; bot.team=team; bot.name = std::string(team==2?"CT Bot ":"T Bot ") + std::to_string(bot.id%1000); respawnBot(bot);
        std::cout << "[bots] added " << bot.name << " [team " << team << "]\n"; return &bot;
    } return nullptr;
}

bool DedicatedServer::removeBot(int team) {
    for (auto it=bots_.rbegin(); it!=bots_.rend(); ++it) if (it->active && it->team==team) { std::cout<<"[bots] removed "<<it->name<<"\n"; *it=BotSlot{}; return true; } return false;
}

void DedicatedServer::respawnBot(BotSlot& bot) {
    bot.alive=false; bot.spawnProtectedUntil=deathmatch_ ? nowSeconds()+kSpawnProtection : 0.0; bot.health=100; bot.armor=0; bot.weapon=WeaponId::AK47; bot.ammo=30; bot.reserveAmmo=90; bot.nextFireTime=0; bot.respawnTime=0;
    bot.movement=MovementState{}; bot.movement.position=deathmatch_ ? randomSpawn() : map_.spawnFor(static_cast<size_t>(bot.id%16), bot.team); bot.movement.grounded=map_.isGrounded(bot.movement.position); bot.alive=true;
}

void DedicatedServer::damageBot(ClientSlot& shooter, BotSlot& target, int damage, bool headshot, const glm::vec3& hitPosition, const glm::vec3& hitNormal) {
    target.health -= damage; broadcastEvent(GameEventType::BloodImpact, shooter.weapon, shooter.id, target.id, hitPosition, hitNormal, headshot?EventFlagHeadshot:EventFlagNone);
    if (target.health>0) return; target.health=0; target.alive=false; target.deaths++; target.respawnTime=nowSeconds()+7.0+(target.id%5)*0.6; shooter.frags++; const int reward=headshot?kHeadshotReward:kKillReward; shooter.money=(std::min)(kMaxMoney,shooter.money+reward); sendNotification(shooter.peer,NotificationType::Economy,"+$"+std::to_string(reward)+(headshot?" headshot kill.":" enemy kill."));
    broadcastEvent(GameEventType::PlayerKilled, shooter.weapon, shooter.id, target.id, hitPosition, hitNormal, headshot?EventFlagHeadshot:EventFlagNone, true);
    std::cout << "[kill] " << shooter.name << " > " << target.name << " [" << weaponLogName(shooter.weapon) << "]\n";
}

void DedicatedServer::tickBots(float dt, double now) {
    for (auto& bot : bots_) {
        if (!bot.active) continue;
        if (!bot.alive && deathmatch_) { if (matchPhase_ == MatchPhase::Running && now >= bot.respawnTime) respawnBot(bot); continue; }
        if (!bot.alive) continue;
        if (!botsAiEnabled_ || matchPhase_!=MatchPhase::Running) { bot.movement.velocity=glm::vec3(0); continue; }
        auto canSee = [&](const glm::vec3& pos) {
            const auto delta = pos-bot.movement.position;
            const float distance = glm::length(delta);
            if (distance < 0.01f || distance > 25.0f) return false;
            const auto hit = map_.raycastWorldDetailed(bot.movement.position+glm::vec3(0,1.3f,0),delta/distance,distance);
            return !hit.hit || hit.distance >= distance-0.15f;
        };
        ClientSlot* target=nullptr; BotSlot* botTarget=nullptr; float best=1e9f;
        for (auto& c:clients_) if(c.active&&c.welcomed&&c.alive&&c.spawnProtectedUntil<=now&&(deathmatch_||c.team!=bot.team)) { float d=glm::length(c.movement.position-bot.movement.position); if(d<best && canSee(c.movement.position)){best=d;target=&c;botTarget=nullptr;} }
        for (auto& other:bots_) if(other.active&&other.alive&&other.spawnProtectedUntil<=now&&other.id!=bot.id&&(deathmatch_||other.team!=bot.team)) { float d=glm::length(other.movement.position-bot.movement.position); if(d<best && canSee(other.movement.position)){best=d;target=nullptr;botTarget=&other;} }
        const bool hasTarget = target || botTarget;
        const glm::vec3 targetPos = target ? target->movement.position : botTarget ? botTarget->movement.position : bot.movement.position;
        glm::vec3 delta=targetPos-bot.movement.position;
        const glm::vec3 eye=bot.movement.position+glm::vec3(0,1.3f,0);
        const glm::vec3 sight=targetPos+glm::vec3(0,1.3f,0)-eye;
        const float sightLength=glm::length(sight);
        bool visible=false;
        if(hasTarget && sightLength>0.01f) {
            const auto hit=map_.raycastWorldDetailed(eye,sight/sightLength,sightLength);
            visible=!hit.hit || hit.distance>=sightLength-0.15f;
        }
        static std::mt19937 rng(std::random_device{}());
        if (visible) bot.yaw=std::atan2(delta.x,-delta.z)*57.2957795f;
        else {
            const auto ahead=aimDirection(bot.roamYaw,0);
            const auto wall=map_.raycastWorldDetailed(eye,ahead,1.5f);
            if(now>=bot.nextRoamTime || wall.hit) {
                bot.roamYaw += std::uniform_real_distribution<float>(65.0f,180.0f)(rng);
                bot.nextRoamTime=now+std::uniform_real_distribution<double>(1.0,3.0)(rng);
            }
            bot.yaw=bot.roamYaw;
        }
        MovementInput mi{}; mi.forward = !visible || best>8.0f?0.8f:best<3.0f?-0.6f:0.0f; mi.yaw=bot.yaw; const bool airborne = !bot.movement.grounded;
        const float impactSpeed = -bot.movement.velocity.y + MovementConfig{}.svGravity * dt;
        simulateMovement(bot.movement,mi,dt,map_);
        if (airborne && bot.movement.grounded && impactSpeed > 580.0f / MovementConfig::goldSrcUnitsPerWorldUnit) {
            const int damage = (std::min)(100, static_cast<int>((impactSpeed * MovementConfig::goldSrcUnitsPerWorldUnit - 580.0f) * 100.0f / 444.0f));
            bot.health = (std::max)(0, bot.health - damage);
            if (bot.health == 0) {
                bot.alive = false;
                bot.deaths++;
                bot.respawnTime = now + 7.0 + (bot.id % 5) * 0.6;
                continue;
            }
        }
        if (visible && best<22.0f && now>=bot.nextFireTime && now>=bot.spawnProtectedUntil) {
            glm::vec3 origin=bot.movement.position+glm::vec3(0,1.62f,0), aim=targetPos+glm::vec3(0,1.15f,0)-origin; float dist=glm::length(aim); if(dist>0.001f) aim/=dist;
            RaycastHit wall=map_.raycastWorldDetailed(origin,aim,dist); if(!wall.hit || wall.distance>=dist-0.15f) {
                if (bot.ammo <= 0) {
                     if (deathmatch_ && bot.reserveAmmo == 0) bot.reserveAmmo=90;
                     const int amount = (std::min)(30, bot.reserveAmmo);
                     bot.ammo = amount;
                     bot.reserveAmmo -= amount;
                     bot.nextFireTime = now + kAk47ReloadTime;
                     continue;
                 }
                 bot.nextFireTime=now+std::uniform_real_distribution<double>(0.40,0.85)(rng); --bot.ammo; broadcastEvent(GameEventType::WeaponFire,WeaponId::AK47,bot.id,0,origin,aim);
                if (std::uniform_real_distribution<float>(0.0f,1.0f)(rng)>0.38f) continue;
                if (target) { target->health-=18; broadcastEvent(GameEventType::BloodImpact,WeaponId::AK47,bot.id,target->id,target->movement.position+glm::vec3(0,1.1f,0),-aim); if(target->health<=0){ target->health=0; target->alive=false; target->deaths++; target->respawnTime=now+kRespawnDelay; bot.frags++; broadcastEvent(GameEventType::PlayerKilled,WeaponId::AK47,bot.id,target->id,target->movement.position,-aim,EventFlagNone,true); std::cout<<"[kill] "<<bot.name<<" > "<<target->name<<" [ak47]\n"; } }
                else if (botTarget) { botTarget->health-=18; broadcastEvent(GameEventType::BloodImpact,WeaponId::AK47,bot.id,botTarget->id,botTarget->movement.position+glm::vec3(0,1.1f,0),-aim); if(botTarget->health<=0){ botTarget->health=0; botTarget->alive=false; botTarget->deaths++; botTarget->respawnTime=now+7.0+(botTarget->id%5)*0.6; bot.frags++; broadcastEvent(GameEventType::PlayerKilled,WeaponId::AK47,bot.id,botTarget->id,botTarget->movement.position,-aim,EventFlagNone,true); std::cout<<"[kill] "<<bot.name<<" > "<<botTarget->name<<" [ak47]\n"; } }
            }
        }
    }
}


void DedicatedServer::sendNotification(ENetPeer* peer, NotificationType type, const std::string& text) {
    if (!peer) return;
    ServerNotificationPacket notification{};
    notification.notificationType = static_cast<std::uint8_t>(type);
    copyText(notification.text, text.c_str());
    ENetPacket* packet = enet_packet_create(&notification, sizeof(notification), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer, 0, packet);
}

void DedicatedServer::broadcastNotification(NotificationType type, const std::string& text) {
    for (auto& client : clients_) {
        if (!client.active || !client.welcomed || !client.peer) continue;
        sendNotification(client.peer, type, text);
    }
}

void DedicatedServer::sendServerInfo(ENetPeer* peer) {
    if (!peer) return;
    ServerInfoResponsePacket info{};
    copyText(info.serverName, "LegacyStrike - official DM");
    copyText(info.mapName, map_.name().c_str());
    copyText(info.gameMode, deathmatch_ ? "Deathmatch" : "Matchmaking");
    copyText(info.location, "Polska");
    int players = 0;
    for (const auto& client : clients_) if (client.active && client.welcomed) ++players;
    for (const auto& bot : bots_) if (bot.active) ++players;
    info.players = static_cast<std::uint8_t>((std::min)(players, kMaxPlayers));
    info.maxPlayers = static_cast<std::uint8_t>((std::min)(maxPlayers_, kMaxPlayers));
    ENetPacket* packet = enet_packet_create(&info, sizeof(info), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer, 0, packet);
}
void DedicatedServer::sendNotice(ENetPeer* peer, const std::string& text) {
    if (!peer) return;
    ServerNoticePacket notice{};
    copyText(notice.text, text.c_str());
    ENetPacket* packet = enet_packet_create(&notice, sizeof(notice), ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(peer, 0, packet);
}

double DedicatedServer::nowSeconds() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime_).count();
}

} 
