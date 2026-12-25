/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Movement.cpp
    Module: shared / src

    Dependencies:
    - GLM
    - LegacyStrike Shared Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "LegacyStrike/Movement.hpp"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>

namespace LegacyStrike {
namespace {
constexpr float kDegToRad = 0.01745329251994329577f;
constexpr float kEps = 0.00001f;

float hspeed(const glm::vec3& v) {
    return std::sqrt(v.x * v.x + v.z * v.z);
}

void friction(MovementState& st, float dt, const MovementConfig& c, bool suppress) {
    if (suppress) return;
    const float speed = hspeed(st.velocity);
    if (speed < kEps) {
        st.velocity.x = st.velocity.z = 0.0f;
        return;
    }
    const float control = (std::max)(speed, c.svStopSpeed);
    const float newSpeed = (std::max)(0.0f, speed - control * c.svFriction * dt);
    if (newSpeed != speed) {
        const float scale = newSpeed / speed;
        st.velocity.x *= scale;
        st.velocity.z *= scale;
    }
}

void accelerate(MovementState& st, const glm::vec3& dir, float wishSpeed, float accel, float dt) {
    if (wishSpeed <= 0.0f) return;
    const float currentSpeed = glm::dot(st.velocity, dir);
    const float addSpeed = wishSpeed - currentSpeed;
    if (addSpeed <= 0.0f) return;
    st.velocity += dir * (std::min)(addSpeed, accel * dt * wishSpeed);
}

void airAccelerate(MovementState& st, const glm::vec3& dir, float wishSpeed, float dt, const MovementConfig& c) {
    if (wishSpeed <= 0.0f) return;
    const float wishSpd = (std::min)(wishSpeed, c.airWishSpeedCap);
    const float currentSpeed = glm::dot(st.velocity, dir);
    const float addSpeed = wishSpd - currentSpeed;
    if (addSpeed <= 0.0f) return;
    st.velocity += dir * (std::min)(addSpeed, c.svAirAccelerate * wishSpeed * dt);
}

void buildWish(const MovementInput& input, const MovementConfig& c, glm::vec3& dir, float& speed) {
    const float yaw = input.yaw * kDegToRad;
    const glm::vec3 forward(std::sin(yaw), 0.0f, -std::cos(yaw));
    const glm::vec3 right(std::cos(yaw), 0.0f, std::sin(yaw));

    glm::vec3 wishVelocity =
        forward * (input.forward * c.svMaxSpeed) +
        right * (input.right * c.svMaxSpeed);
    wishVelocity.y = 0.0f;
    speed = glm::length(wishVelocity);

    if (speed > c.svMaxSpeed) {
        wishVelocity *= c.svMaxSpeed / speed;
        speed = c.svMaxSpeed;
    }

    if (speed > kEps) {
        dir = wishVelocity / speed;
    } else {
        dir = glm::vec3(0.0f);
        speed = 0.0f;
    }
}

void groundStrafeImpulse(MovementState& st, const MovementInput& input,
                         const glm::vec3& wishDir, float wishSpeed,
                         const MovementConfig& c) {
    if (!st.grounded || wishSpeed <= 0.0f || std::abs(input.right) < 0.20f) return;

    const float current = hspeed(st.velocity);
    if (current >= c.groundStrafeMaxSpeed) return;

    const float chainScale = 1.0f + (std::min)(st.groundStrafeChain, 8) * 0.035f;
    const float impulse = (std::min)(c.groundStrafeImpulse * chainScale,
                                     c.groundStrafeMaxSpeed - current);
    st.velocity += wishDir * impulse;
}

bool tryHorizontal(MovementState& st, const glm::vec3& delta, const Map& map, const MovementConfig& c) {
    const glm::vec3 start = st.position;
    const glm::vec3 target = start + delta;
    glm::vec3 reached = map.tracePlayerMove(start, target);
    if (glm::length(reached - target) < 0.0025f) {
        st.position = reached;
        return true;
    }

    const glm::vec3 upTarget = start + glm::vec3(0.0f, c.stepHeight, 0.0f);
    const glm::vec3 up = map.tracePlayerMove(start, upTarget);
    if (!st.grounded || up.y - start.y < 0.02f) {
        st.position = reached;
        return false;
    }

    const glm::vec3 across = map.tracePlayerMove(up, up + delta);
    const glm::vec3 down = map.tracePlayerMove(
        across, across - glm::vec3(0.0f, c.stepHeight + 0.08f, 0.0f));

    const float acrossErr = std::hypot(across.x - target.x, across.z - target.z);
    const float reachedErr = std::hypot(reached.x - target.x, reached.z - target.z);
    if (acrossErr + 0.001f < reachedErr && down.y <= start.y + c.stepHeight + 0.01f && map.isGrounded(down, 0.06f)) {
        st.position = down;
        return true;
    }

    st.position = reached;
    return false;
}

void move(MovementState& st, float dt, const Map& map, const MovementConfig& c) {
    const glm::vec3 horizontal(st.velocity.x * dt, 0.0f, st.velocity.z * dt);
    const glm::vec3 start = st.position;
    if (!tryHorizontal(st, horizontal, map, c)) {
        glm::vec3 p = map.tracePlayerMove(
            st.position, st.position + glm::vec3(horizontal.x - (st.position.x - start.x), 0.0f, 0.0f));
        st.position = p;
        p = map.tracePlayerMove(
            st.position, st.position + glm::vec3(0.0f, 0.0f, horizontal.z - (st.position.z - start.z)));
        st.position = p;
    }

    const float before = st.position.y;
    const float dy = st.velocity.y * dt;
    const glm::vec3 reached = map.tracePlayerMove(
        st.position, st.position + glm::vec3(0.0f, dy, 0.0f));
    st.position = reached;

    const bool hit = std::abs((st.position.y - before) - dy) > 0.0005f;
    if (hit) {
        if (dy < 0.0f) st.grounded = true;
        st.velocity.y = 0.0f;
    } else if (st.velocity.y <= 0.0f) {
        st.grounded = map.isGrounded(st.position);
    }
}
}

void simulateMovement(MovementState& st, const MovementInput& in, float dt,
                      const Map& map, const MovementConfig& c) {
    dt = (std::clamp)(dt, 0.0f, 0.025f);
    if (st.velocity.y <= 0.01f) st.grounded = map.isGrounded(st.position);
    const bool wasGrounded = st.grounded;

    glm::vec3 wishDir{};
    float wishSpeed = 0.0f;
    buildWish(in, c, wishDir, wishSpeed);

    bool effectiveDuck = in.duck;
    bool duckTransitionPulse = false;

    if (c.legacyGroundStrafe && in.autoGroundStrafe && st.grounded) {
        st.groundStrafeTimer += dt;
        if (st.groundStrafeTimer >= c.groundStrafeCadence) {
            st.groundStrafeTimer = std::fmod(st.groundStrafeTimer, c.groundStrafeCadence);
            st.groundStrafePhase = st.groundStrafePhase < 0.5f ? 1.0f : 0.0f;
            duckTransitionPulse = true;
            ++st.groundStrafeChain;
        }
        effectiveDuck = st.groundStrafePhase > 0.5f;
    } else {
        st.groundStrafeTimer = 0.0f;
        st.groundStrafePhase = in.duck ? 1.0f : 0.0f;

        if (st.grounded && in.duck != st.previousDuckInput) {
            duckTransitionPulse = true;
            ++st.groundStrafeChain;
        } else if (!st.grounded || std::abs(in.right) < 0.20f) {
            st.groundStrafeChain = (std::max)(0, st.groundStrafeChain - 1);
        }
    }
    st.previousDuckInput = in.duck;

    const float targetDuck = effectiveDuck ? 1.0f : 0.0f;
    const float duckStep = c.duckTransitionSpeed * dt;
    st.duckAmount += (std::clamp)(targetDuck - st.duckAmount, -duckStep, duckStep);
    st.ducked = st.duckAmount > 0.55f;

    if (st.ducked && st.grounded) wishSpeed *= c.duckSpeedScale;

    const bool suppressFriction =
        c.legacyGroundStrafe && st.grounded && (duckTransitionPulse || (st.duckAmount > 0.05f && st.duckAmount < 0.95f));

    const bool jumpNow = st.grounded && in.jump && (c.autoBunnyHop || !st.previousJumpInput);
    if (st.grounded) {
        if (!jumpNow) friction(st, dt, c, suppressFriction);
        accelerate(st, wishDir, wishSpeed, c.svAccelerate, dt);
        if (c.legacyGroundStrafe && duckTransitionPulse) {
            groundStrafeImpulse(st, in, wishDir, wishSpeed, c);
        }

        if (jumpNow) {
            st.velocity.y = c.jumpVelocity;
            st.grounded = false;
        }
    } else {
        airAccelerate(st, wishDir, wishSpeed, dt, c);
    }

    st.previousJumpInput = in.jump;
    st.velocity.y -= c.svGravity * dt;
    move(st, dt, map, c);

    
    
    if (wasGrounded && !in.jump && !st.grounded && st.velocity.y <= 0.0f) {
        const glm::vec3 start = st.position;
        const glm::vec3 down = map.tracePlayerMove(start, start - glm::vec3(0.0f, c.stepHeight * 0.70f, 0.0f));
        if (down.y < start.y - 0.001f && map.isGrounded(down, 0.04f)) {
            st.position = down; st.grounded = true; st.velocity.y = 0.0f;
        }
    }
}

} 
