/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Movement.hpp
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

#include "LegacyStrike/Map.hpp"
#include <glm/vec3.hpp>

namespace LegacyStrike {

struct MovementInput {
    float forward{};
    float right{};
    float yaw{};
    bool jump{};
    bool duck{};
    bool autoGroundStrafe{}; 
};

struct MovementState {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    bool grounded{true};
    bool ducked{false};
    float duckAmount{0.0f};
    float groundStrafePhase{0.0f};
    float groundStrafeTimer{0.0f};
    int groundStrafeChain{0};
    bool previousDuckInput{false};
    bool previousJumpInput{false};
};

struct MovementConfig {
    static constexpr float goldSrcUnitsPerWorldUnit = 34.0f;

    float svMaxSpeed{250.0f / goldSrcUnitsPerWorldUnit};
    float svAccelerate{10.0f};
    float svAirAccelerate{12.0f};
    float svFriction{4.0f};
    float svStopSpeed{75.0f / goldSrcUnitsPerWorldUnit};
    float svGravity{800.0f / goldSrcUnitsPerWorldUnit};
    float jumpVelocity{270.0f / goldSrcUnitsPerWorldUnit};
    float airWishSpeedCap{30.0f / goldSrcUnitsPerWorldUnit};
    float stepHeight{20.0f / goldSrcUnitsPerWorldUnit};
    float duckSpeedScale{0.34f};
    float duckTransitionSpeed{18.0f};
    float groundStrafeCadence{0.050f};
    float groundStrafeImpulse{7.5f / goldSrcUnitsPerWorldUnit};
    float groundStrafeMaxSpeed{430.0f / goldSrcUnitsPerWorldUnit};
    float groundStrafeChainDecay{0.30f};

    
    
    bool autoBunnyHop{false};
    bool legacyGroundStrafe{false};
};

void simulateMovement(MovementState& state, const MovementInput& input, float dt,
                      const Map& map, const MovementConfig& config = {});

} 
