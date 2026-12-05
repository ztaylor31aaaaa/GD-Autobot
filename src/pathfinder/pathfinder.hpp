#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <memory>
#include <chrono>

#include <Geode/Geode.hpp>

#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// Forward declarations to break circular dependency
class DifficultyOptimizer;

// Pathfinding algorithm types
enum class SearchAlgorithm {
    LayerDP,
    BeamSearch,
    Hybrid
};

// Search configuration
struct SearchConfig {
    SearchAlgorithm algorithm = SearchAlgorithm::LayerDP;
    int maxSearchTimeMs = 5000;
    int maxDepth = 10000;  // Max ticks to search
    int beamWidth = 100;   // For beam search
    int layerDpWidth = 50; // For layer DP
    bool useDedupe = true;
    bool useCapWaterfill = true;
    float capWaterfillRatio = 0.1f;
    bool enableHybrid = true;  // Switch to beam search if layer DP fails
    int hybridThreshold = 1000; // Switch after this many nodes
};

// Search state for pathfinding
struct SearchState {
    PlayerState playerState;
    std::vector<TickInput> inputs;
    int tick = 0;
    float score = 0.0f;  // Difficulty score (lower = better)
    float survivalScore = 0.0f;
    bool valid = true;
    bool complete = false;
    int parentIndex = -1;
    int branchPoint = -1;

    // For layer DP
    int layer = 0;
    int key = 0;  // Dedup key

    // For beam search
    float heuristic = 0.0f;
};

// Search result
struct SearchResult {
    bool found = false;
    bool timeout = false;
    std::vector<TickInput> bestInputs;
    PlayerState finalState;
    float bestScore = std::numeric_limits<float>::infinity();
    int nodesExplored = 0;
    int maxDepthReached = 0;
    std::chrono::milliseconds searchTime;
    std::string algorithmUsed;

    // For debugging
    std::vector<SearchState> searchTree;
    std::vector<gdautobot::TraceSample> trace;
};

// Pathfinder - Main pathfinding interface
class Pathfinder {
public:
    Pathfinder();
    ~Pathfinder();

    // Initialize with level data and physics simulator
    void initialize(const LevelData& levelData, PhysicsSimulator* physicsSim, DifficultyOptimizer* difficultyOpt);

    // Set search algorithm
    void setAlgorithm(const std::string& algorithm);
    void setAlgorithm(SearchAlgorithm algorithm);
    SearchAlgorithm getAlgorithm() const { return m_config.algorithm; }

    // Set max search time
    void setMaxSearchTime(int ms) { m_config.maxSearchTimeMs = ms; }

    // Set beam width
    void setBeamWidth(int width) { m_config.beamWidth = width; }

    // Set layer DP width
    void setLayerDpWidth(int width) { m_config.layerDpWidth = width; }

    // Main search function - find path from start to end
    SearchResult findPath(const PlayerState& startState, int startTick, int maxTicks);

    // Search from current state (for recovery)
    SearchResult searchFromCurrent(const PlayerState& currentState, int currentTick, int maxTicks);

    // Steering search (for local optimization)
    SearchResult steer(const PlayerState& state, int ticks, int lookahead);

    // Verify a path is valid
    bool verifyPath(const PlayerState& startState, const std::vector<TickInput>& inputs, int maxTicks);

    // Get last search result
    const SearchResult& getLastResult() const { return m_lastResult; }

    // Get search statistics
    struct Stats {
        int totalSearches = 0;
        int successfulSearches = 0;
        int failedSearches = 0;
        float avgSearchTimeMs = 0.0f;
        float avgNodesExplored = 0.0f;
    };
    const Stats& getStats() const { return m_stats; }

    // Cancel ongoing search
    void cancelSearch();

    // Check if search is running
    bool isSearching() const { return m_searching; }

private:
    LevelData m_levelData;
    PhysicsSimulator* m_physicsSim = nullptr;
    DifficultyOptimizer* m_difficultyOpt = nullptr;
    SearchConfig m_config;
    SearchResult m_lastResult;
    Stats m_stats;
    bool m_searching = false;
    std::atomic<bool> m_cancelRequested{false};
    std::chrono::steady_clock::time_point m_searchStartTime;

    // Algorithm implementations
    SearchResult searchLayerDP(const PlayerState& startState, int startTick, int maxTicks);
    SearchResult searchBeam(const PlayerState& startState, int startTick, int maxTicks);
    SearchResult searchHybrid(const PlayerState& startState, int startTick, int maxTicks);

    // Helpers
    void updateStats(const SearchResult& result);
    bool checkTimeout() const;
    int generateDedupeKey(const PlayerState& state) const;
    float calculateHeuristic(const PlayerState& state, int tick) const;
    std::vector<SearchState> expandState(const SearchState& state, int maxBranches);
    void pruneStates(std::vector<SearchState>& states, int maxCount);
    void applyCapWaterfill(std::vector<SearchState>& states);

    // Input generation
    std::vector<TickInput> generatePossibleInputs(const PlayerState& state, bool holding);
    TickInput createInput(bool press, bool hold);
};

} // namespace gdautobot