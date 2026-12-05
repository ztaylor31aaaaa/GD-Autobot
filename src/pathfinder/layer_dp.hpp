#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <limits>
#include <chrono>

#include "pathfinder.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"

namespace gdautobot {

// Layer DP implementation (from GDSolver, MIT licensed)
// Dynamic programming with layer-by-layer expansion and deduplication

namespace layer_dp {

// Layer represents a set of states at the same tick
struct Layer {
    int tick = 0;
    std::vector<SearchState> states;
    std::unordered_map<int, size_t> dedupeMap;  // key -> state index

    void clear() {
        states.clear();
        dedupeMap.clear();
    }

    size_t size() const { return states.size(); }
    bool empty() const { return states.empty(); }
};

// Dedup a layer - keep only best state per key
inline void dedupeLayer(Layer& layer, bool keepBest = true) {
    if (layer.states.empty()) return;

    std::unordered_map<int, size_t> bestIndices;

    for (size_t i = 0; i < layer.states.size(); ++i) {
        const auto& state = layer.states[i];
        int key = state.key;

        auto it = bestIndices.find(key);
        if (it == bestIndices.end()) {
            bestIndices[key] = i;
        } else if (keepBest && state.score < layer.states[it->second].score) {
            it->second = i;
        }
    }

    // Rebuild layer with only best states
    std::vector<SearchState> newStates;
    newStates.reserve(bestIndices.size());

    std::unordered_map<int, size_t> newDedupeMap;
    size_t newIndex = 0;
    for (const auto& [key, idx] : bestIndices) {
        newStates.push_back(layer.states[idx]);
        newDedupeMap[key] = newIndex++;
    }

    layer.states = std::move(newStates);
    layer.dedupeMap = std::move(newDedupeMap);
}

// Cap waterfill - protect minority branches (from GDSolver)
inline void capWaterfill(Layer& layer, float ratio = 0.1f) {
    if (layer.states.empty()) return;

    // Sort by score
    std::sort(layer.states.begin(), layer.states.end(),
              [](const SearchState& a, const SearchState& b) { return a.score < b.score; });

    // Keep top (1-ratio) states, but ensure at least some diversity
    size_t keepCount = std::max<size_t>(1, static_cast<size_t>(layer.states.size() * (1.0f - ratio)));

    // But also ensure we keep states from different branches
    std::vector<SearchState> kept;
    kept.reserve(keepCount);
    std::unordered_map<int, int> branchCounts;

    for (const auto& state : layer.states) {
        if (kept.size() < keepCount) {
            kept.push_back(state);
            branchCounts[state.branchPoint]++;
        } else {
            // Check if this branch is underrepresented
            int branchCount = branchCounts[state.branchPoint];
            float avgCount = static_cast<float>(kept.size()) / std::max<size_t>(1, branchCounts.size());
            if (branchCount < avgCount * 0.5f) {
                // Replace worst state from overrepresented branch
                auto worstIt = std::max_element(kept.begin(), kept.end(),
                    [&branchCounts](const SearchState& a, const SearchState& b) {
                        int ca = branchCounts[a.branchPoint];
                        int cb = branchCounts[b.branchPoint];
                        if (ca != cb) return ca > cb;
                        return a.score > b.score;
                    });
                if (worstIt != kept.end() && branchCounts[worstIt->branchPoint] > branchCount) {
                    branchCounts[worstIt->branchPoint]--;
                    *worstIt = state;
                    branchCounts[state.branchPoint]++;
                }
            }
        }
    }

    layer.states = std::move(kept);

    // Rebuild dedupe map
    layer.dedupeMap.clear();
    for (size_t i = 0; i < layer.states.size(); ++i) {
        layer.dedupeMap[layer.states[i].key] = i;
    }
}

// Step a layer forward (generate next layer)
inline Layer stepLayer(const Layer& current, const Pathfinder* finder, int maxBranches) {
    Layer next;
    next.tick = current.tick + 1;
    next.states.reserve(current.states.size() * maxBranches);

    for (size_t i = 0; i < current.states.size(); ++i) {
        const auto& state = current.states[i];
        if (!state.valid) continue;

        // Generate possible inputs
        auto inputs = finder->generatePossibleInputs(state.playerState, state.playerState.holding);

        for (size_t b = 0; b < inputs.size() && b < static_cast<size_t>(maxBranches); ++b) {
            SearchState nextState = state;
            nextState.tick = next.tick;
            nextState.inputs.push_back(inputs[b]);
            nextState.parentIndex = static_cast<int>(i);

            // Simulate one tick
            gdautobot::SimResult result = finder->getPhysicsSim()->step(
                nextState.playerState, inputs[b], state.playerState.holding,
                finder->getPhysicsSim()->getPhysicsDt()
            );

            nextState.survived = result.survived;
            nextState.valid = !result.died;
            nextState.complete = result.complete;

            if (nextState.valid) {
                // Calculate scores
                nextState.score = finder->getDifficultyOpt()->calculateScore(nextState);
                nextState.heuristic = finder->calculateHeuristic(nextState.playerState, nextState.tick);

                // Generate dedupe key
                nextState.key = finder->generateDedupeKey(nextState.playerState);
                nextState.layer = next.tick;

                // Check if this is a branch point
                if (inputs.size() > 1 && b > 0) {
                    nextState.branchPoint = next.tick;
                }

                next.states.push_back(std::move(nextState));
            }
        }
    }

    return next;
}

// Main layer DP search
inline SearchResult searchLayerDP(
    const PlayerState& startState,
    int startTick,
    int maxTicks,
    const Pathfinder* finder
) {
    SearchResult result;
    result.algorithmUsed = "LayerDP";
    auto startTime = std::chrono::steady_clock::now();

    // Initialize first layer
    Layer current;
    current.tick = startTick;

    SearchState initial;
    initial.playerState = startState;
    initial.tick = startTick;
    initial.key = finder->generateDedupeKey(startState);
    initial.layer = startTick;
    initial.score = finder->getDifficultyOpt()->calculateScore(initial);
    initial.heuristic = finder->calculateHeuristic(startState, startTick);
    initial.valid = true;

    current.states.push_back(initial);
    current.dedupeMap[initial.key] = 0;

    int maxWidth = finder->getConfig().layerDpWidth;

    for (int tick = startTick; tick < startTick + maxTicks; ++tick) {
        // Check timeout
        if (finder->checkTimeout()) {
            result.timeout = true;
            break;
        }

        // Step to next layer
        Layer next = stepLayer(current, finder, 4);  // Max 4 branches per state

        if (next.states.empty()) {
            // No valid states - search failed
            break;
        }

        // Dedupe
        if (finder->getConfig().useDedupe) {
            dedupeLayer(next);
        }

        // Cap waterfill
        if (finder->getConfig().useCapWaterfill) {
            capWaterfill(next, finder->getConfig().capWaterfillRatio);
        }

        // Prune to max width
        if (next.states.size() > static_cast<size_t>(maxWidth)) {
            std::nth_element(next.states.begin(),
                            next.states.begin() + maxWidth,
                            next.states.end(),
                            [](const SearchState& a, const SearchState& b) {
                                return a.score < b.score;
                            });
            next.states.resize(maxWidth);

            // Rebuild dedupe map
            next.dedupeMap.clear();
            for (size_t i = 0; i < next.states.size(); ++i) {
                next.dedupeMap[next.states[i].key] = i;
            }
        }

        // Check for completion
        for (const auto& state : next.states) {
            if (state.complete) {
                result.found = true;
                result.bestInputs = state.inputs;
                result.finalState = state.playerState;
                result.bestScore = state.score;
                result.maxDepthReached = tick - startTick;
                goto search_complete;
            }
        }

        current = std::move(next);
    }

search_complete:
    auto endTime = std::chrono::steady_clock::now();
    result.searchTime = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    result.nodesExplored = 0;  // Would need to track during search

    // If not found but have states, return best incomplete
    if (!result.found && !current.states.empty()) {
        auto bestIt = std::min_element(current.states.begin(), current.states.end(),
            [](const SearchState& a, const SearchState& b) { return a.score < b.score; });
        result.bestInputs = bestIt->inputs;
        result.finalState = bestIt->playerState;
        result.bestScore = bestIt->score;
        result.maxDepthReached = current.tick - startTick;
    }

    return result;
}

} // namespace layer_dp

} // namespace gdautobot