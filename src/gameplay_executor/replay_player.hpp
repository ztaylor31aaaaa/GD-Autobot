#pragma once

// Required before <Geode/Geode.hpp> which may include <numeric>
#include <functional>
#include <type_traits>

#include "pathfinder/replay_gen.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/player_state.hpp"
#include <vector>
#include <string>

namespace gdautobot {

namespace gameplay_executor {

// Replay playback system

enum class PlaybackState {
    Stopped,
    Playing,
    Paused,
    StepForward,
    StepBackward
};

enum class PlaybackSpeed {
    Quarter = 1,
    Half = 2,
    Normal = 4,
    Double = 8,
    Quad = 16
};

struct PlaybackConfig {
    PlaybackSpeed speed = PlaybackSpeed::Normal;
    bool loop = false;
    bool showGhost = true;
    bool showInputs = true;
    bool showHitboxes = false;
    float ghostAlpha = 0.5f;
    int startTick = 0;
    int endTick = -1;  // -1 = full replay
};

struct PlaybackStats {
    int currentTick = 0;
    int totalTicks = 0;
    float progress = 0.0f;  // 0-1
    float currentTime = 0.0f;
    float totalTime = 0.0f;
    PlaybackState state = PlaybackState::Stopped;
    int deathCount = 0;
    int resyncCount = 0;
};

class ReplayPlayer {
public:
    ReplayPlayer();
    ~ReplayPlayer() = default;

    // Load replay data
    bool loadReplay(const replay_gen::ReplayData& replay);
    bool loadReplayFromFile(const std::string& path);

    // Playback control
    void play();
    void pause();
    void stop();
    void stepForward();
    void stepBackward();
    void seekToTick(int tick);
    void seekToTime(float seconds);
    void setSpeed(PlaybackSpeed speed);
    void setConfig(const PlaybackConfig& config);

    // Update (called each frame)
    void update(float deltaTime);

    // Get current playback state
    const PlaybackStats& getStats() const { return m_stats; }
    PlaybackState getState() const { return m_stats.state; }
    const PlaybackConfig& getConfig() const { return m_config; }

    // Get current frame data
    struct FrameData {
        int tick = 0;
        PlayerState state;
        TickInput input;
        bool isDeath = false;
        bool isCheckpoint = false;
        std::vector<PlayerState> ghostStates;  // For multi-attempt visualization
    };

    std::optional<FrameData> getCurrentFrame() const;

    // Get frame at specific tick
    std::optional<FrameData> getFrameAtTick(int tick) const;

    // Callbacks
    void setFrameCallback(std::function<void(const FrameData&)> callback) {
        m_frameCallback = callback;
    }
    void setDeathCallback(std::function<void(int tick, const PlayerState&)> callback) {
        m_deathCallback = callback;
    }
    void setCompleteCallback(std::function<void()> callback) {
        m_completeCallback = callback;
    }
    void setStateChangeCallback(std::function<void(PlaybackState)> callback) {
        m_stateChangeCallback = callback;
    }

    // Export current position as image/data
    bool exportFrame(const std::string& path, int tick = -1) const;

    // Replay validation
    struct ValidationResult {
        bool valid = true;
        std::vector<std::string> errors;
        std::vector<std::string> warnings;
        float desyncRate = 0.0f;
        int totalDesyncs = 0;
    };

    ValidationResult validateReplay(PhysicsSimulator* physicsSim) const;

    // Create replay from current session
    replay_gen::ReplayData createReplayFromSession(
        const std::vector<PlayerState>& states,
        const std::vector<TickInput>& inputs,
        const LevelData& levelData
    );

private:
    replay_gen::ReplayData m_replay;
    PlaybackConfig m_config;
    PlaybackStats m_stats;

    // Playback timing
    float m_accumulatedTime = 0.0f;
    float m_tickDuration = 1.0f / 240.0f;  // 240 TPS
    int m_currentFrameIndex = 0;

    // Physics simulation for validation
    PhysicsSimulator* m_physicsSim = nullptr;
    PlayerState m_simState;

    // Callbacks
    std::function<void(const FrameData&)> m_frameCallback;
    std::function<void(int tick, const PlayerState&)> m_deathCallback;
    std::function<void()> m_completeCallback;
    std::function<void(PlaybackState)> m_stateChangeCallback;

    // Ghost replay system (for showing multiple attempts)
    struct GhostReplay {
        replay_gen::ReplayData data;
        float alpha = 0.3f;
        uint32_t color = 0xFF0000FF;  // RGBA
        bool enabled = true;
    };
    std::vector<GhostReplay> m_ghostReplays;

    // Internal methods
    void advanceFrame();
    void retreatFrame();
    void updateStats();
    void triggerFrameCallback();
    void checkDeathEvent(int tick);
    void handlePlaybackEnd();
    void changeState(PlaybackState newState);

    // Ghost management
    void addGhostReplay(const replay_gen::ReplayData& replay, uint32_t color = 0xFF0000FF, float alpha = 0.3f);
    void clearGhostReplays();
    std::vector<PlayerState> getGhostStatesAtTick(int tick) const;

    // Validation
    ValidationResult runValidation(PhysicsSimulator* sim) const;
};

// Replay recorder for Learn mode
class ReplayRecorder {
public:
    ReplayRecorder();
    ~ReplayRecorder() = default;

    void startRecording(const LevelData& levelData, const std::string& levelName);
    void stopRecording();
    void recordTick(const PlayerState& state, const TickInput& input);
    void recordDeath(int tick, const PlayerState& state);
    void recordCheckpoint(int tick, const PlayerState& state);

    bool isRecording() const { return m_recording; }
    const replay_gen::ReplayData& getReplay() const { return m_replay; }
    replay_gen::ReplayData finalizeReplay();

    void setMetadata(const std::string& key, const std::string& value);

private:
    bool m_recording = false;
    replay_gen::ReplayData m_replay;
    LevelData m_levelData;
    int m_tickCount = 0;
    int m_deathCount = 0;
    std::vector<int> m_deathTicks;
    std::vector<int> m_checkpointTicks;
    int64_t m_startTime = 0;
};

// Replay comparison and analysis
class ReplayAnalyzer {
public:
    // Compare two replays
    struct ComparisonResult {
        float similarity = 0.0f;  // 0-1
        int divergentTick = -1;
        float avgPositionDiff = 0.0f;
        float maxPositionDiff = 0.0f;
        int inputDifferences = 0;
        std::vector<int> differingTicks;
    };

    static ComparisonResult compareReplays(
        const replay_gen::ReplayData& a,
        const replay_gen::ReplayData& b,
        int maxTicks = -1
    );

    // Analyze replay for optimization opportunities
    struct AnalysisResult {
        float efficiency = 0.0f;  // How close to optimal
        std::vector<int> suboptimalSections;
        std::vector<int> missedClicks;
        std::vector<int> earlyClicks;
        std::vector<int> lateClicks;
        int totalClicks = 0;
        int optimalClicks = 0;
        float avgClickTiming = 0.0f;
    };

    static AnalysisResult analyzeReplay(
        const replay_gen::ReplayData& replay,
        const SearchResult& optimalRoute,
        PhysicsSimulator* physicsSim
    );

    // Find common patterns across multiple replays
    struct Pattern {
        int startTick = 0;
        int endTick = 0;
        std::vector<TickInput> inputs;
        float frequency = 0.0f;  // How often this pattern appears
    };

    static std::vector<Pattern> findCommonPatterns(
        const std::vector<replay_gen::ReplayData>& replays,
        int minPatternLength = 10,
        float minFrequency = 0.5f
    );
};

} // namespace gameplay_executor

} // namespace gdautobot