#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <atomic>
#include <mutex>

#include "input_scheduler.hpp"
#include "recovery_manager.hpp"
#include "state_sync.hpp"
#include "replay_player.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/pathfinder.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace gameplay_executor {

// Forward declarations for modules
class InputScheduler;
class RecoveryManager;
class StateSync;
class ReplayPlayer;
class PhysicsSimulator;
class Pathfinder;
class DifficultyOptimizer;

// Gameplay execution modes
enum class ExecutionMode {
    Auto,      // Fully automatic: solve + execute
    Manual,    // Manual play with bot assistance
    Learn,     // Record player inputs for training
    Replay     // Play back recorded inputs
};

// Bot state
enum class BotState {
    Stopped,
    Analyzing,
    Searching,
    Executing,
    Paused,
    Recovering,
    Failed
};

// Execution configuration
struct ExecutionConfig {
    ExecutionMode mode = ExecutionMode::Auto;
    bool autoRestart = true;
    int maxRetries = 3;
    float retryDelay = 1.0f;  // seconds
    bool syncPhysics = true;
    int maxDesyncTicks = 5;
    bool enableRecovery = true;
    bool recordReplay = true;
    float timeScale = 1.0f;
};

// Execution statistics
struct ExecutionStats {
    int totalAttempts = 0;
    int successfulRuns = 0;
    int deaths = 0;
    int recoveries = 0;
    int desyncs = 0;
    float totalTime = 0.0f;
    float bestProgress = 0.0f;
    int currentAttempt = 0;
    int64_t startTime = 0;
    int64_t lastDeathTime = 0;
};

// Callbacks for game integration
struct ExecutionCallbacks {
    std::function<void(BotState)> onStateChange;
    std::function<void(float)> onProgress;  // 0-1
    std::function<void(const ExecutionStats&)> onStatsUpdate;
    std::function<void(const std::string&)> onLog;
    std::function<bool()> shouldStop;  // Return true to stop execution
    std::function<void(const PlayerState&, const TickInput&)> onInput;
    std::function<void()> onLevelComplete;
    std::function<void(int tick, const PlayerState&)> onDeath;
};

// Main gameplay executor class
class GameplayExecutor {
public:
    GameplayExecutor();
    ~GameplayExecutor();

    // Initialize with level data and config
    bool initialize(const LevelData& levelData, const ExecutionConfig& config);

    // Start/stop execution
    bool start();
    void stop();
    void pause();
    void resume();

    // Update called each frame/tick
    void update(float deltaTime);

    // Set callbacks
    void setCallbacks(const ExecutionCallbacks& callbacks);

    // Get current state
    BotState getState() const { return m_state; }
    const ExecutionStats& getStats() const { return m_stats; }
    const ExecutionConfig& getConfig() const { return m_config; }

    // Route management
    void setRoute(const SearchResult& route);
    const SearchResult* getCurrentRoute() const;
    bool hasRoute() const { return m_currentRoute.has_value(); }

    // Manual input injection (for Manual/Learn modes)
    void injectInput(const TickInput& input);

    // Replay controls
    void loadReplay(const replay_gen::ReplayData& replay);
    void saveReplay(const std::string& path);

    // Settings
    void setTimeScale(float scale);
    void setMaxRetries(int retries);
    void setAutoRestart(bool enabled);

private:
    // Internal state
    BotState m_state = BotState::Stopped;
    ExecutionConfig m_config;
    ExecutionStats m_stats;
    ExecutionCallbacks m_callbacks;

    // Level and route
    LevelData m_levelData;
    std::optional<SearchResult> m_currentRoute;
    std::optional<replay_gen::ReplayData> m_currentReplay;

    // Modules
    std::unique_ptr<InputScheduler> m_inputScheduler;
    std::unique_ptr<RecoveryManager> m_recoveryManager;
    std::unique_ptr<StateSync> m_stateSync;
    std::unique_ptr<ReplayPlayer> m_replayPlayer;
    std::unique_ptr<PhysicsSimulator> m_physicsSim;
    std::unique_ptr<Pathfinder> m_pathfinder;
    std::unique_ptr<DifficultyOptimizer> m_difficultyOptimizer;

    // Timing
    int64_t m_tickCount = 0;
    float m_accumulatedTime = 0.0f;
    float m_physicsDt = 1.0f / 240.0f;

    // Player state
    PlayerState m_playerState;
    PlayerState m_lastSyncedState;

    // Thread safety
    mutable std::mutex m_mutex;
    std::atomic<bool> m_running{false};

    // Internal methods
    void changeState(BotState newState);
    void analyzeLevel();
    bool searchRoute();
    bool executeTick();
    void handleDeath(int tick);
    void handleDesync();
    void attemptRecovery();
    void completeLevel();
    void updateStats();
    void checkCallbacks();
};

// Global executor instance (for hook access)
GameplayExecutor& getGlobalExecutor();

} // namespace gameplay_executor

} // namespace gdautobot