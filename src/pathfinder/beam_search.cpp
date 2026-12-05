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

#include "beam_search.hpp"
#include "state.hpp"
#include "dedupe.hpp"
#include "cap_waterfill.hpp"
#include "search_key.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace beam_search {

// Beam Search implementation (fallback algorithm)
// Uses beam width to limit frontier size at each depth

struct BeamSearchContext {
    const LevelData* levelData;
    PhysicsSimulator* physicsSim;
    SearchConfig config;
    std::chrono::steady_clock::time_point startTime;
    int nodesExpanded = 0;
    int maxDepth = 0;

    // Frontier: current layer states
    std::vector<SearchState> frontier;
    std::vector<SearchState> nextFrontier;
};

// Create search key from state
SearchKey makeSearchKey(const SearchState& state) {
    SearchKey key;
    key.x = static_cast<int32_t>(state.playerState.x * 100.0f);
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

// Check if state is goal
bool isGoal(const SearchState& state, const LevelData& levelData) {
    float levelLength = levelData.getLevelLength();
    return state.playerState.x >= levelLength - 50.0f;
}

// Check if state is valid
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

    static const std::vector<TickInput> possibleInputs = {
        {0, false},   // No input
        {1, true},    // Press
        {0, true},    // Hold
        {0, false},   // Release (same as no input in our model)
    };

    for (const auto& input : possibleInputs) {
        bool pressed = (input.presses & 1) != 0;
        bool held = input.held;

        bool isClickMode = GameModeParams::isClickMode(state.playerState.gameMode);
        bool isHoldMode = GameModeParams::isHoldMode(state.playerState.gameMode);

        if (isClickMode && held && !pressed && !state.playerState.wasHolding) {
            continue;
        }

        SearchState nextState = state;
        nextState.tick++;
        nextState.inputs.push_back(input);

        auto result = physicsSim->step(nextState.playerState, input, held, physicsSim->getPhysicsDt());

        if (result.died) continue;
        if (!isValid(nextState, levelData)) continue;

        nextState.cost = state.cost + 1.0f;
        if (pressed) nextState.cost += 0.01f;

        if (config.useHeuristic) {
            float h = heuristic(nextState, levelData);
            nextState.cost += h * config.heuristicWeight;
        }

        successors.push_back(std::move(nextState));
    }

    return successors;
}

// Heuristic function
float heuristic(const SearchState& state, const LevelData& levelData) {
    float levelLength = levelData.getLevelLength();
    float remainingDist = std::max(0.0f, levelLength - state.playerState.x);
    float speedMult = GameModeParams::getSpeedMultiplier(state.playerState.speed);
    float estimatedTicks = remainingDist / (SPEED_BASE * speedMult * physics_const::PHYSICS_DT);
    return estimatedTicks * 0.001f;
}

// Beam search main loop
std::vector<SearchState> search(const SearchState& initialState,
                                const LevelData& levelData,
                                PhysicsSimulator* physicsSim,
                                const SearchConfig& config) {
    BeamSearchContext ctx;
    ctx.levelData = &levelData;
    ctx.physicsSim = physicsSim;
    ctx.config = config;
    ctx.startTime = std::chrono::steady_clock::now();

    ctx.frontier.clear();
    ctx.frontier.push_back(initialState);

    std::vector<SearchState> solutions;

    for (int depth = 0; depth < config.maxDepth; ++depth) {
        // Check time limit
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - ctx.startTime).count();
        if (elapsed > config.maxTime) break;

        // Check node limit
        if (ctx.nodesExpanded >= config.maxNodes) break;

        if (ctx.frontier.empty()) break;

        ctx.maxDepth = std::max(ctx.maxDepth, depth);

        // Deduplicate current frontier
        if (config.useDedupe) {
            // Convert to map for dedupe
            std::unordered_map<SearchKey, SearchState, SearchKeyHash> layerMap;
            for (auto& state : ctx.frontier) {
                SearchKey key = makeSearchKey(state);
                auto it = layerMap.find(key);
                if (it == layerMap.end() || state.cost < it->second.cost) {
                    layerMap.emplace(std::move(key), std::move(state));
                }
            }
            ctx.frontier.clear();
            for (auto& kv : layerMap) {
                ctx.frontier.push_back(std::move(kv.second));
            }
        }

        // Cap waterfill
        if (config.useCapWaterfill) {
            // Convert to map for cap_waterfill
            std::unordered_map<SearchKey, SearchState, SearchKeyHash> layerMap;
            for (auto& state : ctx.frontier) {
                SearchKey key = makeSearchKey(state);
                layerMap.emplace(std::move(key), std::move(state));
            }
            cap_waterfill::apply(layerMap, config.beamWidth, config);
            ctx.frontier.clear();
            for (auto& kv : layerMap) {
                ctx.frontier.push_back(std::move(kv.second));
            }
        }

        // Sort by cost and keep beam width
        std::sort(ctx.frontier.begin(), ctx.frontier.end(),
                  [](const SearchState& a, const SearchState& b) {
                      return a.cost < b.cost;
                  });

        if (static_cast<int>(ctx.frontier.size()) > config.beamWidth) {
            ctx.frontier.resize(config.beamWidth);
        }

        // Expand frontier
        ctx.nextFrontier.clear();
        ctx.nextFrontier.reserve(ctx.frontier.size() * 4);

        for (auto& state : ctx.frontier) {
            ctx.nodesExpanded++;

            if (isGoal(state, levelData)) {
                solutions.push_back(state);
                if (static_cast<int>(solutions.size()) >= config.maxSolutions) {
                    return solutions;
                }
                continue;
            }

            auto successors = generateSuccessors(state, levelData, physicsSim, config);
            for (auto& succ : successors) {
                ctx.nextFrontier.push_back(std::move(succ));
            }
        }

        // Deduplicate next frontier
        if (config.useDedupe && !ctx.nextFrontier.empty()) {
            std::unordered_map<SearchKey, SearchState, SearchKeyHash> nextMap;
            for (auto& state : ctx.nextFrontier) {
                SearchKey key = makeSearchKey(state);
                auto it = nextMap.find(key);
                if (it == nextMap.end() || state.cost < it->second.cost) {
                    nextMap.emplace(std::move(key), std::move(state));
                }
            }
            ctx.nextFrontier.clear();
            for (auto& kv : nextMap) {
                ctx.nextFrontier.push_back(std::move(kv.second));
            }
        }

        // Move next frontier to current
        ctx.frontier = std::move(ctx.nextFrontier);
    }

    // Sort solutions by cost
    std::sort(solutions.begin(), solutions.end(),
              [](const SearchState& a, const SearchState& b) {
                  return a.cost < b.cost;
              });

    return solutions;
}

// Search with custom start state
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

} // namespace beam_search

} // namespace gdautobot
