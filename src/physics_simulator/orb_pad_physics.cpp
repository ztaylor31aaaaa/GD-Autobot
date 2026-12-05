// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>

#include "orb_pad_physics.hpp"
#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "physics_simulator.hpp"
#include "game_modes.hpp"

namespace gdautobot {

namespace orb_pad {

// Orb activation physics

bool canActivateOrb(const PlayerState& state, const LevelObject* orb) {
    if (!orb || orb->type != ObjectType::Orb) return false;

    float playerRadius = state.getEffectiveSize() * 7.5f;
    float orbRadius = std::max(orb->size.width, orb->size.height) / 2.0f;
    float activationRadius = orbRadius + playerRadius + orb_physics::ORB_ACTIVATION_RANGE;

    float dx = orb->position.x - state.x;
    float dy = orb->position.y - state.y;
    float dist = std::sqrt(dx*dx + dy*dy);

    return dist <= activationRadius;
}

void activateOrb(PlayerState& state, const LevelObject* orb, gdautobot::SimResult& result) {
    if (!orb) return;

    switch (orb->orbType) {
        case OrbType::Yellow:
            activateYellowOrb(state, result);
            break;
        case OrbType::Blue:
            activateBlueOrb(state, result);
            break;
        case OrbType::Red:
            activateRedOrb(state, result);
            break;
        case OrbType::Green:
            activateGreenOrb(state, result);
            break;
        case OrbType::Pink:
            activatePinkOrb(state, result);
            break;
        case OrbType::Dash:
            activateDashOrb(state, result);
            break;
        case OrbType::Gravity:
            activateGravityOrb(state, result);
            break;
        default:
            break;
    }

    result.orbActivated = true;
    result.orbType = orb->orbType;
}

void activateYellowOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Yellow orb: normal jump
    float vel = orb_physics::calculateJumpVelocity(state, OrbType::Yellow);
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.pressed = true;
    state.holding = true;
}

void activateBlueOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Blue orb: gravity flip
    orb_physics::flipGravity(state);
    state.pressed = true;
    state.holding = true;
}

void activateRedOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Red orb: high jump
    float vel = orb_physics::calculateJumpVelocity(state, OrbType::Red);
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.pressed = true;
    state.holding = true;
}

void activateGreenOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Green orb: gravity flip + low jump
    orb_physics::flipGravity(state);
    float vel = orb_physics::calculateJumpVelocity(state, OrbType::Pink);  // Low jump
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.pressed = true;
    state.holding = true;
}

void activatePinkOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Pink orb: horizontal boost
    float vel = orb_physics::calculateJumpVelocity(state, OrbType::Pink);
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.pressed = true;
    state.holding = true;
}

void activateDashOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Dash orb: start dash
    state.dashing = true;
    state.dashTime = 0.0f;
    state.dashDuration = 12.0f;  // ticks
    state.pressed = true;
    state.holding = true;
}

void activateGravityOrb(PlayerState& state, gdautobot::SimResult& result) {
    // Gravity orb: flip gravity
    orb_physics::flipGravity(state);
    state.pressed = true;
    state.holding = true;
}

bool canActivatePad(const PlayerState& state, const LevelObject* pad) {
    if (!pad || pad->type != ObjectType::Pad) return false;

    // Pads activate when player lands on them from above
    if (state.yVel > 0 && !state.upsideDown) return false;  // Moving up
    if (state.yVel < 0 && state.upsideDown) return false;   // Moving up (upside down)

    float playerRadius = state.getEffectiveSize() * 7.5f;
    float padRadius = std::max(pad->size.width, pad->size.height) / 2.0f;

    float dx = pad->position.x - state.x;
    float dy = pad->position.y - state.y;
    float dist = std::sqrt(dx*dx + dy*dy);

    return dist <= playerRadius + padRadius + 5.0f;
}

void activatePad(PlayerState& state, const LevelObject* pad, gdautobot::SimResult& result) {
    if (!pad) return;

    switch (pad->padType) {
        case PadType::Yellow:
            activateYellowPad(state, result);
            break;
        case PadType::Blue:
            activateBluePad(state, result);
            break;
        case PadType::Red:
            activateRedPad(state, result);
            break;
        case PadType::Pink:
            activatePinkPad(state, result);
            break;
        default:
            break;
    }

    result.padActivated = true;
    result.padType = pad->padType;
}

void activateYellowPad(PlayerState& state, gdautobot::SimResult& result) {
    // Yellow pad: auto jump
    float vel = pad_physics::calculatePadVelocity(state, PadType::Yellow);
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.holding = true;  // Pads auto-hold
}

void activateBluePad(PlayerState& state, gdautobot::SimResult& result) {
    // Blue pad: anti-gravity jump
    float vel = pad_physics::calculatePadVelocity(state, PadType::Blue);
    // Blue pad jumps opposite to gravity
    if (state.upsideDown) vel = -vel;
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.holding = true;
}

void activateRedPad(PlayerState& state, gdautobot::SimResult& result) {
    // Red pad: high jump
    float vel = pad_physics::calculatePadVelocity(state, PadType::Red);
    state.yVel = vel;
    state.onGround = false;
    state.wasOnGround = false;
    state.holding = true;
}

void activatePinkPad(PlayerState& state, gdautobot::SimResult& result) {
    // Pink pad: horizontal boost
    // Pink pad gives horizontal velocity
    float speedMult = physics_const::SPEED_MULTIPLIERS[static_cast<int>(state.speed)];
    state.xVel = 15.0f * speedMult * (state.upsideDown ? -1.0f : 1.0f);  // Direction based on gravity
    state.holding = true;
}

// Click window calculation

std::pair<int, int> calculateClickWindow(const PlayerState& state, const LevelObject* orb) {
    if (!orb) return {0, 0};

    int earlyWindow = 0;
    int lateWindow = 0;

    // Base windows for each orb type (in ticks at 240 TPS)
    switch (orb->orbType) {
        case OrbType::Yellow:
            earlyWindow = 3;
            lateWindow = 3;
            break;
        case OrbType::Blue:
            earlyWindow = 2;
            lateWindow = 4;
            break;
        case OrbType::Red:
            earlyWindow = 2;
            lateWindow = 2;
            break;
        case OrbType::Green:
            earlyWindow = 3;
            lateWindow = 3;
            break;
        case OrbType::Pink:
            earlyWindow = 4;
            lateWindow = 4;
            break;
        case OrbType::Dash:
            earlyWindow = 2;
            lateWindow = 2;
            break;
        case OrbType::Gravity:
            earlyWindow = 3;
            lateWindow = 3;
            break;
        default:
            earlyWindow = 3;
            lateWindow = 3;
            break;
    }

    // Adjust for game mode
    switch (state.mode) {
        case 1: // Ship - longer window
        case 3: // Bird
            earlyWindow += 1;
            lateWindow += 1;
            break;
        case 4: // Wave - tighter
            earlyWindow = std::max(1, earlyWindow - 1);
            lateWindow = std::max(1, lateWindow - 1);
            break;
        case 6: // Spider - instant
            earlyWindow = 1;
            lateWindow = 1;
            break;
    }

    // Adjust for size
    if (state.mini) {
        earlyWindow = std::max(1, earlyWindow - 1);
        lateWindow = std::max(1, lateWindow - 1);
    }

    // Adjust for speed
    float speedMult = physics_const::SPEED_MULTIPLIERS[static_cast<int>(state.speed)];
    if (speedMult > 1.5f) {
        earlyWindow = std::max(1, earlyWindow - 1);
    }

    return {earlyWindow, lateWindow};
}

// Dash ring physics

bool canActivateDashRing(const PlayerState& state, const LevelObject* ring) {
    if (!ring || ring->type != ObjectType::DashRing) return false;

    float playerRadius = state.getEffectiveSize() * 7.5f;
    float ringRadius = std::max(ring->size.width, ring->size.height) / 2.0f;

    float dx = ring->position.x - state.x;
    float dy = ring->position.y - state.y;
    float dist = std::sqrt(dx*dx + dy*dy);

    return dist <= playerRadius + ringRadius + 10.0f;
}

void activateDashRing(PlayerState& state, const LevelObject* ring, gdautobot::SimResult& result) {
    if (!ring) return;

    // Dash rings propel player in a specific direction
    float dashDistance = ring->dashDistance > 0 ? ring->dashDistance : orb_physics::DASH_ORB_DISTANCE;
    float angle = ring->dashAngle; // In radians

    state.xVel = std::cos(angle) * dashDistance * 240.0f; // Convert to velocity
    state.yVel = std::sin(angle) * dashDistance * 240.0f;

    result.dashActivated = true;
}

} // namespace orb_pad

} // namespace gdautobot