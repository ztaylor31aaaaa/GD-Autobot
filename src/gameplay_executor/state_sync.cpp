// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <vector>
#include <chrono>
#include <memory>
#include <limits>
#include <numbers>

#include "state_sync.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/time_warp.hpp"
#include "level_analyzer/level_analyzer.hpp"

// StateSync implementation
gdautobot::gameplay_executor::StateSync::StateSync()
    : m_syncTolerance(5.0f)
    , m_velocityTolerance(10.0f)
    , m_rotationTolerance(0.1f)
    , m_maxDesyncFrames(5)
    , m_desyncFrames(0)
    , m_lastSyncTime(0.0)
    , m_timeDrift(0.0)
    , m_levelData(nullptr)
    , m_physicsSim(nullptr) {}

gdautobot::gameplay_executor::StateSync::~StateSync() = default;

void gdautobot::gameplay_executor::StateSync::initialize(const SyncConfig& config) {
    m_config = config;
    m_syncTolerance = config.positionTolerance;
    m_velocityTolerance = config.velocityTolerance;
    m_rotationTolerance = config.rotationTolerance;
    m_maxDesyncFrames = config.maxCorrectionTicks;
    m_stats = SyncStats{};
    m_syncState = SyncState{};
    m_history.clear();
}

void gdautobot::gameplay_executor::StateSync::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
    m_stats = SyncStats{};
    m_syncState = SyncState{};
    m_history.clear();
}

void gdautobot::gameplay_executor::StateSync::setPhysicsSim(PhysicsSimulator* physicsSim) {
    m_physicsSim = physicsSim;
}

bool gdautobot::gameplay_executor::StateSync::sync(PlayerState& simState, int currentTick) {
    // Get actual state (would come from game hooks)
    PlayerState actualState = getGameState();

    // Update internal sync state
    m_syncState.simulated = simState;
    m_syncState.actual = actualState;
    m_syncState.tick = currentTick;

    calculateErrors();
    updateSyncStatus();

    m_stats.totalUpdates++;

    if (m_syncState.isSynced) {
        m_desyncFrames = 0;
        m_lastSyncTime = currentTick * (m_physicsSim ? m_physicsSim->getPhysicsDt() : (1.0f / 240.0f));

        // Slight correction toward actual state (smooth)
        if (m_config.enablePrediction) {
            applyCorrectionLogic();
        }

        m_stats.correctionsApplied++;
        return true;
    } else {
        m_desyncFrames++;
        m_stats.desyncEvents++;

        if (m_desyncFrames >= m_maxDesyncFrames) {
            // Too many desync frames - need recovery
            if (m_desyncCallback) {
                m_desyncCallback(m_syncState);
            }
            return false;
        }

        // Try to correct
        applyCorrectionLogic();
        return true;
    }
}

void gdautobot::gameplay_executor::StateSync::updateActualState(const PlayerState& actualState, int gameTick) {
    m_syncState.actual = actualState;
    m_syncState.tick = gameTick;

    addToHistory({gameTick, m_syncState.simulated, actualState, m_syncState.positionError, m_syncState.velocityError});
}

void gdautobot::gameplay_executor::StateSync::updateSimulatedState(const PlayerState& simulatedState, int simTick) {
    m_syncState.simulated = simulatedState;
    m_syncState.tick = simTick;
}

gdautobot::gameplay_executor::PlayerState gdautobot::gameplay_executor::StateSync::getCorrectedState() const {
    return m_syncState.corrected;
}

const gdautobot::gameplay_executor::SyncState& gdautobot::gameplay_executor::StateSync::getSyncState() const {
    return m_syncState;
}

bool gdautobot::gameplay_executor::StateSync::isSynced() const {
    return m_syncState.isSynced;
}

float gdautobot::gameplay_executor::StateSync::getPositionError() const {
    return m_syncState.positionError;
}

float gdautobot::gameplay_executor::StateSync::getVelocityError() const {
    return m_syncState.velocityError;
}

void gdautobot::gameplay_executor::StateSync::forceSync(const PlayerState& state) {
    m_syncState.simulated = state;
    m_syncState.actual = state;
    m_syncState.corrected = state;
    m_syncState.isSynced = true;
    m_syncState.positionError = 0.0f;
    m_syncState.velocityError = 0.0f;
    m_desyncFrames = 0;
    m_correctionTicks = 0;

    if (m_resyncCallback) {
        m_resyncCallback();
    }
}

gdautobot::gameplay_executor::PlayerState gdautobot::gameplay_executor::StateSync::applyCorrection(const PlayerState& simulated) const {
    PlayerState corrected = simulated;

    if (!m_syncState.isSynced) {
        float strength = m_config.correctionStrength;
        corrected.x = simulated.x + (m_syncState.actual.x - simulated.x) * strength;
        corrected.y = simulated.y + (m_syncState.actual.y - simulated.y) * strength;
        corrected.xVel = simulated.xVel + (m_syncState.actual.xVel - simulated.xVel) * strength;
        corrected.yVel = simulated.yVel + (m_syncState.actual.yVel - simulated.yVel) * strength;

        // Discrete properties must match exactly
        corrected.gameMode = m_syncState.actual.gameMode;
        corrected.gravity = m_syncState.actual.gravity;
        corrected.speed = m_syncState.actual.speed;
        corrected.size = m_syncState.actual.size;
        corrected.isDual = m_syncState.actual.isDual;
        corrected.isMirrored = m_syncState.actual.isMirrored;
        corrected.onGround = m_syncState.actual.onGround;
        corrected.onCeiling = m_syncState.actual.onCeiling;
        corrected.wasHolding = m_syncState.actual.wasHolding;
    }

    return corrected;
}

gdautobot::gameplay_executor::PlayerState gdautobot::gameplay_executor::StateSync::predictState(int ticksAhead) const {
    PlayerState predicted = m_syncState.corrected;

    if (!m_physicsSim || ticksAhead <= 0) {
        return predicted;
    }

    // Simple prediction using current velocity
    float dt = m_physicsSim->getPhysicsDt();
    predicted.x += predicted.xVel * dt * ticksAhead;
    predicted.y += predicted.yVel * dt * ticksAhead;

    return predicted;
}

const gdautobot::gameplay_executor::StateSync::SyncStats& gdautobot::gameplay_executor::StateSync::getStats() const {
    return m_stats;
}

void gdautobot::gameplay_executor::StateSync::resetStats() {
    m_stats = SyncStats{};
}

void gdautobot::gameplay_executor::StateSync::setConfig(const SyncConfig& config) {
    m_config = config;
    m_syncTolerance = config.positionTolerance;
    m_velocityTolerance = config.velocityTolerance;
    m_rotationTolerance = config.rotationTolerance;
    m_maxDesyncFrames = config.maxCorrectionTicks;
}

const gdautobot::gameplay_executor::SyncConfig& gdautobot::gameplay_executor::StateSync::getConfig() const {
    return m_config;
}

void gdautobot::gameplay_executor::StateSync::setDesyncCallback(std::function<void(const SyncState&)> callback) {
    m_desyncCallback = callback;
}

void gdautobot::gameplay_executor::StateSync::setResyncCallback(std::function<void()> callback) {
    m_resyncCallback = callback;
}

// Private methods

void gdautobot::gameplay_executor::StateSync::calculateErrors() {
    const auto& sim = m_syncState.simulated;
    const auto& actual = m_syncState.actual;

    m_syncState.positionError = calculatePositionError(sim, actual);
    m_syncState.velocityError = calculateVelocityError(sim, actual);

    // Update stats
    m_stats.avgPositionError = (m_stats.avgPositionError * (m_stats.totalUpdates - 1) + m_syncState.positionError) / m_stats.totalUpdates;
    m_stats.maxPositionError = std::max(m_stats.maxPositionError, m_syncState.positionError);
    m_stats.avgVelocityError = (m_stats.avgVelocityError * (m_stats.totalUpdates - 1) + m_syncState.velocityError) / m_stats.totalUpdates;
    m_stats.maxVelocityError = std::max(m_stats.maxVelocityError, m_syncState.velocityError);
}

void gdautobot::gameplay_executor::StateSync::updateSyncStatus() {
    bool positionOk = m_syncState.positionError <= m_config.positionTolerance;
    bool velocityOk = m_syncState.velocityError <= m_config.velocityTolerance;

    m_syncState.isSynced = positionOk && velocityOk;

    if (m_syncState.isSynced) {
        m_stats.syncRatio = (m_stats.syncRatio * (m_stats.totalUpdates - 1) + 1.0f) / m_stats.totalUpdates;
    } else {
        m_stats.syncRatio = (m_stats.syncRatio * (m_stats.totalUpdates - 1) + 0.0f) / m_stats.totalUpdates;
    }
}

void gdautobot::gameplay_executor::StateSync::applyCorrectionLogic() {
    if (!m_syncState.isSynced) {
        m_syncState.corrected = applyCorrection(m_syncState.simulated);
        m_correctionTicks = m_config.maxCorrectionTicks;
    } else {
        m_syncState.corrected = m_syncState.simulated;
        if (m_correctionTicks > 0) {
            m_correctionTicks--;
        }
    }
}

void gdautobot::gameplay_executor::StateSync::addToHistory(const StateSnapshot& snapshot) {
    m_history.push_back(snapshot);
    if (m_history.size() > MAX_HISTORY) {
        m_history.erase(m_history.begin());
    }
}

void gdautobot::gameplay_executor::StateSync::smoothErrors() {
    if (m_history.size() < 2) return;

    // Simple moving average smoothing
    float posSum = 0.0f;
    float velSum = 0.0f;
    for (const auto& s : m_history) {
        posSum += s.posError;
        velSum += s.velError;
    }

    float avgPos = posSum / m_history.size();
    float avgVel = velSum / m_history.size();

    // Blend current with average
    m_syncState.positionError = m_syncState.positionError * 0.7f + avgPos * 0.3f;
    m_syncState.velocityError = m_syncState.velocityError * 0.7f + avgVel * 0.3f;
}

gdautobot::gameplay_executor::PlayerState gdautobot::gameplay_executor::StateSync::interpolateStates(const PlayerState& a, const PlayerState& b, float t) const {
    PlayerState result;
    result.x = a.x + (b.x - a.x) * t;
    result.y = a.y + (b.y - a.y) * t;
    result.xVel = a.xVel + (b.xVel - a.xVel) * t;
    result.yVel = a.yVel + (b.yVel - a.yVel) * t;
    result.rotation = a.rotation + (b.rotation - a.rotation) * t;
    result.gameMode = (t < 0.5f) ? a.gameMode : b.gameMode;
    result.gravity = (t < 0.5f) ? a.gravity : b.gravity;
    result.speed = (t < 0.5f) ? a.speed : b.speed;
    result.size = (t < 0.5f) ? a.size : b.size;
    result.isDual = (t < 0.5f) ? a.isDual : b.isDual;
    result.isMirrored = (t < 0.5f) ? a.isMirrored : b.isMirrored;
    result.onGround = (t < 0.5f) ? a.onGround : b.onGround;
    result.onCeiling = (t < 0.5f) ? a.onCeiling : b.onCeiling;
    result.wasHolding = (t < 0.5f) ? a.wasHolding : b.wasHolding;
    return result;
}

float gdautobot::gameplay_executor::StateSync::calculatePositionError(const PlayerState& a, const PlayerState& b) const {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

float gdautobot::gameplay_executor::StateSync::calculateVelocityError(const PlayerState& a, const PlayerState& b) const {
    float dvx = a.xVel - b.xVel;
    float dvy = a.yVel - b.yVel;
    return std::sqrt(dvx * dvx + dvy * dvy);
}

float gdautobot::gameplay_executor::StateSync::calculateRotationError(const PlayerState& a, const PlayerState& b) const {
    float rotDiff = a.rotation - b.rotation;
    constexpr float PI = std::numbers::pi_v<float>;
    while (rotDiff > PI) rotDiff -= 2 * PI;
    while (rotDiff < -PI) rotDiff += 2 * PI;
    return std::abs(rotDiff);
}

gdautobot::gameplay_executor::PlayerState gdautobot::gameplay_executor::StateSync::getGameState() const {
    // Placeholder - in real implementation this would read from GD memory/hooks
    PlayerState state;
    state.x = 0;
    state.y = 0;
    state.xVel = 0;
    state.yVel = 0;
    state.rotation = 0;
    state.gameMode = 0;
    state.gravity = false;
    state.speed = 0;
    state.size = 0;
    state.isDual = false;
    state.isMirrored = false;
    state.onGround = false;
    state.onCeiling = false;
    state.wasHolding = false;
    return state;
}

void gdautobot::gameplay_executor::StateSync::correctState(PlayerState& simState, const PlayerState& gameState) {
    // Apply correction with smoothing
    float correctionStrength = m_config.correctionStrength;

    simState.x = simState.x + (gameState.x - simState.x) * correctionStrength;
    simState.y = simState.y + (gameState.y - simState.y) * correctionStrength;
    simState.xVel = simState.xVel + (gameState.xVel - simState.xVel) * correctionStrength;
    simState.yVel = simState.yVel + (gameState.yVel - simState.yVel) * correctionStrength;

    // Discrete properties must match exactly
    simState.gameMode = gameState.gameMode;
    simState.gravity = gameState.gravity;
    simState.speed = gameState.speed;
    simState.size = gameState.size;
    simState.isDual = gameState.isDual;
    simState.isMirrored = gameState.isMirrored;
    simState.onGround = gameState.onGround;
    simState.onCeiling = gameState.onCeiling;
    simState.wasHolding = gameState.wasHolding;
}
