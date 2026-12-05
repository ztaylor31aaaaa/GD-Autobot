// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>

#include "time_warp.hpp"
#include "physics_simulator.hpp"

namespace gdautobot {

namespace time_warp {

// Time warp handling for frame-perfect timing

TimeWarpState::TimeWarpState()
    : currentWarp(1.0f)
    , targetWarp(1.0f)
    , warpSpeed(0.0f)
    , isWarping(false)
    , warpStartTime(0.0f)
    , warpDuration(0.0f) {}

void TimeWarpState::setWarp(float warp, float duration) {
    if (duration <= 0) {
        currentWarp = std::clamp(warp, MIN_WARP, MAX_WARP);
        targetWarp = currentWarp;
        isWarping = false;
    } else {
        targetWarp = std::clamp(warp, MIN_WARP, MAX_WARP);
        warpDuration = duration;
        warpStartTime = 0.0f;
        isWarping = true;
    }
}

void TimeWarpState::update(float dt) {
    if (!isWarping) return;

    warpStartTime += dt;
    float progress = std::clamp(warpStartTime / warpDuration, 0.0f, 1.0f);

    // Smooth transition using easeOutExpo
    float eased = 1.0f - std::pow(2.0f, -10.0f * progress);
    currentWarp = currentWarp + (targetWarp - currentWarp) * eased;

    if (progress >= 1.0f) {
        currentWarp = targetWarp;
        isWarping = false;
    }
}

float TimeWarpState::getCurrentWarp() const {
    return currentWarp;
}

float TimeWarpState::getTargetWarp() const {
    return targetWarp;
}

bool TimeWarpState::isActive() const {
    return isWarping || std::abs(currentWarp - 1.0f) > 0.001f;
}

// Frame-perfect timing calculations

struct FrameTiming {
    int tick = 0;
    float subTick = 0.0f;  // 0-1, position within tick
    float absoluteTime = 0.0f;
};

FrameTiming calculateFrameTiming(float absoluteTime, float physicsDt, float timeWarp) {
    FrameTiming timing;
    timing.absoluteTime = absoluteTime;
    float effectiveDt = physicsDt * timeWarp;
    float totalTicks = absoluteTime / effectiveDt;
    timing.tick = static_cast<int>(std::floor(totalTicks));
    timing.subTick = totalTicks - timing.tick;
    return timing;
}

// Sub-tick precision for input scheduling

struct SubTickInput {
    int tick = 0;
    float offset = 0.0f;  // -0.5 to 0.5 relative to tick boundary
    TickInput input;
    bool isOrbPad = false;
};

std::vector<SubTickInput> calculateSubTickSchedule(const SearchResult& result,
                                                    float physicsDt) {
    std::vector<SubTickInput> schedule;
    schedule.reserve(result.bestInputs.size());

    PlayerState state;
    state.reset();

    for (int tick = 0; tick < static_cast<int>(result.bestInputs.size()); ++tick) {
        const auto& input = result.bestInputs[tick];
        bool holding = input.held;
        bool pressed = (input.presses & 1) != 0;

        SubTickInput stInput;
        stInput.tick = tick;
        stInput.input = input;

        if (pressed && !state.wasHolding) {
            // This is a click - calculate optimal sub-tick offset
            stInput.isOrbPad = true;

            // For orbs, we want to click in the middle of the window
            // The exact offset depends on the orb type and approach velocity
            // For now, use center of window
            stInput.offset = 0.0f;  // Center of tick
        }

        schedule.push_back(stInput);
        state.wasHolding = holding;
    }

    return schedule;
}

// Click window calculation with sub-tick precision

struct PreciseClickWindow {
    float earlySubTick = 0.0f;   // Sub-tick before contact
    float lateSubTick = 0.0f;    // Sub-tick after contact
    float centerSubTick = 0.0f;  // Optimal sub-tick
    int earlyTicks = 0;
    int lateTicks = 0;
};

PreciseClickWindow calculatePreciseClickWindow(const PlayerState& state,
                                                const LevelObject* orb,
                                                float physicsDt) {
    PreciseClickWindow window;

    if (!orb) return window;

    // Get base window in ticks
    auto baseWindow = physics_const::calculateClickWindow(state, orb);
    window.earlyTicks = baseWindow.first;
    window.lateTicks = baseWindow.second;

    // Convert to sub-ticks
    window.earlySubTick = -static_cast<float>(window.earlyTicks);
    window.lateSubTick = static_cast<float>(window.lateTicks);
    window.centerSubTick = (window.earlySubTick + window.lateSubTick) / 2.0f;

    return window;
}

// Time synchronization

class TimeSync {
public:
    TimeSync() : m_lastSyncTime(0), m_syncError(0), m_drift(0) {}

    void sync(float gameTime, float simTime) {
        m_syncError = gameTime - simTime;
        m_lastSyncTime = gameTime;
    }

    float getSyncError() const { return m_syncError; }

    void correctDrift(float dt) {
        // Gradually correct drift
        m_drift += m_syncError * dt * 0.1f;
        m_syncError -= m_drift * dt;
    }

    float getCorrectedTime(float simTime) const {
        return simTime + m_syncError + m_drift;
    }

private:
    float m_lastSyncTime;
    float m_syncError;
    float m_drift;
};

// Deterministic simulation for replay validation

struct DeterministicSim {
    uint64_t seed = 0;
    int tick = 0;

    DeterministicSim(uint64_t s = 0) : seed(s) {}

    // Deterministic random for Monte Carlo
    float randomFloat() {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        return (seed >> 33) * (1.0f / 4294967296.0f);
    }

    int randomInt(int min, int max) {
        return min + static_cast<int>(randomFloat() * (max - min + 1));
    }

    void advanceTick() {
        tick++;
    }

    void reset(uint64_t newSeed = 0) {
        seed = newSeed;
        tick = 0;
    }
};

// Frame interpolation for rendering

struct InterpolatedState {
    float x = 0;
    float y = 0;
    float rotation = 0;
    float scale = 1;
    int8_t gameMode = 0;
    bool isDual = false;
};

InterpolatedState interpolateState(const gdautobot::TraceSample& a,
                                    const gdautobot::TraceSample& b,
                                    float t) {
    InterpolatedState result;
    result.x = easing::lerp(a.x, b.x, t);
    result.y = easing::lerp(a.y, b.y, t);
    result.rotation = easing::lerpAngle(a.rotation, b.rotation, t);
    result.scale = easing::lerp(a.scale, b.scale, t);
    result.gameMode = b.gameMode;  // Use target mode
    result.isDual = b.isDual;
    return result;
}

InterpolatedState interpolateState(const PlayerState& a, const PlayerState& b, float t) {
    InterpolatedState result;
    result.x = easing::lerp(a.x, b.x, t);
    result.y = easing::lerp(a.y, b.y, t);
    result.rotation = easing::lerpAngle(a.rotation, b.rotation, t);
    result.scale = (b.size == 1) ? 0.6f : 1.0f;
    result.gameMode = b.gameMode;
    result.isDual = b.isDual;
    return result;
}

} // namespace time_warp

} // namespace gdautobot
