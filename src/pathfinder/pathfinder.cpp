// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <algorithm>
#include <chrono>
#include <random>
#include <vector>
#include <string>
#include <memory>
#include <limits>
#include <cmath>

#include "pathfinder.hpp"
#include "layer_dp.hpp"
#include "beam_search.hpp"
#include "state.hpp"
#include "dedupe.hpp"
#include "cap_waterfill.hpp"
#include "search_key.hpp"
#include "replay_gen.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"

namespace gdautobot {

// Pathfinder implementation
gdautobot::Pathfinder::Pathfinder() = default;

gdautobot::Pathfinder::~Pathfinder() = default;

void gdautobot::Pathfinder::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim, DifficultyOptimizer* difficultyOpt) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
    m_difficultyOpt = difficultyOpt;
    m_config = SearchConfig{};
    m_lastResult = SearchResult{};
    m_stats = Stats{};
    m_searching = false;
    m_cancelRequested = false;
}

void gdautobot::Pathfinder::setAlgorithm(const std::string& algorithm) {
    if (algorithm == "LayerDP") m_config.algorithm = SearchAlgorithm::LayerDP;
    else if (algorithm == "BeamSearch") m_config.algorithm = SearchAlgorithm::BeamSearch;
    else if (algorithm == "Hybrid") m_config.algorithm = SearchAlgorithm::Hybrid;
}

void gdautobot::Pathfinder::setAlgorithm(SearchAlgorithm algorithm) {
    m_config.algorithm = algorithm;
}

void gdautobot::Pathfinder::setMaxSearchTime(int ms) {
    m_config.maxSearchTimeMs = ms;
}

void gdautobot::Pathfinder::setBeamWidth(int width) {
    m_config.beamWidth = width;
}

void gdautobot::Pathfinder::setLayerDpWidth(int width) {
    m_config.layerDpWidth = width;
}

gdautobot::SearchResult gdautobot::Pathfinder::findPath(const PlayerState& startState, int startTick, int maxTicks) {
    m_searching = true;
    m_cancelRequested = false;
    m_searchStartTime = std::chrono::steady_clock::now();

    SearchResult result;

    switch (m_config.algorithm) {
        case SearchAlgorithm::LayerDP:
            result = layer_dp::searchLayerDP(startState, startTick, maxTicks, this);
            break;
        case SearchAlgorithm::BeamSearch:
            result = beam_search::searchBeam(startState, startTick, maxTicks, this);
            break;
        case SearchAlgorithm::Hybrid:
            result = layer_dp::searchLayerDP(startState, startTick, maxTicks, this);
            if (!result.found && m_config.enableHybrid) {
                result = beam_search::searchBeam(startState, startTick, maxTicks, this);
                result.algorithmUsed = "Hybrid";
            }
            break;
    }

    m_searching = false;
    m_lastResult = result;
    updateStats(result);

    return result;
}

gdautobot::SearchResult gdautobot::Pathfinder::searchFromCurrent(const PlayerState& currentState, int currentTick, int maxTicks) {
    return findPath(currentState, currentTick, maxTicks);
}

gdautobot::SearchResult gdautobot::Pathfinder::steer(const PlayerState& state, int ticks, int lookahead) {
    // Steering search - shorter horizon for local optimization
    SearchConfig steerConfig = m_config;
    steerConfig.maxSearchTimeMs = 1000;
    steerConfig.beamWidth = 50;
    steerConfig.layerDpWidth = 20;

    // Use beam search for steering (faster)
    SearchResult result = beam_search::searchBeam(state, 0, ticks, this);
    return result;
}

bool gdautobot::Pathfinder::verifyPath(const PlayerState& startState, const std::vector<TickInput>& inputs, int maxTicks) {
    if (!m_physicsSim) return false;

    PlayerState state = startState;
    for (size_t i = 0; i < inputs.size() && i < static_cast<size_t>(maxTicks); ++i) {
        SimResult result = m_physicsSim->step(state, inputs[i], inputs[i].held, m_physicsSim->getPhysicsDt());
        if (result.died) {
            return false;
        }
    }
    return true;
}

const gdautobot::SearchResult& gdautobot::Pathfinder::getLastResult() const {
    return m_lastResult;
}

const gdautobot::Pathfinder::Stats& gdautobot::Pathfinder::getStats() const {
    return m_stats;
}

void gdautobot::Pathfinder::cancelSearch() {
    m_cancelRequested = true;
}

bool gdautobot::Pathfinder::isSearching() const {
    return m_searching;
}

// Private helpers
void gdautobot::Pathfinder::updateStats(const SearchResult& result) {
    m_stats.totalSearches++;
    if (result.found) {
        m_stats.successfulSearches++;
    } else {
        m_stats.failedSearches++;
    }

    // Update running averages
    float searchTimeMs = static_cast<float>(result.searchTime.count());
    m_stats.avgSearchTimeMs = (m_stats.avgSearchTimeMs * (m_stats.totalSearches - 1) + searchTimeMs) / m_stats.totalSearches;
    m_stats.avgNodesExplored = (m_stats.avgNodesExplored * (m_stats.totalSearches - 1) + result.nodesExplored) / m_stats.totalSearches;
}

bool gdautobot::Pathfinder::checkTimeout() const {
    if (m_config.maxSearchTimeMs <= 0) return false;
    auto elapsed = std::chrono::steady_clock::now() - m_searchStartTime;
    return std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() >= m_config.maxSearchTimeMs;
}

int gdautobot::Pathfinder::generateDedupeKey(const PlayerState& state) const {
    return search_key::generateKey(state, 0).value & 0xFFFFFFFF;
}

float gdautobot::Pathfinder::calculateHeuristic(const PlayerState& state, int tick) const {
    if (!m_levelData) return 0.0f;

    // Simple distance heuristic
    float remainingDistance = m_levelData->length - state.x;
    float timeEstimate = remainingDistance / std::max(0.1f, state.xVel + 1.0f);

    // Penalty for being off-ground in non-vehicle modes
    float penalty = 0.0f;
    if (!state.onGround && !state.upsideDown) {
        penalty += 10.0f;
    }

    return timeEstimate * 10.0f + penalty;
}

std::vector<gdautobot::SearchState> gdautobot::Pathfinder::expandState(const SearchState& state, int maxBranches) {
    std::vector<SearchState> expanded;
    if (!m_physicsSim) return expanded;

    auto inputs = generatePossibleInputs(state.playerState, state.playerState.holding);

    for (int i = 0; i < maxBranches && i < static_cast<int>(inputs.size()); ++i) {
        SearchState nextState = state;
        nextState.tick++;
        nextState.inputs.push_back(inputs[i]);

        SimResult result = m_physicsSim->step(
            nextState.playerState, inputs[i], state.playerState.holding,
            m_physicsSim->getPhysicsDt()
        );

        nextState.survived = result.survived;
        nextState.valid = !result.died;
        nextState.complete = result.complete;

        if (nextState.valid) {
            if (m_difficultyOpt) {
                nextState.score = m_difficultyOpt->calculateScore(nextState);
            }
            nextState.heuristic = calculateHeuristic(nextState.playerState, nextState.tick);
            nextState.key = generateDedupeKey(nextState.playerState);
            nextState.layer = nextState.tick;

            if (inputs.size() > 1 && i > 0) {
                nextState.branchPoint = nextState.tick;
            }

            expanded.push_back(std::move(nextState));
        }
    }

    return expanded;
}

void gdautobot::Pathfinder::pruneStates(std::vector<SearchState>& states, int maxCount) {
    if (static_cast<int>(states.size()) <= maxCount) return;

    std::nth_element(states.begin(), states.begin() + maxCount, states.end(),
        [](const SearchState& a, const SearchState& b) {
            return a.score < b.score;
        });
    states.resize(maxCount);
}

void gdautobot::Pathfinder::applyCapWaterfill(std::vector<SearchState>& states) {
    if (states.empty()) return;

    std::sort(states.begin(), states.end(),
        [](const SearchState& a, const SearchState& b) { return a.score < b.score; });

    size_t keepCount = std::max<size_t>(1, static_cast<size_t>(states.size() * (1.0f - m_config.capWaterfillRatio)));

    std::vector<SearchState> kept;
    kept.reserve(keepCount);
    std::unordered_map<int, int> branchCounts;

    for (const auto& state : states) {
        if (kept.size() < keepCount) {
            kept.push_back(state);
            branchCounts[state.branchPoint]++;
        } else {
            int branchCount = branchCounts[state.branchPoint];
            float avgCount = static_cast<float>(kept.size()) / std::max<size_t>(1, branchCounts.size());
            if (branchCount < avgCount * 0.5f) {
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

    states = std::move(kept);
}

// Input generation
std::vector<gdautobot::TickInput> gdautobot::Pathfinder::generatePossibleInputs(const PlayerState& state, bool holding) {
    std::vector<TickInput> inputs;

    // No press
    inputs.push_back(createInput(false, false));

    // Press (if not already holding, or for vehicle modes)
    if (!holding || state.mode == 1 || state.mode == 3 || state.mode == 4) { // Ship, Bird, Dart
        inputs.push_back(createInput(true, true));
    }

    return inputs;
}

gdautobot::TickInput gdautobot::Pathfinder::createInput(bool press, bool hold) {
    TickInput input;
    input.pressed = press;
    input.held = hold;
    input.timestamp = 0;  // Will be set during search
    return input;
}

} // namespace gdautobot