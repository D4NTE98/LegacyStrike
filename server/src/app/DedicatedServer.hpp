/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: DedicatedServer.hpp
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

#pragma once

#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Movement.hpp"
#include "LegacyStrike/Ballistics.hpp"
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

    bool start(std::uint16_t port, int maxPlayers, const std::string& mapFile, bool deathmatch = false, int botCount = 0);
    void run();
    void stop();

private:
    struct ClientSlot {
        bool active{false};
        bool welcomed{false};
        ENetPeer* peer{nullptr};
        std::uint32_t id{};
        std::string name{"Player"};
        int team{0};
        int money{kStartingMoney};
        bool hasKnife{true};
        bool hasDeagle{true};
        bool hasAk47{false};

        MovementState movement{};
        ClientInputPacket input{};
        std::uint16_t previousButtons{};
        std::uint32_t lastProcessedInput{};
        int health{100};
        int armor{0};
        int ammo{7};
        int reserveAmmo{0};
        int deagleAmmo{7};
        int deagleReserve{0};
        int akAmmo{30};
        int akReserve{90};
        WeaponId weapon{WeaponId::Deagle};
        int frags{0};
        int deaths{0};
        bool alive{false};
        double nextFireTime{0.0};
        double reloadFinish{0.0};
        double respawnTime{0.0};
        double spawnProtectedUntil{0.0};
        double lastInputTime{0.0};
        double joinedTime{0.0};
        double buyUntilTime{0.0};
        int recoilIndex{0};
        double lastShotTime{0.0};
    };


    struct BotSlot {
        bool active{false};
        std::uint32_t id{};
        std::string name{"Bot"};
        int team{1};
        MovementState movement{};
        float yaw{};
        float pitch{};
        int health{100};
        int armor{};
        int frags{};
        int deaths{};
        bool alive{true};
        WeaponId weapon{WeaponId::AK47};
        int ammo{30};
        int reserveAmmo{90};
        double nextFireTime{};
        double nextRoamTime{};
        float roamYaw{};
        double respawnTime{};
        double spawnProtectedUntil{0.0};
    };

    void serviceNetwork();
    void handlePacket(ENetPeer* peer, const std::uint8_t* data, std::size_t size);
    void handleChat(ClientSlot& sender, const ClientChatPacket& chat);
    void handleConsoleCommand(ClientSlot& sender, const ClientConsoleCommandPacket& command);
    void sendConsoleOutput(ENetPeer* peer, const std::string& text);
    ClientSlot* slotForPeer(ENetPeer* peer);
    ClientSlot* allocateSlot(ENetPeer* peer);
    void releaseSlot(ENetPeer* peer);

    void tick(float dt);
    void updateMatch(double now);
    void finishRound(int winnerTeam, double now);
    void startNextRound(double now);
    void beginMatchRestart(double now);
    void resetMatch(double now);
    void swapSides();
    void processWeapon(ClientSlot& shooter, double now, std::uint16_t pressedButtons);
    void fireDeagle(ClientSlot& shooter);
    void fireAk47(ClientSlot& shooter);
    void fireHitscan(ClientSlot& shooter, WeaponId weapon, int bodyDamage);
    void fireKnife(ClientSlot& shooter, bool altFire);
    void damageTarget(ClientSlot& shooter, ClientSlot& target, int damage, bool headshot, const glm::vec3& hitPosition, const glm::vec3& hitNormal);
    void respawn(ClientSlot& slot, bool resetScore = false);
    void tickBots(float dt, double now);
    BotSlot* addBot(int team);
    bool removeBot(int team);
    void respawnBot(BotSlot& bot);
    void damageBot(ClientSlot& shooter, BotSlot& target, int damage, bool headshot, const glm::vec3& hitPosition, const glm::vec3& hitNormal);

    void broadcastSnapshot();
    void broadcastEvent(GameEventType type, WeaponId weapon, std::uint32_t actorId, std::uint32_t targetId,
                        const glm::vec3& position, const glm::vec3& normal, std::uint8_t flags = EventFlagNone,
                        bool reliable = false);
    void sendNotice(ENetPeer* peer, const std::string& text);
    void sendNotification(ENetPeer* peer, NotificationType type, const std::string& text);
    void broadcastNotification(NotificationType type, const std::string& text);
    void sendServerInfo(ENetPeer* peer);
    double nowSeconds() const;

    ENetHost* host_{nullptr};
    std::array<ClientSlot, kMaxPlayers> clients_{};
    std::array<BotSlot, kMaxPlayers> bots_{};
    bool botsAiEnabled_{true};
    bool deathmatch_{false};
    glm::vec3 randomSpawn();
    std::uint32_t nextBotId_{1001};
    Map map_{};
    std::string mapFile_{};
    int maxPlayers_{16};
    bool running_{false};
    std::uint32_t serverTick_{0};
    std::uint32_t eventSerial_{0};
    std::uint32_t matchNumber_{1};
    MatchPhase matchPhase_{MatchPhase::Running};
    double matchEndTime_{0.0};
    double matchRestartTime_{0.0};
    double roundEndTime_{0.0};
    double roundRestartTime_{0.0};
    double buyEndTime_{0.0};
    std::uint8_t roundNumber_{1};
    std::uint8_t ctScore_{0};
    std::uint8_t tScore_{0};
    std::chrono::steady_clock::time_point startTime_{};
};

} 
