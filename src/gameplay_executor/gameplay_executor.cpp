// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <chrono>
#include <algorithm>
#include <vector>
#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <optional>
#include <fstream>
#include <sstream>
#include <random>

#include "gameplay_executor.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/pathfinder.hpp"
#include "pathfinder/replay_gen.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace gameplay_executor {

GameplayExecutor::GameplayExecutor()
    : m_state(BotState::Stopped)
    , m_tickCount(0)
    , m_accumulatedTime(0.0f)
    , m_physicsDt(1.0f / 240.0f)
    , m_running(false) {
}

GameplayExecutor::~GameplayExecutor() = default;

bool GameplayExecutor::initialize(const LevelData& levelData, const ExecutionConfig& config) {
    m_levelData = levelData;
    m_config = config;

    // Initialize physics simulator
    m_physicsSim = std::make_unique<PhysicsSimulator>();
    m_physicsSim->initialize(levelData);

    // Initialize pathfinder
    m_pathfinder = std::make_unique<Pathfinder>();
    m_pathfinder->initialize(levelData, m_physicsSim.get(), nullptr);

    // Initialize difficulty optimizer
    m_difficultyOptimizer = std::make_unique<DifficultyOptimizer>();
    m_difficultyOptimizer->initialize(levelData, m_physicsSim.get());

    // Initialize input scheduler
    m_inputScheduler = std::make_unique<InputScheduler>();

    // Initialize recovery manager
    m_recoveryManager = std::make_unique<RecoveryManager>();
    m_recoveryManager->initialize(levelData, m_physicsSim.get(), m_pathfinder.get());

    // Initialize state sync
    m_stateSync = std::make_unique<StateSync>();
    m_stateSync->initialize();

    // Initialize replay player
    m_replayPlayer = std::make_unique<ReplayPlayer>();

    // Reset player state to level start
    m_playerState = levelData.getStartPosition();
    m_playerState.reset();
    m_lastSyncedState = m_playerState;

    // Reset stats
    m_stats = ExecutionStats{};
    m_stats.startTime = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    return true;
}

bool GameplayExecutor::start() {
    if (m_state == BotState::Executing) return false;

    m_running = true;
    m_tickCount = 0;
    m_accumulatedTime = 0.0f;

    if (m_config.mode == ExecutionMode::Auto) {
        // Search for route if not already set
        if (!m_currentRoute.has_value()) {
            changeState(BotState::Analyzing);
            analyzeLevel();
            if (!searchRoute()) {
                changeState(BotState::Failed);
                return false;
            }
        }
        changeState(BotState::Executing);
    } else if (m_config.mode == ExecutionMode::Replay) {
        if (!m_currentReplay.has_value()) {
            return false;
        }
        changeState(BotState::Executing);
    } else {
        changeState(BotState::Executing);
    }

    m_stats.currentAttempt++;
    m_stats.totalAttempts++;

    return true;
}

void GameplayExecutor::stop() {
    m_running = false;
    changeState(BotState::Stopped);
    m_tickCount = 0;
    m_accumulatedTime = 0.0f;
}

void GameplayExecutor::pause() {
    if (m_state == BotState::Executing || m_state == BotState::Searching) {
        changeState(BotState::Paused);
    }
}

void GameplayExecutor::resume() {
    if (m_state == BotState::Paused) {
        changeState(BotState::Executing);
    }
}

void GameplayExecutor::update(float deltaTime) {
    if (!m_running || m_state != BotState::Executing) return;

    // Scale delta time
    deltaTime *= m_config.timeScale;

    // Accumulate time for fixed timestep
    m_accumulatedTime += deltaTime;

    // Process fixed timesteps (240 TPS)
    while (m_accumulatedTime >= m_physicsDt) {
        if (!executeTick()) break;
        m_accumulatedTime -= m_physicsDt;
    }

    // Update stats
    updateStats();
    checkCallbacks();
}

void GameplayExecutor::setCallbacks(const ExecutionCallbacks& callbacks) {
    m_callbacks = callbacks;
}

void GameplayExecutor::setRoute(const SearchResult& route) {
    m_currentRoute = route;
}

const SearchResult* GameplayExecutor::getCurrentRoute() const {
    if (m_currentRoute.has_value()) return &m_currentRoute.value();
    return nullptr;
}

void GameplayExecutor::injectInput(const TickInput& input) {
    if (m_config.mode == ExecutionMode::Manual || m_config.mode == ExecutionMode::Learn) {
        // Apply input immediately
        gdautobot::SimResult result = m_physicsSim->step(m_playerState, input, input.held, m_physicsDt);
        m_tickCount++;

        // Call input callback
        if (m_callbacks.onInput) {
            m_callbacks.onInput(m_playerState, input);
        }

        // Check for death
        if (result.died) {
            handleDeath(m_tickCount);
        }
    }
}

void GameplayExecutor::loadReplay(const ReplayData& replay) {
    m_currentReplay = replay;
    m_replayPlayer->loadReplay(replay);
}

void GameplayExecutor::saveReplay(const std::string& path) {
    if (m_currentReplay.has_value()) {
        replay_gen::exportReplayBinary(m_currentReplay.value(), path);
    }
}

void GameplayExecutor::setTimeScale(float scale) {
    m_config.timeScale = std::max(0.01f, scale);
}

void GameplayExecutor::setMaxRetries(int retries) {
    m_config.maxRetries = std::max(0, retries);
}

void GameplayExecutor::setAutoRestart(bool enabled) {
    m_config.autoRestart = enabled;
}

void GameplayExecutor::changeState(BotState newState) {
    BotState oldState = m_state;
    m_state = newState;

    if (m_callbacks.onStateChange) {
        m_callbacks.onStateChange(newState);
    }
}

void GameplayExecutor::analyzeLevel() {
    // Level analysis is done during initialization
    // This could be extended to do more detailed analysis
}

bool GameplayExecutor::searchRoute() {
    changeState(BotState::Searching);

    if (!m_pathfinder) return false;

    SearchResult result = m_pathfinder->findPath(m_playerState, m_tickCount, 10000);

    if (result.found) {
        m_currentRoute = result;
        m_inputScheduler->createSchedule(result);
        return true;
    }

    return false;
}

bool GameplayExecutor::executeTick() {
    if (!m_running || m_state != BotState::Executing) return false;

    TickInput input;

    if (m_config.mode == ExecutionMode::Auto) {
        // Get next input from scheduler
        auto nextInput = m_inputScheduler->getNextInput(m_tickCount * m_physicsDt);
        if (nextInput.has_value()) {
            input = nextInput.value();
        }
    } else if (m_config.mode == ExecutionMode::Replay) {
        // Get input from replay player
        if (m_replayPlayer && m_currentReplay.has_value()) {
            auto frame = m_replayPlayer->getCurrentFrame();
            if (frame.has_value()) {
                input.presses = frame->input.presses;
                input.held = frame->input.held;
            }
        }
    }

    // Apply input to physics simulation
    gdautobot::SimResult result = m_physicsSim->step(m_playerState, input, input.held, m_physicsDt);
    bool alive = !result.died;

    // Call input callback
    if (m_callbacks.onInput) {
        m_callbacks.onInput(m_playerState, input);
    }

    // Update replay player
    if (m_replayPlayer) {
        m_replayPlayer->update(m_physicsDt);
    }

    // Check for death
    if (!alive) {
        handleDeath(m_tickCount);
        return false;
    }

    // Sync with actual game state (if available)
    // This would be called from game hook with actual state
    // m_stateSync->updateActualState(actualState, m_tickCount);

    m_tickCount++;

    // Update progress callback
    if (m_callbacks.onProgress && !m_levelData.levelName.empty()) {
        // Estimate progress based on tick count vs expected level length
        float progress = std::min(1.0f, static_cast<float>(m_tickCount) / 10000.0f);
        m_callbacks.onProgress(progress);
    }

    // Check if level complete (simplified)
    if (m_tickCount > 10000) {  // Max level length
        completeLevel();
        return false;
    }

    return true;
}

void GameplayExecutor::handleDeath(int tick) {
    m_stats.deaths++;
    m_stats.lastDeathTime = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    if (m_callbacks.onDeath) {
        m_callbacks.onDeath(tick, m_playerState);
    }

    if (m_config.enableRecovery && m_recoveryManager) {
        changeState(BotState::Recovering);
        attemptRecovery();
    } else if (m_config.autoRestart && m_stats.currentAttempt < m_config.maxRetries) {
        // Restart from beginning
        m_playerState = m_levelData.getStartPosition();
        m_playerState.reset();
        m_tickCount = 0;
        m_accumulatedTime = 0.0f;
        m_inputScheduler->reset();
        start();
    } else {
        changeState(BotState::Failed);
    }
}

void GameplayExecutor::handleDesync() {
    m_stats.desyncs++;

    if (m_config.enableRecovery && m_recoveryManager) {
        attemptRecovery();
    }
}

void GameplayExecutor::attemptRecovery() {
    if (!m_recoveryManager) {
        changeState(BotState::Failed);
        return;
    }

    auto action = m_recoveryManager->handleDeath(m_tickCount, m_playerState);

    if (action.shouldRestart) {
        // Full restart
        PlayerState startState = m_levelData.getStartPosition();
        m_playerState.reset();
        m_playerState.x = startState.x;
        m_playerState.y = startState.y;
        m_tickCount = 0;
        m_accumulatedTime = 0.0f;
        m_inputScheduler->reset();
        changeState(BotState::Executing);
    } else if (!action.newInputs.empty()) {
        // Resume with new inputs
        m_playerState = action.resumeState;
        SearchResult result;
        result.found = true;
        result.timeout = false;
        result.bestInputs = action.newInputs;
        result.finalState = action.resumeState;
        result.bestScore = 0.0f;
        result.nodesExplored = 0;
        result.maxDepthReached = static_cast<int>(m_tickCount);
        result.searchTime = std::chrono::milliseconds(0);
        result.algorithmUsed = "recovery";
        m_inputScheduler.get()->createScheduleFromReplay(
            replay_gen::generateReplay(
                result,
                m_levelData,
                m_physicsSim.get()
            )
        );
        changeState(BotState::Executing);
        m_stats.recoveries++;
    } else {
        changeState(BotState::Failed);
    }
}

void GameplayExecutor::completeLevel() {
    m_stats.successfulRuns++;
    m_stats.bestProgress = 1.0f;

    if (m_callbacks.onLevelComplete) {
        m_callbacks.onLevelComplete();
    }

    changeState(BotState::Stopped);
}

void GameplayExecutor::updateStats() {
    m_stats.totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count() / 1000.0f -
        m_stats.startTime;

    if (m_callbacks.onStatsUpdate) {
        m_callbacks.onStatsUpdate(m_stats);
    }
}

void GameplayExecutor::checkCallbacks() {
    if (m_callbacks.shouldStop && m_callbacks.shouldStop()) {
        stop();
    }
}

// Global executor instance
static std::unique_ptr<GameplayExecutor> g_executor;

GameplayExecutor& getGlobalExecutor() {
    if (!g_executor) {
        g_executor = std::make_unique<GameplayExecutor>();
    }
    return *g_executor;
}

} // namespace gameplay_executor

} // namespace gdautobot
