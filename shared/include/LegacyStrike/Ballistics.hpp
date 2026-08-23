/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Ballistics.hpp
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

#include "LegacyStrike/Protocol.hpp"
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <array>
#include <cstdint>

namespace LegacyStrike {

struct WeaponBallistics {
    float baseSpreadDegrees{0.65f};
    float moveSpreadDegrees{1.45f};
    float airSpreadDegrees{2.25f};
    float recoilPitchDegrees{2.10f};
    float recoilYawDegrees{0.65f};
};

struct Hitbox {
    glm::vec3 center{};
    glm::vec3 halfExtents{};
    float damageScale{1.0f};
    bool head{false};
};

[[nodiscard]] WeaponBallistics deagleBallistics();
[[nodiscard]] WeaponBallistics ak47Ballistics();
[[nodiscard]] WeaponBallistics weaponBallistics(WeaponId weapon);
[[nodiscard]] glm::vec2 deterministicSpread(std::uint32_t seed, float radiusDegrees);
[[nodiscard]] glm::vec2 deterministicRecoil(std::uint32_t seed, int recoilIndex);
[[nodiscard]] glm::vec2 deterministicRecoil(WeaponId weapon, std::uint32_t seed, int recoilIndex, float stanceScale = 1.0f);
[[nodiscard]] float spreadForState(WeaponId weapon, bool grounded, bool ducked, float horizontalSpeed);
[[nodiscard]] float recoilStanceScale(bool grounded, bool ducked);
[[nodiscard]] glm::vec3 applySpreadToAim(float yawDeg, float pitchDeg, const glm::vec2& spreadDegrees);
[[nodiscard]] std::array<Hitbox, 5> buildPlayerHitboxes(const glm::vec3& feet, bool ducked);
[[nodiscard]] bool rayAabb(const glm::vec3& origin, const glm::vec3& direction,
                           const glm::vec3& center, const glm::vec3& halfExtents, float& distance);

} 
