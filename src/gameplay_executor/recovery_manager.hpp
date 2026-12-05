#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <optional>
#include <chrono>

#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/pathfinder.hpp"
#include "level_analyzer/level_analyzer.hpp"

// Forward declarations
namespace gdautobot {
namespace gameplay_executor {
class GameplayExecutor;
struct ExecutionConfig;
}
}

namespace gdautobot {

namespace gameplay_executor {

// Recovery management for handling deaths and desyncs

struct RecoveryPoint {
    int tick = 0;
    PlayerState state;
    std::vector<TickInput> remainingInputs;
    float progress = 0.0f;  // 0-1
    int deathCount = 0;
};

struct RecoveryAttempt {
    int attemptNumber = 0;
    int deathTick = 0;
    PlayerState deathState;
    bool succeeded = false;
    int recoveryTicks = 0;
    std::string failureReason;
    std::chrono::steady_clock::time_point timestamp;
};

enum class RecoveryStrategy {
    Resume,           // Continue from last checkpoint
    Rewind,           // Rewind to before death and retry
    Replan,           // Re-search from death state
    ReplanFromStart,  // Full re-search from level start
    Checkpoint,       // Use saved checkpoint
    Manual            // Wait for manual intervention
};

struct RecoveryConfig {
    RecoveryStrategy defaultStrategy = RecoveryStrategy::Rewind;
    int maxRecoveryAttempts = 3;
    int rewindTicks = 60;           // Ticks to rewind (default 0.25s at 240 TPS)
    float maxRecoveryTime = 5.0f;   // Max time to spend on recovery (seconds)
    bool useCheckpoints = true;
    int checkpointInterval = 240;   // Ticks between checkpoints (1 second)
    bool adaptiveRewind = true;     // Increase rewind on repeated failures
    float desyncThreshold = 10.0f;  // Position difference to trigger desync recovery
    bool enableMonteCarlo = true;   // Test multiple recovery paths
};

class RecoveryManager {
public:
    RecoveryManager();
    ~RecoveryManager() = default;

    // Initialize with level data and physics simulator
    void initialize(const LevelData& levelData, PhysicsSimulator* physicsSim, Pathfinder* pathfinder);

    // Set configuration
    void setConfig(const RecoveryConfig& config) { m_config = config; }
    const RecoveryConfig& getConfig() const { return m_config; }

    // Register a checkpoint
    void registerCheckpoint(int tick, const PlayerState& state, const std::vector<TickInput>& remainingInputs);

    // Handle death - returns recovery action
    struct RecoveryAction {
        RecoveryStrategy strategy = RecoveryStrategy::Resume;
        PlayerState resumeState;
        std::vector<TickInput> newInputs;
        bool shouldRestart = false;
        std::string message;
    };

    RecoveryAction handleDeath(int deathTick, const PlayerState& deathState);

    // Handle desync
    RecoveryAction handleDesync(int currentTick, const PlayerState& expectedState, const PlayerState& actualState);

    // Attempt recovery with given strategy
    bool attemptRecovery(const RecoveryAction& action);

    // Get recovery statistics
    struct RecoveryStats {
        int totalDeaths = 0;
        int totalRecoveries = 0;
        int successfulRecoveries = 0;
        int failedRecoveries = 0;
        int totalRewinds = 0;
        int totalReplans = 0;
        int desyncs = 0;
        float avgRecoveryTime = 0.0f;
        std::vector<RecoveryAttempt> recentAttempts;
    };

    const RecoveryStats& getStats() const { return m_stats; }

    // Check if recovery is possible
    bool canRecover() const;

    // Get best recovery point
    std::optional<RecoveryPoint> getBestRecoveryPoint() const;

    // Clear recovery history
    void clearHistory();

    // Save/load recovery data
    bool saveRecoveryData(const std::string& path) const;
    bool loadRecoveryData(const std::string& path);

private:
    RecoveryConfig m_config;
    RecoveryStats m_stats;

    // Level and simulation
    const LevelData* m_levelData = nullptr;
    PhysicsSimulator* m_physicsSim = nullptr;
    Pathfinder* m_pathfinder = nullptr;

    // Checkpoints
    struct Checkpoint {
        int tick = 0;
        PlayerState state;
        std::vector<TickInput> remainingInputs;
        float progress = 0.0f;
    };
    std::vector<Checkpoint> m_checkpoints;
    int m_lastCheckpointTick = -1;

    // Recovery history
    std::vector<RecoveryAttempt> m_attempts;
    int m_consecutiveFailures = 0;

    // Current recovery state
    std::optional<RecoveryAction> m_currentRecovery;

    // Internal methods
    std::optional<RecoveryPoint> findRecoveryPoint(int deathTick) const;
    bool tryResume(const RecoveryPoint& point);
    bool tryRewind(const RecoveryPoint& point, int rewindTicks);
    bool tryReplan(const RecoveryPoint& point);
    bool tryReplanFromStart();
    bool tryCheckpointRecovery();

    void recordAttempt(const RecoveryAttempt& attempt);
    void updateCheckpoints(int currentTick, const PlayerState& state, const std::vector<TickInput>& remainingInputs);

    // Monte Carlo testing for recovery paths
    struct RecoveryTestResult {
        bool success = false;
        float survivalRate = 0.0f;
        int ticksSurvived = 0;
        std::vector<TickInput> workingInputs;
    };

    RecoveryTestResult monteCarloTestRecovery(
        const PlayerState& startState,
        const std::vector<TickInput>& inputs,
        int samples = 50
    );

    // Adaptive rewind calculation
    int calculateAdaptiveRewind() const;
};

// Desync detection and correction
class DesyncDetector {
public:
    struct DesyncInfo {
        bool desynced = false;
        float positionDiff = 0.0f;
        float velocityDiff = 0.0f;
        int tick = 0;
        std::string details;
    };

    DesyncDetector();

    void setThreshold(float positionThreshold, float velocityThreshold);
    void setMaxAllowedDesyncTicks(int ticks) { m_maxDesyncTicks = ticks; }

    // Check for desync between expected and actual state
    DesyncInfo checkDesync(int tick, const PlayerState& expected, const PlayerState& actual);

    // Get desync history
    const std::vector<DesyncInfo>& getHistory() const { return m_history; }

    // Reset detector
    void reset();

private:
    float m_positionThreshold = 10.0f;
    float m_velocityThreshold = 5.0f;
    int m_maxDesyncTicks = 5;
    int m_consecutiveDesyncs = 0;
    std::vector<DesyncInfo> m_history;

    bool isDesynced(const DesyncInfo& info) const;
};

} // namespace gameplay_executor

} // namespace gdautobot