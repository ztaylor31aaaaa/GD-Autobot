// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <algorithm>
#include <vector>
#include <string>
#include <memory>
#include <chrono>
#include <cmath>

#include "replay_player.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/replay_gen.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace gameplay_executor {

// ReplayPlayer implementation
ReplayPlayer::ReplayPlayer()
    : m_replay()
    , m_config()
    , m_stats()
    , m_accumulatedTime(0.0f)
    , m_tickDuration(1.0f / 240.0f)
    , m_currentFrameIndex(0)
    , m_physicsSim(nullptr)
    , m_simState() {}

ReplayPlayer::~ReplayPlayer() = default;

bool ReplayPlayer::loadReplay(const replay_gen::ReplayData& replay) {
    m_replay = replay;
    m_stats.currentTick = 0;
    m_stats.totalTicks = static_cast<int>(replay.frames.size());
    m_stats.totalTime = m_stats.totalTicks * m_tickDuration;
    m_currentFrameIndex = 0;
    m_accumulatedTime = 0.0f;
    return true;
}

bool ReplayPlayer::loadReplayFromFile(const std::string& path) {
    replay_gen::ReplayData replay;
    if (replay_gen::importReplayBinary(path, replay)) {
        return loadReplay(replay);
    }
    return false;
}

void ReplayPlayer::play() {
    if (m_stats.state == PlaybackState::Playing) return;
    changeState(PlaybackState::Playing);
}

void ReplayPlayer::pause() {
    if (m_stats.state == PlaybackState::Playing) {
        changeState(PlaybackState::Paused);
    }
}

void ReplayPlayer::stop() {
    changeState(PlaybackState::Stopped);
    m_currentFrameIndex = 0;
    m_accumulatedTime = 0.0f;
    updateStats();
}

void ReplayPlayer::stepForward() {
    if (m_stats.state == PlaybackState::Playing) return;
    changeState(PlaybackState::StepForward);
    advanceFrame();
    changeState(PlaybackState::Paused);
}

void ReplayPlayer::stepBackward() {
    if (m_stats.state == PlaybackState::Playing) return;
    changeState(PlaybackState::StepBackward);
    retreatFrame();
    changeState(PlaybackState::Paused);
}

void ReplayPlayer::seekToTick(int tick) {
    m_currentFrameIndex = std::clamp(tick, 0, static_cast<int>(m_replay.frames.size()) - 1);
    m_accumulatedTime = m_currentFrameIndex * m_tickDuration;
    updateStats();
    triggerFrameCallback();
}

void ReplayPlayer::seekToTime(float seconds) {
    int tick = static_cast<int>(seconds / m_tickDuration);
    seekToTick(tick);
}

void ReplayPlayer::setSpeed(PlaybackSpeed speed) {
    m_config.speed = speed;
}

void ReplayPlayer::setConfig(const PlaybackConfig& config) {
    m_config = config;
}

void ReplayPlayer::update(float deltaTime) {
    if (m_stats.state != PlaybackState::Playing) return;

    float effectiveSpeed = 1.0f;
    switch (m_config.speed) {
        case PlaybackSpeed::Quarter: effectiveSpeed = 0.25f; break;
        case PlaybackSpeed::Half: effectiveSpeed = 0.5f; break;
        case PlaybackSpeed::Normal: effectiveSpeed = 1.0f; break;
        case PlaybackSpeed::Double: effectiveSpeed = 2.0f; break;
        case PlaybackSpeed::Quad: effectiveSpeed = 4.0f; break;
    }

    m_accumulatedTime += deltaTime * effectiveSpeed;

    while (m_accumulatedTime >= m_tickDuration) {
        if (!advanceFrame()) {
            handlePlaybackEnd();
            break;
        }
        m_accumulatedTime -= m_tickDuration;
    }

    updateStats();
}

std::optional<ReplayPlayer::FrameData> ReplayPlayer::getCurrentFrame() const {
    if (m_replay.frames.empty() || m_currentFrameIndex >= static_cast<int>(m_replay.frames.size())) {
        return std::nullopt;
    }

    const auto& frame = m_replay.frames[m_currentFrameIndex];

    FrameData frameData;
    frameData.tick = m_currentFrameIndex;

    // Construct PlayerState from individual frame fields
    frameData.state = PlayerState{};
    frameData.state.x = frame.x;
    frameData.state.y = frame.y;
    frameData.state.rotation = frame.rotation;
    frameData.state.xVel = frame.xVel;
    frameData.state.yVel = frame.yVel;
    frameData.state.gameMode = frame.gameMode;
    frameData.state.gravity = frame.gravity;
    frameData.state.speed = frame.speed;
    frameData.state.size = frame.size;
    frameData.state.isDual = frame.isDual;
    frameData.state.isMirrored = frame.isMirrored;
    frameData.state.onGround = frame.onGround;
    frameData.state.onCeiling = frame.onCeiling;

    frameData.input = frame.input;
    frameData.isDeath = frame.died;
    frameData.isCheckpoint = false;  // Not stored in ReplayFrame; compute from level data if needed

    // Get ghost states
    frameData.ghostStates = getGhostStatesAtTick(m_currentFrameIndex);

    return frameData;
}

std::optional<ReplayPlayer::FrameData> ReplayPlayer::getFrameAtTick(int tick) const {
    if (m_replay.frames.empty() || tick < 0 || tick >= static_cast<int>(m_replay.frames.size())) {
        return std::nullopt;
    }

    const auto& frame = m_replay.frames[tick];

    FrameData frameData;
    frameData.tick = tick;

    // Construct PlayerState from individual frame fields
    frameData.state = PlayerState{};
    frameData.state.x = frame.x;
    frameData.state.y = frame.y;
    frameData.state.rotation = frame.rotation;
    frameData.state.xVel = frame.xVel;
    frameData.state.yVel = frame.yVel;
    frameData.state.gameMode = frame.gameMode;
    frameData.state.gravity = frame.gravity;
    frameData.state.speed = frame.speed;
    frameData.state.size = frame.size;
    frameData.state.isDual = frame.isDual;
    frameData.state.isMirrored = frame.isMirrored;
    frameData.state.onGround = frame.onGround;
    frameData.state.onCeiling = frame.onCeiling;

    frameData.input = frame.input;
    frameData.isDeath = frame.died;
    frameData.isCheckpoint = false;  // Not stored in ReplayFrame; compute from level data if needed
    frameData.ghostStates = getGhostStatesAtTick(tick);

    return frameData;
}

bool ReplayPlayer::exportFrame(const std::string& path, int tick) const {
    // Placeholder - would export frame as image/data
    (void)path;
    (void)tick;
    return false;
}

ReplayPlayer::ValidationResult ReplayPlayer::validateReplay(PhysicsSimulator* physicsSim) const {
    return runValidation(physicsSim);
}

replay_gen::ReplayData ReplayPlayer::createReplayFromSession(
    const std::vector<PlayerState>& states,
    const std::vector<TickInput>& inputs,
    const LevelData& levelData
) {
    replay_gen::ReplayData replay;
    replay.levelName = levelData.levelName;
    replay.levelId = levelData.levelId;
    replay.frames.reserve(inputs.size());

    for (size_t i = 0; i < inputs.size(); ++i) {
        replay_gen::ReplayFrame frame;
        frame.tick = static_cast<int>(i);

        // Populate individual fields from PlayerState
        frame.x = states[i].x;
        frame.y = states[i].y;
        frame.rotation = states[i].rotation;
        frame.xVel = states[i].xVel;
        frame.yVel = states[i].yVel;
        frame.gameMode = states[i].gameMode;
        frame.gravity = states[i].gravity;
        frame.speed = states[i].speed;
        frame.size = states[i].size;
        frame.isDual = states[i].isDual;
        frame.isMirrored = states[i].isMirrored;
        frame.onGround = states[i].onGround;
        frame.onCeiling = states[i].onCeiling;

        frame.input = inputs[i];
        frame.died = false;
        // pressed/held/released are part of input now

        replay.frames.push_back(frame);
    }

    return replay;
}

void ReplayPlayer::advanceFrame() {
    if (m_currentFrameIndex >= static_cast<int>(m_replay.frames.size()) - 1) {
        if (m_config.loop) {
            m_currentFrameIndex = 0;
            m_accumulatedTime = 0.0f;
            return;
        }
        return;
    }

    m_currentFrameIndex++;
    triggerFrameCallback();
    checkDeathEvent(m_currentFrameIndex);
}

void ReplayPlayer::retreatFrame() {
    if (m_currentFrameIndex > 0) {
        m_currentFrameIndex--;
        triggerFrameCallback();
    }
}

void ReplayPlayer::updateStats() {
    m_stats.currentTick = m_currentFrameIndex;
    m_stats.totalTicks = static_cast<int>(m_replay.frames.size());
    m_stats.progress = m_replay.frames.empty() ? 0.0f :
        static_cast<float>(m_currentFrameIndex) / static_cast<float>(m_replay.frames.size());
    m_stats.currentTime = m_currentFrameIndex * m_tickDuration;
    m_stats.totalTime = m_replay.frames.size() * m_tickDuration;
}

void ReplayPlayer::triggerFrameCallback() {
    if (m_frameCallback) {
        auto frame = getCurrentFrame();
        if (frame) {
            m_frameCallback(*frame);
        }
    }
}

void ReplayPlayer::checkDeathEvent(int tick) {
    if (tick < static_cast<int>(m_replay.frames.size()) && m_replay.frames[tick].died) {
        m_stats.deathCount++;
        if (m_deathCallback) {
            m_deathCallback(tick, m_simState);
        }
    }
}

void ReplayPlayer::handlePlaybackEnd() {
    changeState(PlaybackState::Stopped);
    if (m_completeCallback) {
        m_completeCallback();
    }
}

void ReplayPlayer::changeState(PlaybackState newState) {
    if (m_stats.state != newState) {
        m_stats.state = newState;
        if (m_stateChangeCallback) {
            m_stateChangeCallback(newState);
        }
    }
}

void ReplayPlayer::addGhostReplay(const replay_gen::ReplayData& replay, uint32_t color, float alpha) {
    GhostReplay ghost;
    ghost.data = replay;
    ghost.color = color;
    ghost.alpha = alpha;
    ghost.enabled = true;
    m_ghostReplays.push_back(ghost);
}

void ReplayPlayer::clearGhostReplays() {
    m_ghostReplays.clear();
}

std::vector<PlayerState> ReplayPlayer::getGhostStatesAtTick(int tick) const {
    std::vector<PlayerState> states;
    for (const auto& ghost : m_ghostReplays) {
        if (ghost.enabled && tick < static_cast<int>(ghost.data.frames.size())) {
            const auto& frame = ghost.data.frames[tick];
            PlayerState state;
            state.x = frame.x;
            state.y = frame.y;
            state.rotation = frame.rotation;
            state.xVel = frame.xVel;
            state.yVel = frame.yVel;
            state.gameMode = frame.gameMode;
            state.gravity = frame.gravity;
            state.speed = frame.speed;
            state.size = frame.size;
            state.isDual = frame.isDual;
            state.isMirrored = frame.isMirrored;
            state.onGround = frame.onGround;
            state.onCeiling = frame.onCeiling;
            states.push_back(state);
        }
    }
    return states;
}

ReplayPlayer::ValidationResult ReplayPlayer::runValidation(PhysicsSimulator* sim) const {
    ValidationResult result;
    if (!sim || m_replay.frames.empty()) {
        result.valid = false;
        result.errors.push_back("Invalid simulator or empty replay");
        return result;
    }

    // Simulate and compare - construct initial state from frame fields
    const auto& firstFrame = m_replay.frames[0];
    PlayerState state;
    state.x = firstFrame.x;
    state.y = firstFrame.y;
    state.rotation = firstFrame.rotation;
    state.xVel = firstFrame.xVel;
    state.yVel = firstFrame.yVel;
    state.gameMode = firstFrame.gameMode;
    state.gravity = firstFrame.gravity;
    state.speed = firstFrame.speed;
    state.size = firstFrame.size;
    state.isDual = firstFrame.isDual;
    state.isMirrored = firstFrame.isMirrored;
    state.onGround = firstFrame.onGround;
    state.onCeiling = firstFrame.onCeiling;

    int desyncs = 0;

    for (size_t i = 0; i < m_replay.frames.size(); ++i) {
        const auto& frame = m_replay.frames[i];
        // Create TickInput from frame's input field
        TickInput input = frame.input;
        SimResult simResult = sim->step(state, input, input.held, m_tickDuration);

        // Check position difference - construct frame state from individual fields
        PlayerState frameState;
        frameState.x = frame.x;
        frameState.y = frame.y;
        frameState.rotation = frame.rotation;
        frameState.xVel = frame.xVel;
        frameState.yVel = frame.yVel;
        frameState.gameMode = frame.gameMode;
        frameState.gravity = frame.gravity;
        frameState.speed = frame.speed;
        frameState.size = frame.size;
        frameState.isDual = frame.isDual;
        frameState.isMirrored = frame.isMirrored;
        frameState.onGround = frame.onGround;
        frameState.onCeiling = frame.onCeiling;

        float dx = std::abs(state.x - frameState.x);
        float dy = std::abs(state.y - frameState.y);
        float posDiff = std::sqrt(dx*dx + dy*dy);

        if (posDiff > 5.0f) {  // Tolerance
            desyncs++;
            result.warnings.push_back("Desync at tick " + std::to_string(i) + ": pos diff = " + std::to_string(posDiff));
        }

        if (simResult.died != frame.died) {
            result.errors.push_back("Death mismatch at tick " + std::to_string(i));
        }
    }

    result.totalDesyncs = desyncs;
    result.desyncRate = m_replay.frames.empty() ? 0.0f : static_cast<float>(desyncs) / m_replay.frames.size();
    result.valid = result.errors.empty();

    return result;
}

} // namespace gameplay_executor

} // namespace gdautobot
