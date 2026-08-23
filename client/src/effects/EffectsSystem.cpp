/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: EffectsSystem.cpp
    Module: client / src / effects

    Dependencies:
    - GLM
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "effects/EffectsSystem.hpp"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>

namespace LegacyStrike {

void EffectsSystem::clear() {
    bulletDecals_.clear();
    bloodParticles_.clear();
}

void EffectsSystem::update(float dt) {
    dt = (std::clamp)(dt, 0.0f, 0.05f);

    for (auto& decal : bulletDecals_) decal.age += dt;
    
    if (bulletDecals_.size() > 256) {
        bulletDecals_.erase(bulletDecals_.begin(), bulletDecals_.begin() + static_cast<std::ptrdiff_t>(bulletDecals_.size() - 256));
    }

    for (auto& particle : bloodParticles_) {
        particle.age += dt;
        particle.velocity.y -= 8.5f * dt;
        particle.position += particle.velocity * dt;
    }
    bloodParticles_.erase(
        std::remove_if(bloodParticles_.begin(), bloodParticles_.end(), [](const BloodParticle& p) {
            return p.age >= p.lifetime;
        }),
        bloodParticles_.end()
    );
}

void EffectsSystem::addBulletImpact(const glm::vec3& position, const glm::vec3& normal) {
    BulletDecal decal{};
    decal.position = position;
    decal.normal = glm::length(normal) > 0.0001f ? glm::normalize(normal) : glm::vec3(0.0f, 1.0f, 0.0f);
    std::uniform_real_distribution<float> sizeDist(0.028f, 0.045f);
    decal.size = sizeDist(rng_);
    bulletDecals_.push_back(decal);
    if (bulletDecals_.size() > 256) bulletDecals_.erase(bulletDecals_.begin());
}

void EffectsSystem::addBloodImpact(const glm::vec3& position, const glm::vec3& hitNormal) {
    const glm::vec3 n = glm::length(hitNormal) > 0.0001f ? glm::normalize(hitNormal) : glm::vec3(0.0f, 1.0f, 0.0f);
    std::uniform_real_distribution<float> side(-1.0f, 1.0f);
    std::uniform_real_distribution<float> speed(0.7f, 2.3f);
    std::uniform_real_distribution<float> life(0.38f, 0.85f);
    std::uniform_real_distribution<float> size(2.0f, 5.0f);

    for (int i = 0; i < 14; ++i) {
        glm::vec3 random(side(rng_), std::abs(side(rng_)) + 0.25f, side(rng_));
        if (glm::length(random) > 0.0001f) random = glm::normalize(random);
        BloodParticle p{};
        p.position = position + n * 0.02f;
        p.velocity = (random + n * 0.45f) * speed(rng_);
        p.lifetime = life(rng_);
        p.size = size(rng_);
        bloodParticles_.push_back(p);
    }
    if (bloodParticles_.size() > 512) {
        bloodParticles_.erase(bloodParticles_.begin(), bloodParticles_.begin() + static_cast<std::ptrdiff_t>(bloodParticles_.size() - 512));
    }
}

} 
