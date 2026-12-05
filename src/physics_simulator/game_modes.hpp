#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <utility>
#include <cmath>
#include <algorithm>

// Forward declaration for PlayerState (defined in player_state.hpp)
struct PlayerState;

namespace gdautobot {

// Forward declaration for LevelObject (defined in level_analyzer/level_analyzer.hpp)
struct LevelObject;

// Common physics constants
namespace physics_const {
    constexpr float BASE_GRAVITY = 0.958199f;
    constexpr float NORMAL_SIZE = 1.0f;
    constexpr float MINI_SIZE = 0.75f;
    constexpr float SPEED_BASE = 1.0f;
    constexpr float TARGET_TPS = 240.0f;
    constexpr float PHYSICS_DT = 1.0f / TARGET_TPS * 60.0f;  // GD uses 60Hz base
    constexpr float VELOCITY_CLAMP = 1000.0f;

    // Base jump heights for each orb type
    constexpr float BASE_JUMP_HEIGHT[9] = {
        9.5f,   // Yellow orb
        12.35f, // Pink orb (1.3x)
        14.25f, // Red orb (1.5x)
        10.45f, // Blue orb (1.1x)
        17.1f,  // Green orb (1.8x)
        9.5f,   // Black orb (gravity flip)
        9.5f,   // White orb (gravity flip)
        19.0f,  // Dash orb (2.0x)
        9.5f,   // Unknown
    };

    // Base pad heights for each pad type
    constexpr float BASE_PAD_HEIGHT[3] = {
        16.15f, // Yellow pad (1.7x)
        20.9f,  // Pink pad (2.2x)
        9.5f,   // Unknown
    };

    // Orb jump multipliers [orb_type][game_mode]
    constexpr float JUMP_MULTIPLIER[9][9] = {
        // Cube, Ship, Ball, Bird, Dart, Robot, Spider, Swing, Platformer
        {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},  // Yellow orb
        {1.3f, 1.0f, 1.3f, 1.0f, 1.0f, 1.4f, 1.0f, 1.0f, 1.0f},  // Pink orb
        {1.5f, 1.0f, 1.5f, 1.0f, 1.0f, 1.6f, 1.0f, 1.0f, 1.0f},  // Red orb
        {1.1f, 1.0f, 1.1f, 1.0f, 1.0f, 1.2f, 1.0f, 1.0f, 1.0f},  // Blue orb
        {1.8f, 1.0f, 1.8f, 1.0f, 1.0f, 1.9f, 1.0f, 1.0f, 1.0f},  // Green orb
        {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},  // Black orb (gravity flip)
        {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},  // White orb (gravity flip)
        {2.0f, 1.0f, 2.0f, 1.0f, 1.0f, 2.1f, 1.0f, 1.0f, 1.0f},  // Dash orb
        {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},  // Unknown
    };

    // Pad multipliers [pad_type]
    constexpr float PAD_MULTIPLIER[3] = {
        1.7f,  // Yellow pad
        2.2f,  // Pink pad
        1.0f,  // Unknown
    };

    // Speed portal multipliers
    constexpr float SPEED_MULTIPLIER[5] = {0.7f, 0.9f, 1.1f, 1.3f, 1.6f};

    // Gravity modes
    constexpr float GRAVITY_NORMAL = 1.0f;
    constexpr float GRAVITY_UPSIDE_DOWN = -1.0f;

    // Orb/pad activation distances
    constexpr float ORB_ACTIVATION_RANGE = 15.0f;
    constexpr float DASH_ORB_DISTANCE = 30.0f;

    // Calculate click window for orb/pad activation
    // Returns pair of (earlyWindow, lateWindow) in ticks
    inline std::pair<int, int> calculateClickWindow(const PlayerState& state, const LevelObject* orb) {
        // Simplified: return a reasonable window based on orb type
        (void)state;
        (void)orb;
        return {2, 2};  // 2 ticks early, 2 ticks late
    }
}

// Game mode specific physics parameters
namespace game_mode {

// Cube mode
struct CubeParams {
    static constexpr float JUMP_HEIGHT = 9.5f;
    static constexpr float JUMP_DURATION = 12.0f;  // ticks at 240 TPS
    static constexpr float GRAVITY = 0.958199f;
    static constexpr float TERMINAL_VELOCITY = 16.0f;
    static constexpr float GROUND_FRICTION = 0.9f;
    static constexpr float AIR_FRICTION = 0.99f;
    static constexpr float SLOPE_FACTOR = 1.0f;
};

// Ship mode
struct ShipParams {
    static constexpr float LIFT_ACCEL = 0.45f;
    static constexpr float FALL_ACCEL = 0.55f;
    static constexpr float MAX_LIFT_VEL = 12.0f;
    static constexpr float MAX_FALL_VEL = 16.0f;
    static constexpr float ROTATION_SPEED = 6.0f;  // degrees per tick
    static constexpr float ROTATION_DAMPING = 0.95f;
    static constexpr float HOLD_ROTATION = 12.0f;  // When holding
    static constexpr float RELEASE_ROTATION = -12.0f;  // When not holding
};

// Ball mode
struct BallParams {
    static constexpr float JUMP_HEIGHT = 9.5f;
    static constexpr float JUMP_DURATION = 12.0f;
    static constexpr float GRAVITY = 0.958199f;
    static constexpr float TERMINAL_VELOCITY = 16.0f;
    static constexpr float SWITCH_COOLDOWN = 8.0f;  // ticks
    static constexpr float CEILING_BOUNCE = 0.8f;
};

// Bird (UFO) mode
struct BirdParams {
    static constexpr float BOOST_ACCEL = 1.2f;
    static constexpr float FALL_ACCEL = 0.5f;
    static constexpr float MAX_BOOST_VEL = 14.0f;
    static constexpr float MAX_FALL_VEL = 16.0f;
    static constexpr float BOOST_DURATION = 8.0f;  // ticks
    static constexpr float ROTATION_SPEED = 8.0f;
    static constexpr float FLAP_ROTATION = 15.0f;
};

// Dart (Wave) mode
struct DartParams {
    static constexpr float WAVE_AMPLITUDE = 12.0f;
    static constexpr float WAVE_FREQUENCY = 0.15f;
    static constexpr float HOLD_ACCEL = 0.8f;
    static constexpr float RELEASE_ACCEL = -0.8f;
    static constexpr float MAX_Y_VEL = 18.0f;
    static constexpr float ANGLE_SPEED = 8.0f;  // degrees per tick
    static constexpr float SWITCH_ANGLE = 90.0f;  // degrees
};

// Robot mode
struct RobotParams {
    static constexpr float JUMP_HEIGHT = 9.5f;
    static constexpr float JUMP_DURATION = 14.0f;  // Longer than cube
    static constexpr float GRAVITY = 0.958199f;
    static constexpr float TERMINAL_VELOCITY = 16.0f;
    static constexpr float HOLD_JUMP_MULT = 1.4f;  // Hold for higher jump
    static constexpr float MAX_HOLD_TIME = 20.0f;  // ticks
    static constexpr float LANDING_LAG = 4.0f;  // ticks
};

// Spider mode
struct SpiderParams {
    static constexpr float SWITCH_SPEED = 15.0f;  // Instant teleport
    static constexpr float SWITCH_COOLDOWN = 8.0f;  // ticks
    static constexpr float WALL_GRAVITY = 0.0f;  // No gravity on wall
    static constexpr float CEILING_GRAVITY = 0.958199f;
    static constexpr float JUMP_HEIGHT = 9.5f;
    static constexpr float TELEPORT_DIST = 30.0f;  // Distance to opposite surface
};

// Swing mode
struct SwingParams {
    static constexpr float ROPE_LENGTH = 50.0f;
    static constexpr float SWING_FORCE = 0.3f;
    static constexpr float GRAVITY = 0.958199f;
    static constexpr float MAX_ANGLE = 80.0f;  // degrees
    static constexpr float RELEASE_VEL_MULT = 1.2f;
    static constexpr float ANGLE_DAMPING = 0.98f;
    static constexpr float MIN_SPEED_TO_SWING = 2.0f;
};

// Platformer mode
struct PlatformerParams {
    static constexpr float JUMP_HEIGHT = 11.0f;
    static constexpr float JUMP_DURATION = 14.0f;
    static constexpr float GRAVITY = 0.958199f;
    static constexpr float TERMINAL_VELOCITY = 16.0f;
    static constexpr float MOVE_SPEED = 4.0f;
    static constexpr float AIR_MOVE_SPEED = 3.0f;
    static constexpr float COYOTE_TIME = 6.0f;  // ticks
    static constexpr float JUMP_BUFFER = 6.0f;  // ticks
    static constexpr float WALL_JUMP_HEIGHT = 9.0f;
    static constexpr float MAX_AIR_JUMPS = 1;
};

} // namespace game_mode

// Get parameters for current mode
inline const void* getModeParams(int8_t mode) {
    switch (mode) {
        case 0: return static_cast<const game_mode::CubeParams*>(nullptr);
        case 1: return static_cast<const game_mode::ShipParams*>(nullptr);
        case 2: return static_cast<const game_mode::BallParams*>(nullptr);
        case 3: return static_cast<const game_mode::BirdParams*>(nullptr);
        case 4: return static_cast<const game_mode::DartParams*>(nullptr);
        case 5: return static_cast<const game_mode::RobotParams*>(nullptr);
        case 6: return static_cast<const game_mode::SpiderParams*>(nullptr);
        case 7: return static_cast<const game_mode::SwingParams*>(nullptr);
        case 8: return static_cast<const game_mode::PlatformerParams*>(nullptr);
        default: return nullptr;
    }
}

// Mode name string
inline const char* getModeName(int8_t mode) {
    static const char* names[] = {
        "Cube", "Ship", "Ball", "Bird", "Dart",
        "Robot", "Spider", "Swing", "Platformer"
    };
    if (mode >= 0 && mode < 9) return names[mode];
    return "Unknown";
}

// Check if mode is vehicle (ship, bird, dart)
inline bool isVehicleMode(int8_t mode) {
    return mode == 1 || mode == 3 || mode == 4;
}

// Check if mode is orb-based (cube, ball, robot, spider, platformer)
inline bool isOrbMode(int8_t mode) {
    return mode == 0 || mode == 2 || mode == 5 || mode == 6 || mode == 8;
}

// Check if mode uses hold mechanic
inline bool usesHold(int8_t mode) {
    return mode == 1 || mode == 3 || mode == 4;  // Ship, Bird, Dart
}

// Check if mode uses gravity flip
inline bool usesGravityFlip(int8_t mode) {
    return mode != 1 && mode != 3 && mode != 4;  // All except vehicles
}

} // namespace gdautobot