#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <chrono>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Popup.hpp>

#include "gameplay_executor/gameplay_executor.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/player_state.hpp"
#include "pathfinder/pathfinder.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace bot_ui {

// Debug overlay for development and troubleshooting

class DebugOverlay {
public:
    DebugOverlay();
    ~DebugOverlay();

    // Initialize overlay
    void initialize(cocos2d::CCLayer* parentLayer);

    // Show/hide overlay
    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }

    // Update debug info (called each frame)
    void update(float deltaTime);

    // Set data sources
    void setExecutor(gameplay_executor::GameplayExecutor* executor);
    void setPhysicsSim(PhysicsSimulator* sim);
    void setPathfinder(Pathfinder* pf);
    void setLevelData(const LevelData* level);

    // Add custom debug line
    void addDebugLine(const std::string& category, const std::string& message);
    void clearDebugLines();

    // Set display options
    void setShowPhysics(bool show);
    void setShowSearch(bool show);
    void setShowInputs(bool show);
    void setShowPerformance(bool show);
    void setShowCollision(bool show);
    void setShowMemory(bool show);

    // Log levels
    enum class LogLevel {
        Trace,
        Debug,
        Info,
        Warning,
        Error
    };

    void setLogLevel(LogLevel level);
    void log(LogLevel level, const std::string& category, const std::string& message);

    // Performance monitoring
    struct PerformanceStats {
        float frameTime = 0.0f;         // ms
        float physicsTime = 0.0f;       // ms
        float searchTime = 0.0f;        // ms
        float renderTime = 0.0f;        // ms
        int memoryUsage = 0;            // KB
        int fps = 0;
        int physicsTPS = 0;
    };

    const PerformanceStats& getPerformanceStats() const { return m_perfStats; }

private:
    bool m_visible = false;
    bool m_initialized = false;
    cocos2d::CCLayer* m_parentLayer = nullptr;
    cocos2d::CCNode* m_overlayNode = nullptr;

    // Data sources
    gameplay_executor::GameplayExecutor* m_executor = nullptr;
    PhysicsSimulator* m_physicsSim = nullptr;
    Pathfinder* m_pathfinder = nullptr;
    const LevelData* m_levelData = nullptr;

    // Display options
    bool m_showPhysics = true;
    bool m_showSearch = true;
    bool m_showInputs = true;
    bool m_showPerformance = true;
    bool m_showCollision = false;
    bool m_showMemory = false;

    // Debug lines
    struct DebugLine {
        std::string category;
        std::string message;
        LogLevel level = LogLevel::Info;
        std::chrono::steady_clock::time_point timestamp;
        float lifetime = 10.0f;  // seconds
    };
    std::vector<DebugLine> m_debugLines;
    static constexpr int MAX_DEBUG_LINES = 100;
    LogLevel m_logLevel = LogLevel::Debug;

    // UI elements
    geode::ui::Label* m_fpsLabel = nullptr;
    geode::ui::Label* m_physicsLabel = nullptr;
    geode::ui::Label* m_stateLabel = nullptr;
    geode::ui::Label* m_searchLabel = nullptr;
    geode::ui::Label* m_inputLabel = nullptr;
    geode::ui::Label* m_memoryLabel = nullptr;
    geode::ui::Label* m_logLabel = nullptr;

    // Performance tracking
    PerformanceStats m_perfStats;
    std::vector<float> m_frameTimes;
    std::vector<float> m_physicsTimes;
    std::vector<float> m_searchTimes;
    int m_frameCount = 0;
    float m_timeAccumulator = 0.0f;

    // Physics debug state
    PlayerState m_lastPlayerState;
    SimResult m_lastSimResult;
    std::vector<TraceSample> m_lastTrace;

    // Search debug state
    gdautobot::pathfinder::Pathfinder::Stats m_lastSearchStats;
    std::vector<gdautobot::pathfinder::SearchState> m_lastSearchStates;

    void createOverlay();
    void updatePhysicsInfo();
    void updateSearchInfo();
    void updateInputInfo();
    void updatePerformanceInfo();
    void updateCollisionInfo();
    void updateMemoryInfo();
    void updateLogDisplay();
    void cleanupOldLogs();

    std::string getLogLevelPrefix(LogLevel level) const;
    cocos2d::ccColor3B getLogLevelColor(LogLevel level) const;
    void drawPhysicsDebug(cocos2d::CCDrawNode* node);
    void drawSearchDebug(cocos2d::CCDrawNode* node);
    void drawCollisionDebug(cocos2d::CCDrawNode* node);
};

// Debug console (interactive)
class DebugConsole {
public:
    DebugConsole();
    ~DebugConsole();

    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }

    void addCommand(const std::string& name, const std::string& description, std::function<void(const std::vector<std::string>&)> handler);
    void executeCommand(const std::string& input);
    void log(const std::string& message, DebugOverlay::LogLevel level = DebugOverlay::LogLevel::Info);

private:
    bool m_visible = false;
    geode::ui::Popup* m_popup = nullptr;
    geode::ui::TextInput* m_input = nullptr;
    geode::ui::Label* m_output = nullptr;
    std::string m_outputBuffer;
    static constexpr int MAX_OUTPUT_LINES = 200;

    struct Command {
        std::string name;
        std::string description;
        std::function<void(const std::vector<std::string>&)> handler;
    };
    std::vector<Command> m_commands;
    std::vector<std::string> m_history;
    int m_historyIndex = -1;

    void createPopup();
    void onInputSubmit(const std::string& input);
    void onClose(cocos2d::CCObject* sender);
    void parseAndExecute(const std::string& input);
    void appendOutput(const std::string& text, DebugOverlay::LogLevel level);
    std::vector<std::string> tokenize(const std::string& input) const;

    // Built-in commands
    void registerBuiltinCommands();
};

// Physics debugger
class PhysicsDebugger {
public:
    PhysicsDebugger();
    ~PhysicsDebugger() = default;

    void setPhysicsSim(PhysicsSimulator* sim) { m_physicsSim = sim; }

    // Visualize physics state
    void drawState(cocos2d::CCDrawNode* node, const PlayerState& state);
    void drawTrace(cocos2d::CCDrawNode* node, const std::vector<TraceSample>& trace);
    void drawForces(cocos2d::CCDrawNode* node, const PlayerState& state);
    void drawCollisionBoxes(cocos2d::CCDrawNode* node, const PlayerState& state, const LevelData& levelData);

    // Step-by-step debugging
    void stepForward();
    void stepBackward();
    void pause();
    void resume();
    bool isPaused() const { return m_paused; }

    // State inspection
    struct StateSnapshot {
        int tick = 0;
        PlayerState state;
        TickInput input;
        SimResult result;
    };

    const StateSnapshot* getSnapshot(int tick) const;
    void recordSnapshot(const StateSnapshot& snapshot);
    void clearSnapshots();

private:
    PhysicsSimulator* m_physicsSim = nullptr;
    std::vector<StateSnapshot> m_snapshots;
    bool m_paused = false;
    int m_currentSnapshot = -1;
    static constexpr int MAX_SNAPSHOTS = 10000;
};

// Search debugger
class SearchDebugger {
public:
    SearchDebugger();
    ~SearchDebugger() = default;

    void setPathfinder(Pathfinder* pf) { m_pathfinder = pf; }

    // Visualize search tree
    void drawSearchTree(cocos2d::CCDrawNode* node, const std::vector<SearchState>& states);
    void drawFrontier(cocos2d::CCDrawNode* node, const std::vector<SearchState>& frontier);
    void drawExplored(cocos2d::CCDrawNode* node, const std::vector<SearchState>& explored);
    void drawBestPath(cocos2d::CCDrawNode* node, const SearchResult& result);

    // Search statistics
    void drawStats(geode::Label* label, const pathfinder::Pathfinder::Stats& stats);

    // State inspection
    void inspectState(const SearchState& state);
    void compareStates(const SearchState& a, const SearchState& b);

private:
    Pathfinder* m_pathfinder = nullptr;
};

} // namespace bot_ui

} // namespace gdautobot