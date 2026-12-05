#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cstdint>
#include <array>

// cocos2d for CCPoint
#include <cocos2d.h>

#include "object_types.hpp"
#include "game_modes.hpp"

namespace gdautobot {

// Complete player state for physics simulation
struct PlayerState {
    // Position and velocity
    float x = 0.0f;
    float y = 0.0f;
    float xVel = 0.0f;
    float yVel = 0.0f;

    // Rotation
    float rotation = 0.0f;
    float rotVelocity = 0.0f;

    // Ground state
    bool onGround = false;
    bool wasOnGround = false;
    bool justHitGround = false;
    float groundAngle = 0.0f;
    bool onSlope = false;
    int slopeDir = 0;  // -1 = down, 1 = up

    // Game mode
    int8_t mode = 0;  // 0=Cube, 1=Ship, 2=Ball, 3=Bird, 4=Dart, 5=Robot, 6=Spider, 7=Swing, 8=Platformer
    // Alias for compatibility
    int8_t gameMode = 0;

    // Size
    bool mini = false;
    bool isMini = false;  // Alias
    int size = 0;  // 0=normal, 1=mini
    float sizeMult = 1.0f;

    // Gravity
    bool upsideDown = false;
    float gravityMult = 1.0f;
    int gravity = 1;  // 1=normal, -1=flipped

    // Speed
    float speed = 1.0f;  // Speed portal multiplier
    float baseSpeed = 1.0f;
    int speedMode = 0;  // 0=normal, 1-4=speed portals

    // Input state
    bool holding = false;
    bool pressed = false;
    bool released = false;

    // Orb/Pad state
    bool onRing = false;
    int ringType = 0;  // 0=none, 1=yellow, 2=pink, 3=red, 4=blue, 5=green, 6=drop, 7=dash, 8=spider
    bool onPad = false;
    int padType = 0;   // 0=none, 1=yellow, 2=pink, 3=red

    // Dash state
    bool dashing = false;
    float dashTime = 0.0f;
    float dashDuration = 0.0f;
    float dashXVel = 0.0f;
    float dashYVel = 0.0f;
    int dashDirection = 0;  // 0=right, 1=left, 2=up, 3=down

    // Robot state
    bool robotGrounded = false;
    int robotJumpPhase = 0;
    float robotJumpTime = 0.0f;

    // Spider state
    bool spiderOnWall = false;
    bool spiderOnCeiling = false;
    float spiderSwitchCooldown = 0.0f;

    // Bird/UFO state
    float birdBoost = 0.0f;
    int birdBoostTicks = 0;

    // Dart/Wave state
    float waveAngle = 0.0f;
    bool waveHeld = false;
    int waveDirection = 1;  // 1 = up, -1 = down

    // Swing state
    bool swingAttached = false;
    float swingAngle = 0.0f;
    float swingLength = 0.0f;
    float swingXVel = 0.0f;
    float swingYVel = 0.0f;
    cocos2d::CCPoint swingAnchor{0, 0};

    // Platformer state
    bool platformerCanJump = false;
    int platformerJumps = 0;
    float platformerCoyoteTime = 0.0f;
    float platformerJumpBuffer = 0.0f;
    bool platformerLeft = false;
    bool platformerRight = false;

    // Dual mode
    bool isDual = false;
    bool isPlayer2 = false;

    // Mirror mode (for mirror portal)
    bool isMirrored = false;

    // Ceiling state (for ship/wave modes)
    bool onCeiling = false;

    // Previous input state (for click detection)
    bool wasHolding = false;

    // Timing
    int tick = 0;
    float time = 0.0f;

    // Death
    bool dead = false;
    int deathTick = 0;
    int killerId = 0;

    // Completion
    bool completed = false;
    int completeTick = 0;

    // For trace/debugging
    int lastOrbId = 0;
    int lastPadId = 0;
    int lastPortalId = 0;

    // Reset to defaults for a new run
    void reset() {
        x = y = xVel = yVel = rotation = rotVelocity = 0.0f;
        onGround = wasOnGround = justHitGround = onSlope = false;
        groundAngle = 0.0f;
        slopeDir = 0;
        mode = gameMode = 0;
        mini = isMini = false;
        size = 0;
        sizeMult = 1.0f;
        upsideDown = false;
        gravityMult = 1.0f;
        gravity = 1;
        speed = baseSpeed = 1.0f;
        speedMode = 0;
        holding = pressed = released = false;
        onRing = false;
        ringType = 0;
        onPad = false;
        padType = 0;
        dashing = false;
        dashTime = dashDuration = dashXVel = dashYVel = 0.0f;
        dashDirection = 0;
        robotGrounded = false;
        robotJumpPhase = 0;
        robotJumpTime = 0.0f;
        spiderOnWall = spiderOnCeiling = false;
        spiderSwitchCooldown = 0.0f;
        birdBoost = 0.0f;
        birdBoostTicks = 0;
        waveAngle = 0.0f;
        waveHeld = false;
        waveDirection = 1;
        swingAttached = false;
        swingAngle = swingLength = swingXVel = swingYVel = 0.0f;
        swingAnchor = cocos2d::CCPoint(0, 0);
        platformerCanJump = false;
        platformerJumps = 0;
        platformerCoyoteTime = platformerJumpBuffer = 0.0f;
        platformerLeft = platformerRight = false;
        isDual = false;
        isPlayer2 = false;
        isMirrored = false;
        onCeiling = false;
        wasHolding = false;
        tick = 0;
        time = 0.0f;
        dead = false;
        deathTick = 0;
        killerId = 0;
        completed = false;
        completeTick = 0;
        lastOrbId = lastPadId = lastPortalId = 0;
    }

    // Copy constructor for branching in pathfinding
    PlayerState copy() const {
        return *this;
    }

    // Get effective gravity
    float getEffectiveGravity() const {
        return physics_const::BASE_GRAVITY * gravityMult * (upsideDown ? -1.0f : 1.0f);
    }

    // Get effective size
    float getEffectiveSize() const {
        return sizeMult * (mini ? physics_const::MINI_SIZE : physics_const::NORMAL_SIZE);
    }

    // Get hitbox
    cocos2d::CCRect getHitbox() const {
        float s = getEffectiveSize() * 15.0f;  // Base 15x15 hitbox
        return cocos2d::CCRect(x - s/2, y - s/2, s, s);
    }

    // Get inner hitbox (for safe zones)
    cocos2d::CCRect getInnerHitbox() const {
        float s = getEffectiveSize() * 11.0f;  // Inner 11x11
        return cocos2d::CCRect(x - s/2, y - s/2, s, s);
    }

    // Check if on ground (considering gravity)
    bool isOnGround() const {
        if (upsideDown) return !onGround;  // On ceiling when upside down
        return onGround;
    }

    // Get jump height multiplier for current mode
    float getJumpMultiplier(OrbType orbType) const {
        if (static_cast<int>(orbType) >= 0 && static_cast<int>(orbType) < 9) {
            return physics_const::JUMP_MULTIPLIER[static_cast<int>(orbType)][mode];
        }
        return 1.0f;
    }

    // Get pad height multiplier
    float getPadMultiplier(PadType padType_) const {
        if (static_cast<int>(padType_) >= 0 && static_cast<int>(padType_) < 3) {
            return physics_const::PAD_MULTIPLIER[static_cast<int>(padType_)];
        }
        return 1.0f;
    }
};

} // namespace gdautobot