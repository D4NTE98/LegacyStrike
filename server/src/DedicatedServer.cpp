#include "DedicatedServer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <thread>
#include <glm/geometric.hpp>

namespace LegacyStrike {
namespace {

constexpr double kDeagleFireInterval = 0.225;
constexpr double kDeagleReloadTime = 2.20;
constexpr double kKnifeSlashInterval = 0.42;
constexpr double kKnifeStabInterval = 0.85;
constexpr double kRespawnDelay = 3.0;
constexpr int kDeagleBodyDamage = 54;
constexpr int kDeagleHeadDamage = 160;
constexpr int kKnifeSlashDamage = 35;
constexpr int kKnifeStabDamage = 65;

float clampPitch(float pitch) {
    return std::clamp(pitch, -89.0f, 89.0f);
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
    return WeaponId::Deagle;
}

} // namespace

DedicatedServer::~DedicatedServer() {
    stop();
}

bool DedicatedServer::start(std::uint16_t port, int maxPlayers, const std::string& mapFile) {
    maxPlayers_ = std::clamp(maxPlayers, 1, kMaxPlayers);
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
    running_ = true;
    std::cout << "[server] LegacyStrike dedicated server v0.2.0\n"
              << "[server] Map: " << map_.name() << '\n'
              << "[server] Port: " << port << '\n'
              << "[server] Slots: " << maxPlayers_ << '\n';
    return true;
}

void DedicatedServer::run() {
    constexpr double tickStep = 1.0 / 64.0;
    double previous = nowSeconds();
    double accumulator = 0.0;
    double snapshotAccumulator = 0.0;

    while (running_) {
        serviceNetwork();

        const double current = nowSeconds();
        double frame = current - previous;
        previous = current;
        frame = std::clamp(frame, 0.0, 0.1);
        accumulator += frame;
        snapshotAccumulator += frame;

        while (accumulator >= tickStep) {
            tick(static_cast<float>(tickStep));
            accumulator -= tickStep;
        }

        if (snapshotAccumulator >= 1.0 / 20.0) {
            broadcastSnapshot();
            snapshotAccumulator = 0.0;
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
    for (int i = 0; i < maxPlayers_; ++i) {
        auto& slot = clients_[static_cast<size_t>(i)];
        if (slot.active) continue;

        slot = ClientSlot{};
        slot.active = true;
        slot.peer = peer;
        slot.id = static_cast<std::uint32_t>(i + 1);
        slot.team = (i % 2) + 1;
        slot.movement.position = map_.spawnFor(static_cast<size_t>(i), slot.team);
        slot.movement.grounded = map_.isGrounded(slot.movement.position);
        slot.lastInputTime = nowSeconds();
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
    *slot = ClientSlot{};
    peer->data = nullptr;
}

void DedicatedServer::handlePacket(ENetPeer* peer, const std::uint8_t* data, std::size_t size) {
    if (!data || size < sizeof(PacketType)) return;
    ClientSlot* slot = slotForPeer(peer);
    if (!slot) return;

    const auto type = *reinterpret_cast<const PacketType*>(data);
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
        copyText(welcome.mapName, map_.name().c_str());
        ENetPacket* packet = enet_packet_create(&welcome, sizeof(welcome), ENET_PACKET_FLAG_RELIABLE);
        enet_peer_send(peer, 0, packet);
        std::cout << "[server] " << slot->name << " joined as #" << slot->id << '\n';
    } else if (type == PacketType::ClientInput && size >= sizeof(ClientInputPacket) && slot->welcomed) {
        std::memcpy(&slot->input, data, sizeof(ClientInputPacket));
        slot->input.forward = std::clamp(slot->input.forward, -1.0f, 1.0f);
        slot->input.right = std::clamp(slot->input.right, -1.0f, 1.0f);
        slot->input.pitch = clampPitch(slot->input.pitch);
        slot->input.weapon = static_cast<std::uint8_t>(sanitizeWeapon(slot->input.weapon));
        slot->lastInputTime = nowSeconds();
    }
}

void DedicatedServer::tick(float dt) {
    ++serverTick_;
    const double now = nowSeconds();

    for (auto& client : clients_) {
        if (!client.active || !client.welcomed) continue;

        if (!client.alive) {
            if (now >= client.respawnTime) respawn(client);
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
        simulateMovement(client.movement, input, dt, map_);
        processWeapon(client, now);
    }
}

void DedicatedServer::processWeapon(ClientSlot& shooter, double now) {
    const WeaponId requested = sanitizeWeapon(shooter.input.weapon);
    if (requested != shooter.weapon) {
        shooter.weapon = requested;
        shooter.reloadFinish = 0.0;
        shooter.nextFireTime = (std::max)(shooter.nextFireTime, now + 0.18);
    }

    if (shooter.weapon == WeaponId::Deagle) {
        if (shooter.reloadFinish > 0.0 && now >= shooter.reloadFinish) {
            const int need = 7 - shooter.ammo;
            const int amount = (std::min)(need, shooter.reserveAmmo);
            shooter.ammo += amount;
            shooter.reserveAmmo -= amount;
            shooter.reloadFinish = 0.0;
        }

        if ((shooter.input.buttons & ButtonReload) != 0 && shooter.reloadFinish <= 0.0 && shooter.ammo < 7 && shooter.reserveAmmo > 0) {
            shooter.reloadFinish = now + kDeagleReloadTime;
        }

        if ((shooter.input.buttons & ButtonFire) == 0) return;
        if (shooter.reloadFinish > 0.0 || shooter.ammo <= 0 || now < shooter.nextFireTime) return;

        shooter.nextFireTime = now + kDeagleFireInterval;
        --shooter.ammo;
        fireDeagle(shooter);
        return;
    }

    const bool alt = (shooter.input.buttons & ButtonAltFire) != 0;
    const bool primary = (shooter.input.buttons & ButtonFire) != 0;
    if (!alt && !primary) return;
    if (now < shooter.nextFireTime) return;

    shooter.nextFireTime = now + (alt ? kKnifeStabInterval : kKnifeSlashInterval);
    fireKnife(shooter, alt);
}

void DedicatedServer::fireDeagle(ClientSlot& shooter) {
    const glm::vec3 origin = shooter.movement.position + glm::vec3(0.0f, 1.62f, 0.0f);
    const glm::vec3 dir = aimDirection(shooter.input.yaw, shooter.input.pitch);
    const float wallDistance = map_.raycastWorld(origin, dir, 250.0f);

    ClientSlot* bestTarget = nullptr;
    float bestDistance = wallDistance;
    bool headshot = false;

    for (auto& target : clients_) {
        if (!target.active || !target.welcomed || !target.alive || target.id == shooter.id) continue;

        float bodyT{};
        float headT{};
        const glm::vec3 body = target.movement.position + glm::vec3(0.0f, 0.95f, 0.0f);
        const glm::vec3 head = target.movement.position + glm::vec3(0.0f, 1.62f, 0.0f);
        const bool bodyHit = raySphere(origin, dir, body, 0.44f, bodyT);
        const bool headHit = raySphere(origin, dir, head, 0.23f, headT);

        if (headHit && headT < bestDistance) {
            bestDistance = headT;
            bestTarget = &target;
            headshot = true;
        }
        if (bodyHit && bodyT < bestDistance) {
            bestDistance = bodyT;
            bestTarget = &target;
            headshot = false;
        }
    }

    if (bestTarget) damageTarget(shooter, *bestTarget, headshot ? kDeagleHeadDamage : kDeagleBodyDamage, headshot);
}

void DedicatedServer::fireKnife(ClientSlot& shooter, bool altFire) {
    const glm::vec3 origin = shooter.movement.position + glm::vec3(0.0f, 1.30f, 0.0f);
    const glm::vec3 dir = aimDirection(shooter.input.yaw, shooter.input.pitch * 0.35f);
    const float range = altFire ? 1.55f : 1.85f;
    const float wallDistance = map_.raycastWorld(origin, dir, range);

    ClientSlot* bestTarget = nullptr;
    float bestDistance = (std::min)(range, wallDistance);
    for (auto& target : clients_) {
        if (!target.active || !target.welcomed || !target.alive || target.id == shooter.id) continue;
        float t{};
        const glm::vec3 body = target.movement.position + glm::vec3(0.0f, 1.05f, 0.0f);
        if (raySphere(origin, dir, body, 0.52f, t) && t < bestDistance) {
            bestDistance = t;
            bestTarget = &target;
        }
    }

    if (bestTarget) damageTarget(shooter, *bestTarget, altFire ? kKnifeStabDamage : kKnifeSlashDamage, false);
}

void DedicatedServer::damageTarget(ClientSlot& shooter, ClientSlot& target, int damage, bool headshot) {
    target.health -= damage;
    if (target.health > 0) return;

    target.health = 0;
    target.alive = false;
    target.deaths++;
    target.respawnTime = nowSeconds() + kRespawnDelay;
    shooter.frags++;

    std::cout << "[server] " << shooter.name << " eliminated " << target.name
              << (headshot ? " [HEADSHOT]" : "") << '\n';
}

void DedicatedServer::respawn(ClientSlot& slot) {
    slot.alive = true;
    slot.health = 100;
    slot.ammo = 7;
    slot.reserveAmmo = 35;
    slot.weapon = WeaponId::Deagle;
    slot.reloadFinish = 0.0;
    slot.nextFireTime = 0.0;
    slot.movement = MovementState{};
    slot.movement.position = map_.spawnFor(static_cast<size_t>(slot.id - 1), slot.team);
    slot.movement.grounded = map_.isGrounded(slot.movement.position);
}

void DedicatedServer::broadcastSnapshot() {
    if (!host_) return;

    ServerSnapshotPacket snapshot{};
    snapshot.serverTick = serverTick_;

    for (const auto& client : clients_) {
        if (!client.active || !client.welcomed || snapshot.playerCount >= kMaxPlayers) continue;

        auto& out = snapshot.players[snapshot.playerCount++];
        out.id = client.id;
        copyText(out.name, client.name.c_str());
        out.position = {client.movement.position.x, client.movement.position.y, client.movement.position.z};
        out.velocity = {client.movement.velocity.x, client.movement.velocity.y, client.movement.velocity.z};
        out.yaw = client.input.yaw;
        out.pitch = client.input.pitch;
        out.health = static_cast<std::int16_t>(client.health);
        out.ammo = static_cast<std::int16_t>(client.ammo);
        out.reserveAmmo = static_cast<std::int16_t>(client.reserveAmmo);
        out.frags = static_cast<std::int16_t>(client.frags);
        out.deaths = static_cast<std::int16_t>(client.deaths);
        out.team = static_cast<std::uint8_t>(client.team);
        out.alive = client.alive ? 1 : 0;
        out.weapon = static_cast<std::uint8_t>(client.weapon);
    }

    const std::size_t packetSize = offsetof(ServerSnapshotPacket, players)
        + static_cast<std::size_t>(snapshot.playerCount) * sizeof(PlayerSnapshot);
    ENetPacket* packet = enet_packet_create(&snapshot, packetSize, 0);
    enet_host_broadcast(host_, 1, packet);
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

} // namespace LegacyStrike
