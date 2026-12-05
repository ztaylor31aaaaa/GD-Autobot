// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <optional>

#include "recovery_manager.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/collision.hpp"
#include "pathfinder/pathfinder.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace gameplay_executor {

RecoveryManager::RecoveryManager() = default;

void RecoveryManager::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim, Pathfinder* pathfinder) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
    m_pathfinder = pathfinder;
    m_stats = RecoveryStats{};
    m_attempts.clear();
    m_checkpoints.clear();
    m_lastCheckpointTick = -1;
    m_consecutiveFailures = 0;
    m_currentRecovery.reset();
}

void RecoveryManager::registerCheckpoint(int tick, const PlayerState& state, const std::vector<TickInput>& remainingInputs) {
    if (!m_config.useCheckpoints) return;

    Checkpoint cp;
    cp.tick = tick;
    cp.state = state;
    cp.remainingInputs = remainingInputs;
    cp.progress = (m_levelData && m_levelData->length > 0) ?
        static_cast<float>(tick) / m_levelData->length : 0.0f;

    m_checkpoints.push_back(cp);
    m_lastCheckpointTick = tick;

    // Keep only recent checkpoints (max 10)
    if (m_checkpoints.size() > 10) {
        m_checkpoints.erase(m_checkpoints.begin());
    }
}

RecoveryManager::RecoveryAction RecoveryManager::handleDeath(int deathTick, const PlayerState& deathState) {
    m_stats.totalDeaths++;
    m_consecutiveFailures++;

    RecoveryAttempt attempt;
    attempt.attemptNumber = m_stats.totalDeaths;
    attempt.deathTick = deathTick;
    attempt.deathState = deathState;
    attempt.timestamp = std::chrono::steady_clock::now();

    auto recoveryPoint = findRecoveryPoint(deathTick);
    if (!recoveryPoint.has_value()) {
        attempt.succeeded = false;
        attempt.failureReason = "No recovery point found";
        recordAttempt(attempt);
        return RecoveryAction{RecoveryStrategy::Manual, PlayerState{}, {}, true, "No recovery point available"};
    }

    // Try recovery strategies in order of preference
    switch (m_config.defaultStrategy) {
        case RecoveryStrategy::Resume:
            if (tryResume(recoveryPoint.value())) {
                attempt.succeeded = true;
                attempt.recoveryTicks = deathTick - recoveryPoint->tick;
                recordAttempt(attempt);
                return m_currentRecovery.value();
            }
            [[fallthrough]];
        case RecoveryStrategy::Rewind:
            if (tryRewind(recoveryPoint.value(), m_config.adaptiveRewind ? calculateAdaptiveRewind() : m_config.rewindTicks)) {
                attempt.succeeded = true;
                attempt.recoveryTicks = deathTick - recoveryPoint->tick;
                recordAttempt(attempt);
                return m_currentRecovery.value();
            }
            [[fallthrough]];
        case RecoveryStrategy::Replan:
            if (tryReplan(recoveryPoint.value())) {
                attempt.succeeded = true;
                attempt.recoveryTicks = deathTick - recoveryPoint->tick;
                recordAttempt(attempt);
                return m_currentRecovery.value();
            }
            [[fallthrough]];
        case RecoveryStrategy::ReplanFromStart:
            if (tryReplanFromStart()) {
                attempt.succeeded = true;
                attempt.recoveryTicks = deathTick;
                recordAttempt(attempt);
                return m_currentRecovery.value();
            }
            [[fallthrough]];
        case RecoveryStrategy::Checkpoint:
            if (tryCheckpointRecovery()) {
                attempt.succeeded = true;
                attempt.recoveryTicks = deathTick - recoveryPoint->tick;
                recordAttempt(attempt);
                return m_currentRecovery.value();
            }
            break;
        case RecoveryStrategy::Manual:
            break;
    }

    attempt.succeeded = false;
    attempt.failureReason = "All recovery strategies exhausted";
    recordAttempt(attempt);
    return RecoveryAction{RecoveryStrategy::Manual, PlayerState{}, {}, true, "All recovery strategies failed"};
}

RecoveryManager::RecoveryAction RecoveryManager::handleDesync(int currentTick, const PlayerState& expectedState, const PlayerState& actualState) {
    m_stats.desyncs++;

    // For desync, we typically want to rewind a bit and resync
    RecoveryAction action;
    action.strategy = RecoveryStrategy::Rewind;
    action.resumeState = actualState;
    action.shouldRestart = false;
    action.message = "Desync detected, rewinding to resync";

    // Find a checkpoint near the desync point
    auto recoveryPoint = findRecoveryPoint(currentTick - m_config.rewindTicks);
    if (recoveryPoint.has_value()) {
        action.resumeState = recoveryPoint->state;
        action.newInputs = recoveryPoint->remainingInputs;
    }

    m_currentRecovery = action;
    return action;
}

bool RecoveryManager::attemptRecovery(const RecoveryAction& action) {
    if (!m_currentRecovery.has_value()) return false;
    return m_currentRecovery->strategy != RecoveryStrategy::Manual;
}

bool RecoveryManager::canRecover() const {
    return m_stats.failedRecoveries < m_config.maxRecoveryAttempts;
}

auto RecoveryManager::getBestRecoveryPoint() const -> std::optional<RecoveryPoint> {
    if (m_checkpoints.empty()) return std::nullopt;

    // Return the most recent checkpoint
    const auto& cp = m_checkpoints.back();
    RecoveryPoint rp;
    rp.tick = cp.tick;
    rp.state = cp.state;
    rp.remainingInputs = cp.remainingInputs;
    rp.progress = cp.progress;
    rp.deathCount = m_stats.totalDeaths;
    return rp;
}

void RecoveryManager::clearHistory() {
    m_attempts.clear();
    m_checkpoints.clear();
    m_stats = RecoveryStats{};
    m_consecutiveFailures = 0;
    m_lastCheckpointTick = -1;
}

bool RecoveryManager::saveRecoveryData(const std::string& path) const {
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;

    file.write(reinterpret_cast<const char*>(&m_stats.totalDeaths), sizeof(int));
    file.write(reinterpret_cast<const char*>(&m_stats.totalRecoveries), sizeof(int));
    file.write(reinterpret_cast<const char*>(&m_stats.successfulRecoveries), sizeof(int));
    file.write(reinterpret_cast<const char*>(&m_stats.failedRecoveries), sizeof(int));

    return true;
}

bool RecoveryManager::loadRecoveryData(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    file.read(reinterpret_cast<char*>(&m_stats.totalDeaths), sizeof(int));
    file.read(reinterpret_cast<char*>(&m_stats.totalRecoveries), sizeof(int));
    file.read(reinterpret_cast<char*>(&m_stats.successfulRecoveries), sizeof(int));
    file.read(reinterpret_cast<char*>(&m_stats.failedRecoveries), sizeof(int));

    return true;
}

auto RecoveryManager::findRecoveryPoint(int deathTick) const -> std::optional<RecoveryPoint> {
    // First try to find a checkpoint before death
    for (auto it = m_checkpoints.rbegin(); it != m_checkpoints.rend(); ++it) {
        if (it->tick < deathTick) {
            RecoveryPoint rp;
            rp.tick = it->tick;
            rp.state = it->state;
            rp.remainingInputs = it->remainingInputs;
            rp.progress = it->progress;
            rp.deathCount = m_stats.totalDeaths;
            return rp;
        }
    }

    // If no checkpoint, try the start position
    if (m_levelData) {
        RecoveryPoint rp;
        rp.tick = 0;
        rp.state = m_levelData->getStartPosition();
        rp.progress = 0.0f;
        rp.deathCount = m_stats.totalDeaths;
        return rp;
    }

    return std::nullopt;
}

bool RecoveryManager::tryResume(const RecoveryPoint& point) {
    // Just resume from the recovery point
    m_currentRecovery = RecoveryAction{};
    m_currentRecovery->strategy = RecoveryStrategy::Resume;
    m_currentRecovery->resumeState = point.state;
    m_currentRecovery->newInputs = point.remainingInputs;
    return true;
}

bool RecoveryManager::tryRewind(const RecoveryPoint& point, int rewindTicks) {
    // Find a checkpoint further back
    int targetTick = std::max(0, point.tick - rewindTicks);

    for (auto it = m_checkpoints.rbegin(); it != m_checkpoints.rend(); ++it) {
        if (it->tick <= targetTick) {
            m_currentRecovery = RecoveryAction{};
            m_currentRecovery->strategy = RecoveryStrategy::Rewind;
            m_currentRecovery->resumeState = it->state;
            m_currentRecovery->newInputs = it->remainingInputs;
            return true;
        }
    }

    return false;
}

bool RecoveryManager::tryReplan(const RecoveryPoint& point) {
    if (!m_pathfinder || !m_physicsSim || !m_levelData) return false;

    // Search for new path from recovery point
    auto result = m_pathfinder->findPath(point.state, point.tick, 5000);
    if (result.found) {
        m_currentRecovery = RecoveryAction{};
        m_currentRecovery->strategy = RecoveryStrategy::Replan;
        m_currentRecovery->resumeState = point.state;
        m_currentRecovery->newInputs = result.bestInputs;
        return true;
    }

    return false;
}

bool RecoveryManager::tryReplanFromStart() {
    if (!m_pathfinder || !m_physicsSim || !m_levelData) return false;

    PlayerState startState;
    startState.reset();
    startState.x = m_levelData->getStartPosition().x;
    startState.y = m_levelData->getStartPosition().y;

    auto result = m_pathfinder->findPath(startState, 0, 10000);
    if (result.found) {
        m_currentRecovery = RecoveryAction{};
        m_currentRecovery->strategy = RecoveryStrategy::ReplanFromStart;
        m_currentRecovery->resumeState = startState;
        m_currentRecovery->newInputs = result.bestInputs;
        m_currentRecovery->shouldRestart = true;
        return true;
    }

    return false;
}

bool RecoveryManager::tryCheckpointRecovery() {
    if (m_checkpoints.empty()) return false;

    // Use the most recent checkpoint
    const auto& cp = m_checkpoints.back();
    m_currentRecovery = RecoveryAction{};
    m_currentRecovery->strategy = RecoveryStrategy::Checkpoint;
    m_currentRecovery->resumeState = cp.state;
    m_currentRecovery->newInputs = cp.remainingInputs;
    return true;
}

void RecoveryManager::recordAttempt(const RecoveryAttempt& attempt) {
    m_attempts.push_back(attempt);
    if (m_attempts.size() > 100) {
        m_attempts.erase(m_attempts.begin());
    }

    if (attempt.succeeded) {
        m_stats.successfulRecoveries++;
        m_consecutiveFailures = 0;
    } else {
        m_stats.failedRecoveries++;
    }
    m_stats.totalRecoveries = m_stats.successfulRecoveries + m_stats.failedRecoveries;

    // Update average recovery time
    float totalRecoveryTicks = 0;
    for (const auto& a : m_attempts) {
        totalRecoveryTicks += a.recoveryTicks;
    }
    m_stats.avgRecoveryTime = m_attempts.empty() ? 0.0f : totalRecoveryTicks / m_attempts.size() / 240.0f; // Convert to seconds
}

void RecoveryManager::updateCheckpoints(int currentTick, const PlayerState& state, const std::vector<TickInput>& remainingInputs) {
    if (!m_config.useCheckpoints) return;

    if (currentTick - m_lastCheckpointTick >= m_config.checkpointInterval) {
        registerCheckpoint(currentTick, state, remainingInputs);
    }
}

RecoveryManager::RecoveryTestResult RecoveryManager::monteCarloTestRecovery(
    const PlayerState& startState,
    const std::vector<TickInput>& inputs,
    int samples
) {
    RecoveryTestResult result;
    int successes = 0;
    int totalTicks = 0;

    for (int i = 0; i < samples; ++i) {
        PlayerState state = startState;
        // Add small random noise to initial conditions
        state.x += (rand() / (float)RAND_MAX - 0.5f) * 0.1f;
        state.y += (rand() / (float)RAND_MAX - 0.5f) * 0.1f;
        state.xVel += (rand() / (float)RAND_MAX - 0.5f) * 0.05f;
        state.yVel += (rand() / (float)RAND_MAX - 0.5f) * 0.05f;

        bool died = false;
        int tick = 0;
        for (const auto& input : inputs) {
            SimResult simResult = m_physicsSim->step(state, input, state.holding, m_physicsSim->getPhysicsDt());
            if (state.dead || simResult.died) {
                died = true;
                break;
            }
            tick++;
        }

        if (!died) {
            successes++;
            if (!result.workingInputs.empty() || true) {  // Store first working input sequence
                result.workingInputs = inputs;
            }
        }
        totalTicks += tick;
    }

    result.success = (successes > 0);
    result.survivalRate = static_cast<float>(successes) / samples;
    result.ticksSurvived = totalTicks / samples;

    return result;
}

int RecoveryManager::calculateAdaptiveRewind() const {
    int baseRewind = m_config.rewindTicks;
    return baseRewind + m_consecutiveFailures * 30;  // Increase by 30 ticks per failure
}

// DesyncDetector implementation
DesyncDetector::DesyncDetector() = default;

void DesyncDetector::setThreshold(float positionThreshold, float velocityThreshold) {
    m_positionThreshold = positionThreshold;
    m_velocityThreshold = velocityThreshold;
}

DesyncDetector::DesyncInfo DesyncDetector::checkDesync(int tick, const PlayerState& expected, const PlayerState& actual) {
    DesyncInfo info;
    info.tick = tick;

    float dx = std::abs(expected.x - actual.x);
    float dy = std::abs(expected.y - actual.y);
    info.positionDiff = std::sqrt(dx*dx + dy*dy);

    float dvx = std::abs(expected.xVel - actual.xVel);
    float dvy = std::abs(expected.yVel - actual.yVel);
    info.velocityDiff = std::sqrt(dvx*dvx + dvy*dvy);

    info.desynced = (info.positionDiff > m_positionThreshold || info.velocityDiff > m_velocityThreshold);

    if (info.desynced) {
        m_consecutiveDesyncs++;
        info.details = "Pos diff: " + std::to_string(info.positionDiff) + ", Vel diff: " + std::to_string(info.velocityDiff);
    } else {
        m_consecutiveDesyncs = 0;
    }

    m_history.push_back(info);
    if (m_history.size() > 100) {
        m_history.erase(m_history.begin());
    }

    return info;
}

void DesyncDetector::reset() {
    m_consecutiveDesyncs = 0;
    m_history.clear();
}

bool DesyncDetector::isDesynced(const DesyncInfo& info) const {
    return info.desynced && m_consecutiveDesyncs >= m_maxDesyncTicks;
}

} // namespace gameplay_executor

} // namespace gdautobot