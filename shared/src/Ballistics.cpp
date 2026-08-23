/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Ballistics.cpp
    Module: shared / src

    Dependencies:
    - GLM
    - LegacyStrike Shared Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "LegacyStrike/Ballistics.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <glm/geometric.hpp>

namespace LegacyStrike {
namespace {
constexpr float kDegToRad = 0.01745329251994329577f;

std::uint32_t xorshift(std::uint32_t& x) {
    if (x == 0) x = 0xA341316Cu;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x;
}
float unit(std::uint32_t& x) { return static_cast<float>(xorshift(x) & 0x00FFFFFFu) / static_cast<float>(0x01000000u); }
}

WeaponBallistics deagleBallistics() { return {}; }

WeaponBallistics ak47Ballistics() {
    WeaponBallistics cfg{};
    cfg.baseSpreadDegrees = 0.28f;
    cfg.moveSpreadDegrees = 1.35f;
    cfg.airSpreadDegrees = 3.20f;
    cfg.recoilPitchDegrees = 1.30f;
    cfg.recoilYawDegrees = 0.72f;
    return cfg;
}

WeaponBallistics weaponBallistics(WeaponId weapon) {
    return weapon == WeaponId::AK47 ? ak47Ballistics() : deagleBallistics();
}

glm::vec2 deterministicSpread(std::uint32_t seed, float radiusDegrees) {
    std::uint32_t s = seed ^ 0x9E3779B9u;
    
    const float x = (unit(s)-0.5f) + (unit(s)-0.5f);
    const float y = (unit(s)-0.5f) + (unit(s)-0.5f);
    return glm::vec2(x * radiusDegrees, y * radiusDegrees);
}

glm::vec2 deterministicRecoil(std::uint32_t seed, int recoilIndex) {
    return deterministicRecoil(WeaponId::Deagle, seed, recoilIndex, 1.0f);
}

glm::vec2 deterministicRecoil(WeaponId weapon, std::uint32_t seed, int recoilIndex, float stanceScale) {
    const auto cfg = weaponBallistics(weapon);
    if (weapon == WeaponId::AK47) {
        static const glm::vec2 pattern[] = {
            {0.00f,1.00f},{0.10f,1.10f},{-0.08f,1.18f},{0.18f,1.24f},{-0.20f,1.30f},
            {0.30f,1.34f},{-0.28f,1.38f},{0.38f,1.42f},{-0.35f,1.45f},{0.42f,1.47f},
            {-0.40f,1.49f},{0.46f,1.50f},{-0.44f,1.51f},{0.40f,1.48f},{-0.36f,1.44f},
            {0.31f,1.40f},{-0.28f,1.36f},{0.24f,1.32f},{-0.20f,1.28f},{0.17f,1.24f}
        };
        const auto& pt = pattern[(std::min)(recoilIndex, static_cast<int>(std::size(pattern))-1)];
        std::uint32_t r = seed ^ (0x85EBCA6Bu + static_cast<std::uint32_t>(recoilIndex * 747796405u));
        const float jitter = (unit(r) * 2.0f - 1.0f) * 0.08f;
        return glm::vec2((pt.x + jitter) * cfg.recoilYawDegrees * stanceScale, pt.y * cfg.recoilPitchDegrees * stanceScale);
    }
    std::uint32_t r = seed ^ (0x85EBCA6Bu + static_cast<std::uint32_t>(recoilIndex * 747796405u));
    const float side = (unit(r) * 2.0f - 1.0f) * cfg.recoilYawDegrees;
    const float growth = 1.0f + (std::min)(recoilIndex, 4) * 0.08f;
    return glm::vec2(side * stanceScale, cfg.recoilPitchDegrees * growth * stanceScale);
}

float recoilStanceScale(bool grounded, bool ducked) {
    if (!grounded) return 1.65f;
    if (ducked) return 0.62f;
    return 1.0f;
}

float spreadForState(WeaponId weapon, bool grounded, bool ducked, float horizontalSpeed) {
    const auto cfg = weaponBallistics(weapon);
    if (!grounded) return cfg.airSpreadDegrees * 1.20f;
    if (ducked) return cfg.baseSpreadDegrees * 0.62f;
    if (horizontalSpeed > 2.2f) return cfg.moveSpreadDegrees;
    return cfg.baseSpreadDegrees;
}

glm::vec3 applySpreadToAim(float yawDeg, float pitchDeg, const glm::vec2& spreadDegrees) {
    const float yaw = (yawDeg + spreadDegrees.x) * kDegToRad;
    const float pitch = ((std::clamp)(pitchDeg + spreadDegrees.y, -89.0f, 89.0f)) * kDegToRad;
    glm::vec3 d(std::sin(yaw)*std::cos(pitch), std::sin(pitch), -std::cos(yaw)*std::cos(pitch));
    return glm::normalize(d);
}

std::array<Hitbox, 5> buildPlayerHitboxes(const glm::vec3& feet, bool ducked) {
    const float k = ducked ? 0.72f : 1.0f;
    return {{
        {feet + glm::vec3(0, 1.62f*k, 0), glm::vec3(0.22f,0.20f,0.22f), 4.0f, true},
        {feet + glm::vec3(0, 1.28f*k, 0), glm::vec3(0.34f,0.25f,0.25f), 1.0f, false},
        {feet + glm::vec3(0, 0.98f*k, 0), glm::vec3(0.32f,0.20f,0.24f), 1.25f, false},
        {feet + glm::vec3(-0.18f,0.48f*k,0), glm::vec3(0.15f,0.42f*k,0.18f), 0.75f, false},
        {feet + glm::vec3( 0.18f,0.48f*k,0), glm::vec3(0.15f,0.42f*k,0.18f), 0.75f, false}
    }};
}

bool rayAabb(const glm::vec3& o,const glm::vec3& d,const glm::vec3& c,const glm::vec3& e,float& dist){
    float tmin=0.0f,tmax=1000000.0f;
    for(int i=0;i<3;++i){
        const float lo=c[i]-e[i], hi=c[i]+e[i];
        if(std::abs(d[i])<1e-6f){ if(o[i]<lo||o[i]>hi)return false; continue; }
        float a=(lo-o[i])/d[i], b=(hi-o[i])/d[i]; if(a>b)std::swap(a,b);
        tmin=(std::max)(tmin,a); tmax=(std::min)(tmax,b); if(tmin>tmax)return false;
    }
    dist=tmin; return tmax>=0.0f;
}

} 
