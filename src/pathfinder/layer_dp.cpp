// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <queue>
#include <unordered_map>
#include <chrono>
#include <algorithm>
#include <random>
#include <vector>
#include <limits>
#include <cmath>

#include "layer_dp.hpp"
#include "state.hpp"
#include "dedupe.hpp"
#include "cap_waterfill.hpp"
#include "search_key.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace layer_dp {

// Layer DP search implementation (from GDSolver, MIT licensed)
// This is the primary solving algorithm - proven on extreme demons

struct LayerDPContext {
    const LevelData* levelData;
    PhysicsSimulator* physicsSim;
    SearchConfig config;
    std::chrono::steady_clock::time_point startTime;
    int nodesExpanded = 0;
    int maxDepth = 0;

    // Layer storage: vector of unordered_maps for each tick layer
    std::vector<std::unordered_map<SearchKey, SearchState, SearchKeyHash>> layers;

    // For cap waterfill
    std::vector<int> layerCapacities;
    std::vector<int> layerCounts;
};

// Create search key from state
SearchKey makeSearchKey(const SearchState& state) {
    SearchKey key;
    key.x = static_cast<int32_t>(state.playerState.x * 100.0f);  // Centipixel precision
    key.y = static_cast<int32_t>(state.playerState.y * 100.0f);
    key.xVel = static_cast<int16_t>(state.playerState.xVel * 100.0f);
    key.yVel = static_cast<int16_t>(state.playerState.yVel * 100.0f);
    key.rotation = static_cast<int16_t>(state.playerState.rotation * 1000.0f);
    key.gameMode = state.playerState.gameMode;
    key.gravity = state.playerState.gravity;
    key.speed = state.playerState.speed;
    key.size = state.playerState.size;
    key.isDual = state.playerState.isDual;
    key.isMirrored = state.playerState.isMirrored;
    key.onGround = state.playerState.onGround;
    key.onCeiling = state.playerState.onCeiling;
    return key;
}

// Check if state is goal (reached end of level)
bool isGoal(const SearchState& state, const LevelData& levelData) {
    float levelLength = levelData.getLevelLength();
    return state.playerState.x >= levelLength - 50.0f;  // Within 50 units of end
}

// Check if state is valid (not dead, within bounds)
bool isValid(const SearchState& state, const LevelData& levelData) {
    if (state.playerState.x < -100.0f || state.playerState.y < -100.0f) return false;
    if (state.playerState.x > levelData.getLevelLength() + 100.0f) return false;
    if (state.playerState.y > levelData.getLevelHeight() + 100.0f) return false;
    return true;
}

// Generate successor states
std::vector<SearchState> generateSuccessors(const SearchState& state,
                                             const LevelData& levelData,
                                             PhysicsSimulator* physicsSim,
                                             const SearchConfig& config) {
    std::vector<SearchState> successors;

    // Possible inputs: no press, press, hold, release
    // For click modes: press (click), hold, release
    // For hold modes: hold, release
    static const std::vector<TickInput> possibleInputs = {
        {0, false},   // No input
        {1, true},    // Press
        {0, true},    // Hold
        {0, false},   // Release (same as no input in our model)
    };

    for (const auto& input : possibleInputs) {
        bool pressed = (input.presses & 1) != 0;
        bool held = input.held;

        // Check if input is valid for current game mode
        bool isClickMode = GameModeParams::isClickMode(state.playerState.gameMode);
        bool isHoldMode = GameModeParams::isHoldMode(state.playerState.gameMode);

        if (isClickMode && held && !pressed && !state.playerState.wasHolding) {
            continue;  // Can't hold without pressing in click mode
        }

        // Simulate one tick
        SearchState nextState = state;
        nextState.tick++;
        nextState.inputs.push_back(input);

        auto result = physicsSim->step(nextState.playerState, input, held, physicsSim->getPhysicsDt());

        if (result.died) continue;
        if (!isValid(nextState, levelData)) continue;

        // Update cost
        nextState.cost = state.cost + 1.0f;  // Base cost per tick

        // Add small cost for clicks to prefer fewer clicks
        if (pressed) nextState.cost += 0.01f;

        // Add heuristic
        if (config.useHeuristic) {
            float h = heuristic(nextState, levelData);
            nextState.cost += h * config.heuristicWeight;
        }

        successors.push_back(std::move(nextState));
    }

    return successors;
}

// Heuristic function (A* style)
float heuristic(const SearchState& state, const LevelData& levelData) {
    float levelLength = levelData.getLevelLength();
    float remainingDist = std::max(0.0f, levelLength - state.playerState.x);
    float speedMult = GameModeParams::getSpeedMultiplier(state.playerState.speed);
    float estimatedTicks = remainingDist / (SPEED_BASE * speedMult * physics_const::PHYSICS_DT);
    return estimatedTicks * 0.001f;  // Small heuristic weight
}

// Layer DP main search
std::vector<SearchState> search(const SearchState& initialState,
                                const LevelData& levelData,
                                PhysicsSimulator* physicsSim,
                                const SearchConfig& config) {
    LayerDPContext ctx;
    ctx.levelData = &levelData;
    ctx.physicsSim = physicsSim;
    ctx.config = config;
    ctx.startTime = std::chrono::steady_clock::now();

    // Initialize first layer
    ctx.layers.resize(config.maxDepth + 1);
    ctx.layerCapacities.resize(config.maxDepth + 1, config.beamWidth);
    ctx.layerCounts.resize(config.maxDepth + 1, 0);

    // Add initial state to layer 0
    SearchKey initKey = makeSearchKey(initialState);
    ctx.layers[0][initKey] = initialState;
    ctx.layerCounts[0] = 1;

    std::vector<SearchState> solutions;

    for (int layer = 0; layer < config.maxDepth; ++layer) {
        // Check time limit
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - ctx.startTime).count();
        if (elapsed > config.maxTime) break;

        // Check node limit
        if (ctx.nodesExpanded >= config.maxNodes) break;

        // Process current layer
        auto& currentLayer = ctx.layers[layer];
        if (currentLayer.empty()) break;

        ctx.maxDepth = std::max(ctx.maxDepth, layer);

        // Deduplicate within layer (hi/lo vy deduping)
        if (config.useDedupe) {
            currentLayer = dedupe::deduplicateLayer(currentLayer, config);
        }

        // Cap waterfill for minority branch protection
        if (config.useCapWaterfill) {
            cap_waterfill::apply(currentLayer, ctx.layerCapacities[layer], config);
        }

        // Limit layer size
        if (static_cast<int>(currentLayer.size()) > config.beamWidth) {
            // Keep best states by cost
            std::vector<std::pair<SearchKey, SearchState>> entries;
            entries.reserve(currentLayer.size());
            for (auto& kv : currentLayer) {
                entries.emplace_back(kv.first, std::move(kv.second));
            }
            std::sort(entries.begin(), entries.end(),
                      [](const auto& a, const auto& b) {
                          return a.second.cost < b.second.cost;
                      });
            entries.resize(config.beamWidth);
            currentLayer.clear();
            for (auto& entry : entries) {
                currentLayer.emplace(std::move(entry.first), std::move(entry.second));
            }
        }

        // Expand states in current layer
        for (auto& kv : currentLayer) {
            ctx.nodesExpanded++;

            const SearchState& state = kv.second;

            // Check goal
            if (isGoal(state, levelData)) {
                solutions.push_back(state);
                if (static_cast<int>(solutions.size()) >= config.maxSolutions) {
                    return solutions;
                }
                continue;
            }

            // Generate successors
            auto successors = generateSuccessors(state, levelData, physicsSim, config);

            // Add to next layer
            auto& nextLayer = ctx.layers[layer + 1];
            for (auto& succ : successors) {
                SearchKey key = makeSearchKey(succ);

                // Check if better than existing
                auto it = nextLayer.find(key);
                if (it == nextLayer.end() || succ.cost < it->second.cost) {
                    nextLayer.emplace(std::move(key), std::move(succ));
                }
            }
        }

        ctx.layerCounts[layer + 1] = static_cast<int>(ctx.layers[layer + 1].size());
    }

    // Sort solutions by cost
    std::sort(solutions.begin(), solutions.end(),
              [](const SearchState& a, const SearchState& b) {
                  return a.cost < b.cost;
              });

    return solutions;
}

// Search with custom start state (for recovery)
std::vector<SearchState> searchFromState(const PlayerState& startState,
                                          const LevelData& levelData,
                                          PhysicsSimulator* physicsSim,
                                          const SearchConfig& config) {
    SearchState initialState;
    initialState.playerState = startState;
    initialState.tick = 0;
    initialState.inputs.clear();
    initialState.cost = 0.0f;

    return search(initialState, levelData, physicsSim, config);
}

} // namespace layer_dp

} // namespace gdautobot
