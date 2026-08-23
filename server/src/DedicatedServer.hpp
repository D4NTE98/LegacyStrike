#pragma once

#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Movement.hpp"
#include "LegacyStrike/Protocol.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <enet/enet.h>
#include <string>

namespace LegacyStrike {

class DedicatedServer {
public:
    DedicatedServer() = default;
    ~DedicatedServer();

    bool start(std::uint16_t port, int maxPlayers, const std::string& mapFile);
    void run();
    void stop();

private:
    struct ClientSlot {
        bool active{false};
        bool welcomed{false};
        ENetPeer* peer{nullptr};
        std::uint32_t id{};
        std::string name{"Player"};
        int team{1};

        MovementState movement{};
        ClientInputPacket input{};
        int health{100};
        int ammo{7};
        int reserveAmmo{35};
        WeaponId weapon{WeaponId::Deagle};
        int frags{0};
        int deaths{0};
        bool alive{true};
        double nextFireTime{0.0};
        double reloadFinish{0.0};
        double respawnTime{0.0};
        double lastInputTime{0.0};
    };

    void serviceNetwork();
    void handlePacket(ENetPeer* peer, const std::uint8_t* data, std::size_t size);
    ClientSlot* slotForPeer(ENetPeer* peer);
    ClientSlot* allocateSlot(ENetPeer* peer);
    void releaseSlot(ENetPeer* peer);
    void tick(float dt);
    void processWeapon(ClientSlot& shooter, double now);
    void fireDeagle(ClientSlot& shooter);
    void fireKnife(ClientSlot& shooter, bool altFire);
    void damageTarget(ClientSlot& shooter, ClientSlot& target, int damage, bool headshot);
    void respawn(ClientSlot& slot);
    void broadcastSnapshot();
    void sendNotice(ENetPeer* peer, const std::string& text);
    double nowSeconds() const;

    ENetHost* host_{nullptr};
    std::array<ClientSlot, kMaxPlayers> clients_{};
    Map map_{};
    std::string mapFile_{};
    int maxPlayers_{16};
    bool running_{false};
    std::uint32_t serverTick_{0};
    std::chrono::steady_clock::time_point startTime_{};
};

} // namespace LegacyStrike
