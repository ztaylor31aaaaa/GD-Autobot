#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
// Note: min/max undefs are in prefix.hpp which is force-included

#include <cmath>
#include <algorithm>
#include <utility>

#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "game_modes.hpp"

namespace gdautobot {
namespace physics_simulator {
class PhysicsSimulator;
}

namespace time_warp {

// Time warp state for handling GD's time warp feature
struct TimeWarpState {
    float warp = 1.0f;           // Current time warp multiplier
    float targetWarp = 1.0f;     // Target warp (for smooth transitions)
    float transitionTime = 0.0f; // Time remaining in transition
    float totalTransitionTime = 0.0f; // Total transition duration
    bool inTransition = false;

    // Physics timestep
    float physicsDt = 1.0f / 240.0f * 60.0f;
    int ticksPerFrame = 1;

    // Frame accumulation
    float accumulator = 0.0f;
    int frameCount = 0;
};

// Global time warp state
static TimeWarpState g_timeWarpState;

// Forward declaration
inline void updatePhysicsTimestep();

// Initialize time warp
inline void initTimeWarp() {
    g_timeWarpState = TimeWarpState{};
    g_timeWarpState.physicsDt = 1.0f / 240.0f * 60.0f;
    g_timeWarpState.ticksPerFrame = 1;
}

// Set time warp with smooth transition
inline void setTimeWarp(float warp, float transitionDuration = 0.0f) {
    g_timeWarpState.targetWarp = std::clamp(warp, 0.1f, 10.0f);

    if (transitionDuration > 0.0f) {
        g_timeWarpState.inTransition = true;
        g_timeWarpState.transitionTime = transitionDuration;
        g_timeWarpState.totalTransitionTime = transitionDuration;
    } else {
        g_timeWarpState.warp = g_timeWarpState.targetWarp;
        g_timeWarpState.inTransition = false;
        updatePhysicsTimestep();
    }
}

// Update time warp (call once per frame)
inline void updateTimeWarp(float dt) {
    if (!g_timeWarpState.inTransition) return;

    g_timeWarpState.transitionTime -= dt;

    if (g_timeWarpState.transitionTime <= 0.0f) {
        g_timeWarpState.warp = g_timeWarpState.targetWarp;
        g_timeWarpState.inTransition = false;
        updatePhysicsTimestep();
    } else if (g_timeWarpState.totalTransitionTime > 0.0f) {
        // Smooth interpolation
        float t = 1.0f - g_timeWarpState.transitionTime / g_timeWarpState.totalTransitionTime;
        g_timeWarpState.warp = g_timeWarpState.warp + (g_timeWarpState.targetWarp - g_timeWarpState.warp) * t;
        updatePhysicsTimestep();
    }
}

// Update physics timestep based on current warp
inline void updatePhysicsTimestep() {
    // GD runs physics at 240 TPS internally, but renders at 60 FPS
    // Time warp affects how many physics ticks per frame
    float baseTicksPerFrame = 240.0f / 60.0f;  // 4 ticks per frame at 1x
    g_timeWarpState.ticksPerFrame = std::max(1, static_cast<int>(std::round(baseTicksPerFrame * g_timeWarpState.warp)));
    g_timeWarpState.physicsDt = 1.0f / 240.0f * 60.0f / g_timeWarpState.warp;
}

// Get current warp
inline float getWarp() {
    return g_timeWarpState.warp;
}

// Get physics dt
inline float getPhysicsDt() {
    return g_timeWarpState.physicsDt;
}

// Get ticks per frame
inline int getTicksPerFrame() {
    return g_timeWarpState.ticksPerFrame;
}

// Check if in transition
inline bool isTransitioning() {
    return g_timeWarpState.inTransition;
}

// Accumulate frame time for fixed timestep
inline bool accumulateFrame(float dt, float& outDt) {
    g_timeWarpState.accumulator += dt * g_timeWarpState.warp;

    if (g_timeWarpState.accumulator >= g_timeWarpState.physicsDt) {
        outDt = g_timeWarpState.physicsDt;
        g_timeWarpState.accumulator -= g_timeWarpState.physicsDt;
        g_timeWarpState.frameCount++;
        return true;
    }
    return false;
}

// Reset accumulator
inline void resetAccumulator() {
    g_timeWarpState.accumulator = 0.0f;
    g_timeWarpState.frameCount = 0;
}

// Simulate with time warp (for pathfinding)
inline int simulateWithWarp(int baseTicks, float warp) {
    return static_cast<int>(std::ceil(baseTicks * warp));
}

// Convert real time to game ticks
inline int realTimeToTicks(float realTime, float warp = 1.0f) {
    return static_cast<int>(realTime * 240.0f * warp);
}

// Convert game ticks to real time
inline float ticksToRealTime(int ticks, float warp = 1.0f) {
    return ticks / (240.0f * warp);
}

// Frame-perfect timing helpers
namespace frame_timing {

// GD runs at 60 FPS (16.666ms per frame)
// Physics runs at 240 TPS (4.166ms per tick)
// 4 physics ticks per frame at 1x speed

constexpr float FRAME_TIME = 1.0f / 60.0f;
constexpr float TICK_TIME = 1.0f / 240.0f;
constexpr int TICKS_PER_FRAME = 4;

// Check if tick aligns with frame boundary
inline bool isFrameBoundary(int tick) {
    return tick % TICKS_PER_FRAME == 0;
}

// Get frame number from tick
inline int tickToFrame(int tick) {
    return tick / TICKS_PER_FRAME;
}

// Get tick offset within frame
inline int tickInFrame(int tick) {
    return tick % TICKS_PER_FRAME;
}

// Calculate click window for orb/pad (in ticks)
inline std::pair<int, int> calculateClickWindow(const PlayerState& state, const LevelObject* obj) {
    // Click window depends on object type and player state
    int earlyWindow = 2;  // ticks before contact
    int lateWindow = 1;   // ticks after contact

    if (obj->type == ObjectType::Orb) {
        switch (obj->orbType) {
            case OrbType::Yellow: earlyWindow = 3; lateWindow = 2; break;
            case OrbType::Pink: earlyWindow = 2; lateWindow = 1; break;
            case OrbType::Red: earlyWindow = 4; lateWindow = 2; break;
            case OrbType::Blue: earlyWindow = 3; lateWindow = 2; break;
            case OrbType::Green: earlyWindow = 2; lateWindow = 1; break;
            case OrbType::Drop: earlyWindow = 2; lateWindow = 1; break;
            case OrbType::Dash: earlyWindow = 4; lateWindow = 3; break;
            case OrbType::Spider: earlyWindow = 2; lateWindow = 1; break;
            default: break;
        }
    } else if (obj->type == ObjectType::Pad) {
        earlyWindow = 1;
        lateWindow = 0;  // Pads are instant
    }

    // Adjust for player size
    float sizeMult = state.getEffectiveSize();
    earlyWindow = static_cast<int>(std::ceil(earlyWindow * sizeMult));
    lateWindow = static_cast<int>(std::ceil(lateWindow * sizeMult));

    // Adjust for speed
    earlyWindow = static_cast<int>(std::ceil(earlyWindow / state.speed));
    lateWindow = static_cast<int>(std::ceil(lateWindow / state.speed));

    return {earlyWindow, lateWindow};
}

// Check if input is within click window
inline bool isInClickWindow(int currentTick, int contactTick, int earlyWindow, int lateWindow) {
    return currentTick >= contactTick - earlyWindow && currentTick <= contactTick + lateWindow;
}

} // namespace frame_timing

// Time synchronization helper for syncing simulation with game time
class TimeSync {
public:
    TimeSync() = default;
    ~TimeSync() = default;

    // Initialize with physics simulator
    void initialize(gdautobot::physics_simulator::PhysicsSimulator* sim) {
        m_physicsSim = sim;
        m_lastGameTime = 0.0;
        m_lastSimTime = 0.0;
        m_timeOffset = 0.0;
        m_drift = 0.0;
        m_lastUpdateTime = 0.0;
    }

    // Update with current game time and simulation time
    void update(double gameTime, double simTime) {
        m_lastGameTime = gameTime;
        m_lastSimTime = simTime;
        m_timeOffset = simTime - gameTime;

        // Calculate drift
        if (m_lastUpdateTime > 0.0) {
            double dt = gameTime - m_lastUpdateTime;
            if (dt > 0) {
                double expectedSimDt = dt * getWarp();
                double actualSimDt = simTime - m_lastSimTime;
                m_drift = actualSimDt - expectedSimDt;
            }
        }
        m_lastUpdateTime = gameTime;
    }

    // Get time offset between simulation and game
    double getTimeOffset() const { return m_timeOffset; }

    // Get current drift
    double getDrift() const { return m_drift; }

    // Check if in sync (within tolerance)
    bool isSynced(double tolerance = 0.01) const {
        return std::abs(m_drift) < tolerance;
    }

    // Get corrected simulation time for a given game time
    double getCorrectedSimTime(double gameTime) const {
        return gameTime + m_timeOffset;
    }

    // Reset synchronization
    void reset() {
        m_lastGameTime = 0.0;
        m_lastSimTime = 0.0;
        m_timeOffset = 0.0;
        m_drift = 0.0;
        m_lastUpdateTime = 0.0;
    }

private:
    gdautobot::physics_simulator::PhysicsSimulator* m_physicsSim = nullptr;
    double m_lastGameTime = 0.0;
    double m_lastSimTime = 0.0;
    double m_timeOffset = 0.0;
    double m_drift = 0.0;
    double m_lastUpdateTime = 0.0;
};

} // namespace time_warp

} // namespace gdautobot