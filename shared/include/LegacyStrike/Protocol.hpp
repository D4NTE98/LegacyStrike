/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Protocol.hpp
    Module: shared / include / LegacyStrike

    Dependencies:
    - GLM
    - LegacyStrike Shared Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace LegacyStrike {

constexpr std::uint32_t kProtocolVersion = 10;
constexpr std::uint16_t kDefaultPort = 27015;
constexpr std::uint16_t kServerTickRate = 128;
constexpr std::uint16_t kSnapshotRate = 64;
constexpr std::uint32_t kDefaultMatchDurationMs = 10u * 60u * 1000u;
constexpr std::uint32_t kRoundDurationMs = 150u * 1000u;
constexpr std::uint32_t kRoundRestartDelayMs = 3000u;
constexpr std::uint32_t kMatchRestartDelayMs = 5000u;
constexpr std::uint32_t kBuyDurationMs = 30u * 1000u;
constexpr std::uint8_t kRoundsPerMatch = 16;
constexpr std::uint8_t kSideSwapAfterRound = 8;
constexpr int kStartingMoney = 800;
constexpr int kMaxMoney = 16000;
constexpr int kMaxPlayers = 32;
constexpr int kPlayerNameLength = 24;
constexpr int kMapNameLength = 32;
constexpr int kChatTextLength = 128;
constexpr int kConsoleTextLength = 192;
constexpr int kServerNameLength = 64;
constexpr int kGameModeLength = 32;
constexpr int kLocationLength = 32;
constexpr int kNotificationTextLength = 160;

constexpr const char* kGameName = "LegacyStrike";
constexpr const char* kGameVersion = "0.4.0";

constexpr int kDeaglePrice = 700;
constexpr int kAk47Price = 2600;
constexpr int kDeagleAmmoPrice = 40;
constexpr int kAk47AmmoPrice = 80;
constexpr int kKillReward = 450;
constexpr int kHeadshotReward = 500;

enum class WeaponId : std::uint8_t {
    Knife = 1,
    Deagle = 2,
    AK47 = 3
};

enum class ChatScope : std::uint8_t {
    Team = 1,
    Global = 2
};

enum class MatchPhase : std::uint8_t {
    Running = 0,
    RoundRestarting = 1,
    MatchRestarting = 2
};

enum class BuyItemType : std::uint8_t {
    Weapon = 1,
    Ammo = 2
};

enum class NotificationType : std::uint8_t {
    Info = 0,
    Success = 1,
    Warning = 2,
    Economy = 3,
    PlayerJoin = 4,
    PlayerLeave = 5,
    Bomb = 6
};

enum class GameEventType : std::uint8_t {
    WeaponFire = 1,
    ReloadStart,
    ReloadEnd,
    KnifeSwing,
    BulletImpact,
    BloodImpact,
    PlayerKilled,
    MatchRestart,
    RoundStart,
    RoundEnd,
    BombPlanted,
    BombDefused
};

enum GameEventFlags : std::uint8_t {
    EventFlagNone = 0,
    EventFlagHeadshot = 1u << 0u,
    EventFlagAltFire = 1u << 1u
};

enum class PacketType : std::uint8_t {
    ClientHello = 1,
    ServerWelcome,
    ClientInput,
    ServerSnapshot,
    ServerNotice,
    ClientChat,
    ServerChat,
    ServerGameEvent,
    ClientConsoleCommand,
    ServerConsoleOutput,
    ClientTeamSelect,
    ClientBuyRequest,
    ClientServerQuery,
    ServerInfoResponse,
    ServerNotification
};

enum InputButtons : std::uint16_t {
    ButtonJump = 1u << 0u,
    ButtonFire = 1u << 1u,
    ButtonReload = 1u << 2u,
    ButtonAltFire = 1u << 3u,
    ButtonDuck = 1u << 4u,
    ButtonDevAutoGroundStrafe = 1u << 5u,
    ButtonAutoBhop = 1u << 6u
};

#pragma pack(push, 1)

struct Vec3Net {
    float x{};
    float y{};
    float z{};
};

struct ClientHelloPacket {
    PacketType type{PacketType::ClientHello};
    std::uint32_t protocol{kProtocolVersion};
    char name[kPlayerNameLength]{};
};

struct ClientServerQueryPacket {
    PacketType type{PacketType::ClientServerQuery};
    std::uint32_t protocol{kProtocolVersion};
};

struct ServerInfoResponsePacket {
    PacketType type{PacketType::ServerInfoResponse};
    std::uint32_t protocol{kProtocolVersion};
    char serverName[kServerNameLength]{};
    char mapName[kMapNameLength]{};
    char gameMode[kGameModeLength]{};
    char location[kLocationLength]{};
    std::uint8_t players{};
    std::uint8_t maxPlayers{};
};

struct ServerWelcomePacket {
    PacketType type{PacketType::ServerWelcome};
    std::uint32_t protocol{kProtocolVersion};
    std::uint32_t playerId{};
    std::uint16_t tickRate{kServerTickRate};
    std::uint16_t snapshotRate{kSnapshotRate};
    char mapName[kMapNameLength]{};
};

struct ClientInputPacket {
    PacketType type{PacketType::ClientInput};
    std::uint32_t sequence{};
    float forward{};
    float right{};
    float yaw{};
    float pitch{};
    std::uint16_t buttons{};
    std::uint8_t weapon{static_cast<std::uint8_t>(WeaponId::Deagle)};
    std::uint32_t shotSeed{};
};

struct ClientChatPacket {
    PacketType type{PacketType::ClientChat};
    std::uint8_t scope{static_cast<std::uint8_t>(ChatScope::Global)};
    char text[kChatTextLength]{};
};

struct ClientTeamSelectPacket {
    PacketType type{PacketType::ClientTeamSelect};
    std::uint8_t team{1};
};

struct ClientBuyRequestPacket {
    PacketType type{PacketType::ClientBuyRequest};
    std::uint8_t itemType{static_cast<std::uint8_t>(BuyItemType::Weapon)};
    std::uint8_t weapon{static_cast<std::uint8_t>(WeaponId::Deagle)};
};

struct ClientConsoleCommandPacket {
    PacketType type{PacketType::ClientConsoleCommand};
    char command[kConsoleTextLength]{};
};

struct ServerConsoleOutputPacket {
    PacketType type{PacketType::ServerConsoleOutput};
    char text[kConsoleTextLength]{};
};

struct ServerNotificationPacket {
    PacketType type{PacketType::ServerNotification};
    std::uint8_t notificationType{static_cast<std::uint8_t>(NotificationType::Info)};
    char text[kNotificationTextLength]{};
};

struct ServerChatPacket {
    PacketType type{PacketType::ServerChat};
    std::uint32_t playerId{};
    std::uint8_t scope{static_cast<std::uint8_t>(ChatScope::Global)};
    char playerName[kPlayerNameLength]{};
    char text[kChatTextLength]{};
};

struct PlayerSnapshot {
    std::uint32_t id{};
    char name[kPlayerNameLength]{};
    Vec3Net position{};
    Vec3Net velocity{};
    float yaw{};
    float pitch{};
    std::uint32_t lastProcessedInput{};
    std::int16_t health{100};
    std::int16_t armor{0};
    std::int16_t ammo{7};
    std::int16_t reserveAmmo{0};
    std::int16_t frags{};
    std::int16_t deaths{};
    std::int32_t money{kStartingMoney};
    std::uint32_t buyTimeRemainingMs{};
    std::uint16_t ping{};
    std::uint8_t team{};
    std::uint8_t alive{};
    std::uint8_t ownedWeapons{0};
    std::uint8_t weapon{static_cast<std::uint8_t>(WeaponId::Deagle)};
    std::uint8_t ducked{};
};

struct ServerSnapshotPacket {
    PacketType type{PacketType::ServerSnapshot};
    std::uint32_t serverTick{};
    std::uint32_t matchNumber{1};
    std::uint32_t matchTimeRemainingMs{kDefaultMatchDurationMs};
    std::uint32_t roundTimeRemainingMs{kRoundDurationMs};
    std::uint32_t buyTimeRemainingMs{kBuyDurationMs};
    std::uint8_t matchPhase{static_cast<std::uint8_t>(MatchPhase::Running)};
    std::uint8_t roundNumber{1};
    std::uint8_t ctScore{};
    std::uint8_t tScore{};
    std::uint8_t playerCount{};
    PlayerSnapshot players[kMaxPlayers]{};
};

struct ServerNoticePacket {
    PacketType type{PacketType::ServerNotice};
    char text[128]{};
};

struct ServerGameEventPacket {
    PacketType type{PacketType::ServerGameEvent};
    std::uint32_t serial{};
    std::uint8_t eventType{static_cast<std::uint8_t>(GameEventType::WeaponFire)};
    std::uint8_t weapon{static_cast<std::uint8_t>(WeaponId::Deagle)};
    std::uint8_t flags{EventFlagNone};
    std::uint32_t actorId{};
    std::uint32_t targetId{};
    Vec3Net position{};
    Vec3Net normal{};
};

#pragma pack(pop)

inline std::size_t boundedLength(const char* text, std::size_t maxLength) {
    if (!text) return 0;
    std::size_t length = 0;
    while (length < maxLength && text[length] != '\0') ++length;
    return length;
}

template <std::size_t N>
inline void copyText(char (&dst)[N], const char* src) {
    std::memset(dst, 0, N);
    if (!src) return;
#if defined(_MSC_VER)
    strncpy_s(dst, N, src, N - 1);
#else
    std::strncpy(dst, src, N - 1);
#endif
}

inline Vec3Net toNetVec(float x, float y, float z) {
    return Vec3Net{x, y, z};
}

} 
