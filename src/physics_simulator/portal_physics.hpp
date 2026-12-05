#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>

#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "game_modes.hpp"

namespace gdautobot {

// Forward declarations
inline void flipGravity(PlayerState& state);
inline void switchMode(PlayerState& state, GameMode newMode);

// Portal physics calculations
namespace portal_physics {

// Speed portal multipliers
constexpr float SPEED_MULTIPLIERS[5] = {
    0.7f,  // 0.5x (actually 0.7 in game)
    0.9f,  // 0.75x
    1.1f,  // 1.25x
    1.3f,  // 1.5x
    1.6f   // 2.0x
};

// Apply portal effect to player state
inline bool applyPortal(PlayerState& state, PortalType portalType, float speedMult = 1.0f) {
    state.lastPortalId = 0;  // Will be set by caller

    switch (portalType) {
        case PortalType::Cube:
            switchMode(state, GameMode::Cube);
            break;
        case PortalType::Ship:
            switchMode(state, GameMode::Ship);
            break;
        case PortalType::Ball:
            switchMode(state, GameMode::Ball);
            break;
        case PortalType::Bird:
            switchMode(state, GameMode::Bird);
            break;
        case PortalType::Dart:
            switchMode(state, GameMode::Dart);
            break;
        case PortalType::Robot:
            switchMode(state, GameMode::Robot);
            break;
        case PortalType::Spider:
            switchMode(state, GameMode::Spider);
            break;
        case PortalType::Swing:
            switchMode(state, GameMode::Swing);
            break;
        case PortalType::Platformer:
            switchMode(state, GameMode::Platformer);
            break;
        case PortalType::Speed1:
        case PortalType::Speed2:
        case PortalType::Speed3:
        case PortalType::Speed4: {
            // Speed portal - index 0-4
            int speedIdx = 0;
            if (portalType == PortalType::Speed1) speedIdx = 0;
            else if (portalType == PortalType::Speed2) speedIdx = 1;
            else if (portalType == PortalType::Speed3) speedIdx = 2;
            else if (portalType == PortalType::Speed4) speedIdx = 3;
            state.speed = SPEED_MULTIPLIERS[speedIdx];
            state.baseSpeed = state.speed;
            state.speedMode = speedIdx + 1;
            break;
        }
        case PortalType::GravityNormal:
            state.upsideDown = false;
            state.gravityMult = 1.0f;
            state.gravity = 1;
            state.rotation = 0.0f;
            break;
        case PortalType::GravityFlip:
            state.upsideDown = true;
            state.gravityMult = -1.0f;
            state.gravity = -1;
            state.rotation = 180.0f;
            break;
        case PortalType::GravityToggle:
            gdautobot::flipGravity(state);
            break;
        case PortalType::MirrorOn:
            state.isMirrored = true;
            state.xVel = -state.xVel;
            break;
        case PortalType::MirrorOff:
            state.isMirrored = false;
            break;
        case PortalType::DualOn:
            state.isDual = true;
            break;
        case PortalType::DualOff:
            state.isDual = false;
            break;
        case PortalType::Mini:
            state.mini = true;
            state.isMini = true;
            state.size = 1;
            state.sizeMult = physics_const::MINI_SIZE;
            break;
        case PortalType::Normal:
            state.mini = false;
            state.isMini = false;
            state.size = 0;
            state.sizeMult = physics_const::NORMAL_SIZE;
            break;
        default:
            return false;
    }
    return true;
}

// Switch game mode
inline void switchMode(PlayerState& state, GameMode newMode) {
    int8_t oldMode = state.mode;
    state.mode = static_cast<int8_t>(newMode);

    // Reset mode-specific state
    state.dashing = false;
    state.robotGrounded = false;
    state.robotJumpPhase = 0;
    state.spiderOnWall = false;
    state.spiderOnCeiling = false;
    state.birdBoost = 0.0f;
    state.waveAngle = 0.0f;
    state.swingAttached = false;

    // Adjust velocity for mode change
    if (oldMode == 1 && newMode != GameMode::Ship) {
        // Ship to non-ship: preserve vertical velocity
        state.yVel *= 0.5f;
    } else if (newMode == GameMode::Ship) {
        // To ship: reset vertical velocity
        state.yVel = 0.0f;
    }

    // Reset rotation for non-vehicle modes
    if (newMode != GameMode::Ship && newMode != GameMode::Bird && newMode != GameMode::Dart) {
        state.rotation = state.upsideDown ? 180.0f : 0.0f;
        state.rotVelocity = 0.0f;
    }
}

// Get portal hitbox for collision detection
inline cocos2d::CCRect getPortalHitbox(const LevelObject* portal, float playerSize) {
    float w = 30.0f * playerSize;
    float h = 30.0f * playerSize;
    return cocos2d::CCRect(
        portal->position.x - w/2,
        portal->position.y - h/2,
        w, h
    );
}

// Check if player is entering portal
inline bool isEnteringPortal(const PlayerState& state, const LevelObject* portal) {
    if (!portal || portal->type != ObjectType::Portal) return false;

    cocos2d::CCRect portalBox = getPortalHitbox(portal, state.getEffectiveSize());
    cocos2d::CCRect playerBox = state.getHitbox();

    return portalBox.intersectsRect(playerBox);
}

// Calculate portal chain effect (for prediction)
inline float calculateSpeedAt(float x, const LevelData& levelData) {
    float speed = 1.0f;
    for (const auto& chain : levelData.portalChains) {
        if (chain.x <= x) {
            speed = chain.speedMult;
        } else {
            break;
        }
    }
    return speed;
}

// Get gravity direction at position
inline float getGravityAt(float x, const LevelData& levelData) {
    float gravity = 1.0f;
    for (const auto& chain : levelData.portalChains) {
        if (chain.x <= x) {
            if (chain.type == PortalType::Gravity) {
                gravity *= -1.0f;
            }
        } else {
            break;
        }
    }
    return gravity;
}

// Get game mode at position
inline GameMode getModeAt(float x, const LevelData& levelData) {
    GameMode mode = GameMode::Cube;
    for (const auto& chain : levelData.portalChains) {
        if (chain.x <= x) {
            switch (chain.type) {
                case PortalType::Cube: mode = GameMode::Cube; break;
                case PortalType::Ship: mode = GameMode::Ship; break;
                case PortalType::Ball: mode = GameMode::Ball; break;
                case PortalType::Bird: mode = GameMode::Bird; break;
                case PortalType::Dart: mode = GameMode::Dart; break;
                case PortalType::Robot: mode = GameMode::Robot; break;
                case PortalType::Spider: mode = GameMode::Spider; break;
                case PortalType::Swing: mode = GameMode::Swing; break;
                default: break;
            }
        } else {
            break;
        }
    }
    return mode;
}

// Get mini state at position
inline bool getMiniAt(float x, const LevelData& levelData) {
    bool mini = false;
    int miniCount = 0;
    for (const auto& chain : levelData.portalChains) {
        if (chain.x <= x) {
            if (chain.type == PortalType::Mini) {
                miniCount++;
            }
        } else {
            break;
        }
    }
    return miniCount % 2 == 1;
}

} // namespace portal_physics

} // namespace gdautobot