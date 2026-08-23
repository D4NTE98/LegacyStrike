/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: EffectsSystem.hpp
    Module: client / src / effects

    Dependencies:
    - GLM
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include <glm/vec3.hpp>
#include <cstddef>
#include <random>
#include <vector>

namespace LegacyStrike {

struct BulletDecal {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float size{0.035f};
    float age{0.0f};
};

struct BloodParticle {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float age{0.0f};
    float lifetime{0.65f};
    float size{3.0f};
};

class EffectsSystem {
public:
    void clear();
    void update(float dt);
    void addBulletImpact(const glm::vec3& position, const glm::vec3& normal);
    void addBloodImpact(const glm::vec3& position, const glm::vec3& hitNormal);

    [[nodiscard]] const std::vector<BulletDecal>& bulletDecals() const { return bulletDecals_; }
    [[nodiscard]] const std::vector<BloodParticle>& bloodParticles() const { return bloodParticles_; }
    [[nodiscard]] std::size_t decalCount() const { return bulletDecals_.size(); }
    [[nodiscard]] std::size_t particleCount() const { return bloodParticles_.size(); }

private:
    std::vector<BulletDecal> bulletDecals_;
    std::vector<BloodParticle> bloodParticles_;
    std::mt19937 rng_{0x1E6A9C3u};
};

} 
