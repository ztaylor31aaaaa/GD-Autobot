#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>

#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "game_modes.hpp"

namespace gdautobot {

// Forward declaration for flipGravity (used in orb_physics)
inline void flipGravity(PlayerState& state);

// Orb physics calculations
namespace orb_physics {

// Activation range constants
constexpr float ORB_ACTIVATION_RANGE = 20.0f;
constexpr float DASH_ORB_DISTANCE = 30.0f;
constexpr float SPEED_BASE = 15.0f;

// Calculate jump velocity for orb
inline float calculateJumpVelocity(const PlayerState& state, OrbType orbType) {
    float baseHeight = physics_const::BASE_JUMP_HEIGHT[static_cast<int>(orbType)];
    float multiplier = state.getJumpMultiplier(orbType);
    float gravity = physics_const::BASE_GRAVITY * state.gravityMult;

    // v = sqrt(2 * g * h)
    float height = baseHeight * multiplier * state.sizeMult;
    return std::sqrt(2.0f * gravity * height);
}

// Apply orb effect to player state
inline bool applyOrb(PlayerState& state, OrbType orbType, bool holding) {
    state.lastOrbId = 0;  // Will be set by caller
    state.onRing = true;
    state.ringType = static_cast<int>(orbType) + 1;

    switch (orbType) {
        case OrbType::Yellow:
        case OrbType::Pink:
        case OrbType::Red: {
            // Normal jump orbs
            float vel = calculateJumpVelocity(state, orbType);
            if (state.upsideDown) vel = -vel;
            state.yVel = vel;
            state.onGround = false;
            state.wasOnGround = false;
            state.pressed = true;
            state.holding = holding;
            break;
        }
        case OrbType::Blue: {
            // Gravity flip orb (no jump)
            gdautobot::flipGravity(state);
            state.pressed = true;
            state.holding = holding;
            break;
        }
        case OrbType::Green: {
            // Gravity flip + low jump
            gdautobot::flipGravity(state);
            float vel = calculateJumpVelocity(state, OrbType::Pink);  // Low jump
            if (state.upsideDown) vel = -vel;
            state.yVel = vel;
            state.onGround = false;
            state.wasOnGround = false;
            state.pressed = true;
            state.holding = holding;
            break;
        }
        case OrbType::Drop: {
            // Downward boost
            float vel = calculateJumpVelocity(state, orbType);
            if (state.upsideDown) vel = -vel;
            state.yVel = -std::abs(vel);  // Always downward
            state.onGround = false;
            state.wasOnGround = false;
            state.pressed = true;
            state.holding = holding;
            break;
        }
        case OrbType::Dash:
        case OrbType::GravityDash: {
            // Dash ring - handled separately
            state.dashing = true;
            state.dashTime = 0.0f;
            state.dashDuration = 12.0f;  // ticks
            state.pressed = true;
            state.holding = holding;
            if (orbType == OrbType::GravityDash) {
                gdautobot::flipGravity(state);
            }
            break;
        }
        case OrbType::Spider: {
            // Spider orb - teleport to opposite surface
            state.pressed = true;
            state.holding = holding;
            // Actual teleport handled in spider physics
            break;
        }
        default:
            return false;
    }
    return true;
}

// Check if orb can be activated at position
inline bool canActivateOrb(const PlayerState& state, const LevelObject* orb, float radius = 20.0f) {
    if (!orb || orb->type != ObjectType::Orb) return false;

    float dx = orb->position.x - state.x;
    float dy = orb->position.y - state.y;
    float distSq = dx*dx + dy*dy;
    float activationRadius = radius * state.getEffectiveSize();

    return distSq <= activationRadius * activationRadius;
}

// Calculate orb hitbox for collision detection
inline cocos2d::CCRect getOrbHitbox(const LevelObject* orb, float playerSize) {
    float size = 24.0f * playerSize;  // Base orb size
    return cocos2d::CCRect(
        orb->position.x - size/2,
        orb->position.y - size/2,
        size, size
    );
}

} // namespace orb_physics

// Pad physics calculations
namespace pad_physics {

// Calculate jump velocity for pad
inline float calculatePadVelocity(const PlayerState& state, PadType padType) {
    float baseHeight = physics_const::BASE_PAD_HEIGHT[static_cast<int>(padType)];
    float multiplier = state.getPadMultiplier(padType);
    float gravity = physics_const::BASE_GRAVITY * state.gravityMult;

    float height = baseHeight * multiplier * state.sizeMult;
    return std::sqrt(2.0f * gravity * height);
}

// Apply pad effect to player state
inline bool applyPad(PlayerState& state, PadType padType) {
    state.lastPadId = 0;  // Will be set by caller
    state.onPad = true;
    state.padType = static_cast<int>(padType) + 1;

    float vel = calculatePadVelocity(state, padType);
    if (state.upsideDown) vel = -vel;
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.holding = true;  // Pads auto-hold

    return true;
}

// Check if pad can be activated at position
inline bool canActivatePad(const PlayerState& state, const LevelObject* pad) {
    if (!pad || pad->type != ObjectType::Pad) return false;

    // Pads activate when player lands on them from above
    if (state.yVel > 0 && !state.upsideDown) return false;  // Moving up
    if (state.yVel < 0 && state.upsideDown) return false;   // Moving up (upside down)

    float dx = pad->position.x - state.x;
    float dy = pad->position.y - state.y;
    float distSq = dx*dx + dy*dy;
    float activationRadius = 18.0f * state.getEffectiveSize();

    return distSq <= activationRadius * activationRadius;
}

// Get pad hitbox
inline cocos2d::CCRect getPadHitbox(const LevelObject* pad, float playerSize) {
    float w = 40.0f * playerSize;
    float h = 12.0f * playerSize;
    return cocos2d::CCRect(
        pad->position.x - w/2,
        pad->position.y - h/2,
        w, h
    );
}

} // namespace pad_physics

// Gravity flip helper
inline void flipGravity(PlayerState& state) {
    state.upsideDown = !state.upsideDown;
    state.gravityMult = state.upsideDown ? -1.0f : 1.0f;

    // Invert velocity
    state.yVel = -state.yVel * 0.8f;  // Slight dampening on flip

    // Adjust rotation for upside down
    if (state.mode == 0 || state.mode == 2 || state.mode == 5 || state.mode == 6 || state.mode == 8) {
        state.rotation = state.upsideDown ? 180.0f : 0.0f;
    }
}

// Dash ring physics
namespace dash_physics {

inline void startDash(PlayerState& state, const LevelObject* ring) {
    state.dashing = true;
    state.dashTime = 0.0f;
    state.dashDuration = 10.0f;  // ticks

    // Determine dash direction from ring rotation
    float rot = ring->rotation;
    while (rot < 0) rot += 360;
    while (rot >= 360) rot -= 360;

    if (rot >= 315 || rot < 45) {
        state.dashDirection = 0;  // Right
        state.dashXVel = 25.0f * state.speed;
        state.dashYVel = 0.0f;
    } else if (rot >= 45 && rot < 135) {
        state.dashDirection = 3;  // Up
        state.dashXVel = 0.0f;
        state.dashYVel = 25.0f * state.speed;
    } else if (rot >= 135 && rot < 225) {
        state.dashDirection = 1;  // Left
        state.dashXVel = -25.0f * state.speed;
        state.dashYVel = 0.0f;
    } else {
        state.dashDirection = 2;  // Down
        state.dashXVel = 0.0f;
        state.dashYVel = -25.0f * state.speed;
    }

    if (state.upsideDown) state.dashYVel = -state.dashYVel;
}

inline void updateDash(PlayerState& state, float dt) {
    if (!state.dashing) return;

    state.dashTime += dt * 240.0f;  // Convert to ticks

    if (state.dashTime >= state.dashDuration) {
        state.dashing = false;
        state.dashTime = 0.0f;
        state.dashXVel = 0.0f;
        state.dashYVel = 0.0f;
    }

    // Apply dash velocity (decays over time)
    float progress = state.dashTime / state.dashDuration;
    float mult = 1.0f - progress * 0.8f;  // Decay to 20%

    state.xVel = state.dashXVel * mult;
    state.yVel = state.dashYVel * mult;
}

} // namespace dash_physics

} // namespace gdautobot