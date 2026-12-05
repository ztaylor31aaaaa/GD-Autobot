#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
// Undefine Windows macros that conflict with std::min/max
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <memory>
#include <vector>
#include <random>
#include <chrono>

#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/player_state.hpp"

// time_warp.hpp MUST be included at global scope to avoid namespace pollution
// when this header is included from inside nested namespaces
#include "physics_simulator/time_warp.hpp"

namespace gdautobot {

namespace gameplay_executor {

// State synchronization between simulated and actual game state

struct SyncConfig {
    float positionTolerance = 5.0f;      // Max position difference (pixels)
    float velocityTolerance = 3.0f;      // Max velocity difference
    float rotationTolerance = 0.05f;     // Max rotation difference (radians)
    int maxCorrectionTicks = 3;          // Max ticks to apply correction
    float correctionStrength = 0.5f;     // How aggressively to correct (0-1)
    bool enablePrediction = true;        // Predict future states
    int predictionHorizon = 5;           // Ticks to predict ahead
    bool logDesyncs = true;
};

struct SyncState {
    PlayerState simulated;
    PlayerState actual;
    PlayerState corrected;
    int tick = 0;
    float positionError = 0.0f;
    float velocityError = 0.0f;
    bool isSynced = true;
    int desyncCount = 0;
    int correctionTicksRemaining = 0;
};

class StateSync {
public:
    StateSync();
    ~StateSync() = default;

    // Initialize with config only
    void initialize(const SyncConfig& config = SyncConfig{});

    // Initialize with level data and physics simulator (legacy)
    void initialize(const LevelData& levelData, PhysicsSimulator* physicsSim);

    // Set physics simulator (for sync method)
    void setPhysicsSim(PhysicsSimulator* physicsSim) { m_physicsSim = physicsSim; }

    // Main sync function - compares simulated state with game state and corrects if needed
    // Returns true if in sync, false if desync requires recovery
    bool sync(PlayerState& simState, int currentTick);

    // Update with actual game state (called from game hook)
    void updateActualState(const PlayerState& actualState, int gameTick);

    // Update with simulated state (called from physics simulation)
    void updateSimulatedState(const PlayerState& simulatedState, int simTick);

    // Get corrected state for input scheduling
    PlayerState getCorrectedState() const { return m_syncState.corrected; }

    // Get sync status
    const SyncState& getSyncState() const { return m_syncState; }
    bool isSynced() const { return m_syncState.isSynced; }
    float getPositionError() const { return m_syncState.positionError; }
    float getVelocityError() const { return m_syncState.velocityError; }

    // Force synchronization (e.g., after recovery)
    void forceSync(const PlayerState& state);

    // Apply correction to simulated state
    PlayerState applyCorrection(const PlayerState& simulated) const;

    // Predict future state
    PlayerState predictState(int ticksAhead) const;

    // Get synchronization statistics
    struct SyncStats {
        int totalUpdates = 0;
        int desyncEvents = 0;
        int correctionsApplied = 0;
        float avgPositionError = 0.0f;
        float maxPositionError = 0.0f;
        float avgVelocityError = 0.0f;
        float maxVelocityError = 0.0f;
        float syncRatio = 1.0f;  // 0-1, fraction of time synced
    };

    const SyncStats& getStats() const { return m_stats; }
    void resetStats();

    // Configuration
    void setConfig(const SyncConfig& config) { m_config = config; }
    const SyncConfig& getConfig() const { return m_config; }

    // Callbacks
    void setDesyncCallback(std::function<void(const SyncState&)> callback) {
        m_desyncCallback = callback;
    }
    void setResyncCallback(std::function<void()> callback) {
        m_resyncCallback = callback;
    }

private:
    SyncConfig m_config;
    SyncState m_syncState;
    SyncStats m_stats;

    // Legacy sync members (used by cpp implementation)
    float m_syncTolerance = 5.0f;
    float m_velocityTolerance = 10.0f;
    float m_rotationTolerance = 0.1f;
    int m_maxDesyncFrames = 5;
    int m_desyncFrames = 0;
    double m_lastSyncTime = 0.0;
    double m_timeDrift = 0.0;
    const LevelData* m_levelData = nullptr;
    PhysicsSimulator* m_physicsSim = nullptr;

    // History for smoothing
    struct StateSnapshot {
        int tick = 0;
        PlayerState simulated;
        PlayerState actual;
        float posError = 0.0f;
        float velError = 0.0f;
    };
    std::vector<StateSnapshot> m_history;
    static constexpr int MAX_HISTORY = 60;  // 0.25 seconds at 240 TPS

    // Correction state
    PlayerState m_lastCorrection;
    int m_correctionTicks = 0;

    // Callbacks
    std::function<void(const SyncState&)> m_desyncCallback;
    std::function<void()> m_resyncCallback;

    // Internal methods
    void calculateErrors();
    void updateSyncStatus();
    void applyCorrectionLogic();
    void addToHistory(const StateSnapshot& snapshot);
    void smoothErrors();
    PlayerState interpolateStates(const PlayerState& a, const PlayerState& b, float t) const;

    // Error calculation helpers
    float calculatePositionError(const PlayerState& a, const PlayerState& b) const;
    float calculateVelocityError(const PlayerState& a, const PlayerState& b) const;
    float calculateRotationError(const PlayerState& a, const PlayerState& b) const;

    // Legacy methods
    PlayerState getGameState() const;
    void correctState(PlayerState& simState, const PlayerState& gameState);
};

// State predictor for ahead-of-time input scheduling
class StatePredictor {
public:
    StatePredictor();
    ~StatePredictor() = default;

    void initialize(PhysicsSimulator* physicsSim);

    // Predict state N ticks ahead given current state and planned inputs
    std::vector<PlayerState> predict(
        const PlayerState& currentState,
        const std::vector<TickInput>& plannedInputs,
        int horizon
    );

    // Predict with uncertainty (Monte Carlo)
    struct PredictionWithUncertainty {
        PlayerState meanState;
        float positionVariance = 0.0f;
        float velocityVariance = 0.0f;
        std::vector<PlayerState> samples;
    };

    PredictionWithUncertainty predictWithUncertainty(
        const PlayerState& currentState,
        const std::vector<TickInput>& plannedInputs,
        int horizon,
        int samples = 20
    );

    // Quick single-tick prediction
    PlayerState predictNext(const PlayerState& state, const TickInput& input) const;

private:
    PhysicsSimulator* m_physicsSim = nullptr;
    mutable std::mt19937 m_rng{std::random_device{}()};
};

// Frame interpolation for smooth visual synchronization
class FrameInterpolator {
public:
    struct InterpolatedState {
        float x = 0.0f;
        float y = 0.0f;
        float rotation = 0.0f;
        float scale = 1.0f;
        int8_t gameMode = 0;
        bool isDual = false;
    };

    FrameInterpolator();
    ~FrameInterpolator() = default;

    // Add physics state at specific tick
    void addState(int tick, const PlayerState& state);

    // Get interpolated state for render time (sub-tick)
    InterpolatedState getInterpolatedState(float renderTime) const;

    // Get interpolated state for specific tick fraction
    InterpolatedState getInterpolatedState(int tick, float subTick) const;

    // Clear old states
    void clearBeforeTick(int tick);

private:
    struct KeyFrame {
        int tick = 0;
        PlayerState state;
    };
    std::vector<KeyFrame> m_keyFrames;
    static constexpr int MAX_KEYFRAES = 120;

    InterpolatedState interpolate(const PlayerState& a, const PlayerState& b, float t) const;
    float easeInOut(float t) const;
};

} // namespace gameplay_executor

} // namespace gdautobot