#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <queue>
#include <algorithm>
#include <limits>
#include <unordered_map>
#include <chrono>

#include "pathfinder.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"

namespace gdautobot {

// Beam Search implementation (fallback from GDSolver/GucciBot)

namespace beam_search {

// Beam entry for priority queue
struct BeamEntry {
    SearchState state;
    float priority;  // score + heuristic (A* style)

    bool operator<(const BeamEntry& other) const {
        return priority > other.priority;  // Min-heap
    }
};

// Beam search with A* style prioritization
inline SearchResult searchBeam(
    const PlayerState& startState,
    int startTick,
    int maxTicks,
    const Pathfinder* finder
) {
    SearchResult result;
    result.algorithmUsed = "BeamSearch";
    auto startTime = std::chrono::steady_clock::now();

    int beamWidth = finder->getConfig().beamWidth;

    // Current beam
    std::vector<BeamEntry> beam;
    beam.reserve(beamWidth);

    // Initial state
    SearchState initial;
    initial.playerState = startState;
    initial.tick = startTick;
    initial.key = finder->generateDedupeKey(startState);
    initial.score = finder->getDifficultyOpt()->calculateScore(initial);
    initial.heuristic = finder->calculateHeuristic(startState, startTick);
    initial.valid = true;
    initial.priority = initial.score + initial.heuristic;

    beam.push_back({initial, initial.priority});

    std::vector<BeamEntry> nextBeam;
    nextBeam.reserve(beamWidth * 4);

    for (int tick = startTick; tick < startTick + maxTicks; ++tick) {
        // Check timeout
        if (finder->checkTimeout()) {
            result.timeout = true;
            break;
        }

        nextBeam.clear();

        // Expand each state in beam
        for (const auto& entry : beam) {
            const auto& state = entry.state;
            if (!state.valid) continue;

            // Generate possible inputs
            auto inputs = finder->generatePossibleInputs(state.playerState, state.playerState.holding);

            for (const auto& input : inputs) {
                SearchState nextState = state;
                nextState.tick = tick + 1;
                nextState.inputs.push_back(input);

                // Simulate one tick
                gdautobot::SimResult simResult = finder->getPhysicsSim()->step(
                    nextState.playerState, input, state.playerState.holding,
                    finder->getPhysicsSim()->getPhysicsDt()
                );

                nextState.survived = simResult.survived;
                nextState.valid = !simResult.died;
                nextState.complete = simResult.complete;

                if (nextState.valid) {
                    nextState.score = finder->getDifficultyOpt()->calculateScore(nextState);
                    nextState.heuristic = finder->calculateHeuristic(nextState.playerState, nextState.tick);
                    nextState.key = finder->generateDedupeKey(nextState.playerState);
                    nextState.priority = nextState.score + nextState.heuristic;

                    nextBeam.push_back({nextState, nextState.priority});

                    // Check for completion
                    if (nextState.complete) {
                        result.found = true;
                        result.bestInputs = nextState.inputs;
                        result.finalState = nextState.playerState;
                        result.bestScore = nextState.score;
                        result.maxDepthReached = tick - startTick + 1;
                        goto search_complete;
                    }
                }
            }
        }

        if (nextBeam.empty()) {
            break;  // No valid states
        }

        // Sort by priority and keep top beamWidth
        std::nth_element(nextBeam.begin(),
                        nextBeam.begin() + std::min<size_t>(beamWidth, nextBeam.size()),
                        nextBeam.end());
        nextBeam.resize(std::min<size_t>(beamWidth, nextBeam.size()));

        // Dedupe if enabled
        if (finder->getConfig().useDedupe) {
            std::unordered_map<int, size_t> bestByKey;
            for (size_t i = 0; i < nextBeam.size(); ++i) {
                int key = nextBeam[i].state.key;
                auto it = bestByKey.find(key);
                if (it == bestByKey.end() || nextBeam[i].priority < nextBeam[it->second].priority) {
                    bestByKey[key] = i;
                }
            }

            std::vector<BeamEntry> deduped;
            deduped.reserve(bestByKey.size());
            for (const auto& [key, idx] : bestByKey) {
                deduped.push_back(nextBeam[idx]);
            }
            nextBeam = std::move(deduped);
        }

        beam = std::move(nextBeam);
    }

search_complete:
    auto endTime = std::chrono::steady_clock::now();
    result.searchTime = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);

    // If not found, return best from final beam
    if (!result.found && !beam.empty()) {
        auto bestIt = std::min_element(beam.begin(), beam.end(),
            [](const BeamEntry& a, const BeamEntry& b) { return a.state.score < b.state.score; });
        result.bestInputs = bestIt->state.inputs;
        result.finalState = bestIt->state.playerState;
        result.bestScore = bestIt->state.score;
        result.maxDepthReached = beam[0].state.tick - startTick;
    }

    return result;
}

// Guided beam search - uses difficulty optimizer to guide
inline SearchResult searchGuidedBeam(
    const PlayerState& startState,
    int startTick,
    int maxTicks,
    const Pathfinder* finder
) {
    // Same as beam search but with difficulty-weighted heuristic
    return searchBeam(startState, startTick, maxTicks, finder);
}

// Iterative deepening beam search
inline SearchResult searchIterativeBeam(
    const PlayerState& startState,
    int startTick,
    int maxTicks,
    const Pathfinder* finder
) {
    SearchResult bestResult;
    bestResult.bestScore = std::numeric_limits<float>::infinity();

    for (int depth = 100; depth <= maxTicks; depth += 100) {
        SearchResult result = searchBeam(startState, startTick, depth, finder);
        if (result.found && result.bestScore < bestResult.bestScore) {
            bestResult = result;
        }
        if (result.timeout) break;
    }

    return bestResult;
}

} // namespace beam_search

} // namespace gdautobot