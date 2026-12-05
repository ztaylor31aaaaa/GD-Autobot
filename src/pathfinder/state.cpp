// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <vector>
#include <memory>

#include "state.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/easing.hpp"

namespace gdautobot {

// SearchState implementation
SearchState::SearchState() = default;

SearchState::SearchState(const SearchState& other)
    : playerState(other.playerState)
    , tick(other.tick)
    , inputs(other.inputs)
    , cost(other.cost)
    , heuristic(other.heuristic)
    , parentTick(other.parentTick)
    , parentIndex(other.parentIndex) {}

SearchState::SearchState(SearchState&& other) noexcept
    : playerState(std::move(other.playerState))
    , tick(other.tick)
    , inputs(std::move(other.inputs))
    , cost(other.cost)
    , heuristic(other.heuristic)
    , parentTick(other.parentTick)
    , parentIndex(other.parentIndex) {}

SearchState& SearchState::operator=(const SearchState& other) {
    if (this != &other) {
        playerState = other.playerState;
        tick = other.tick;
        inputs = other.inputs;
        cost = other.cost;
        heuristic = other.heuristic;
        parentTick = other.parentTick;
        parentIndex = other.parentIndex;
    }
    return *this;
}

SearchState& SearchState::operator=(SearchState&& other) noexcept {
    if (this != &other) {
        playerState = std::move(other.playerState);
        tick = other.tick;
        inputs = std::move(other.inputs);
        cost = other.cost;
        heuristic = other.heuristic;
        parentTick = other.parentTick;
        parentIndex = other.parentIndex;
    }
    return *this;
}

float SearchState::getTotalCost() const {
    return cost + heuristic;
}

void SearchState::clearInputs() {
    inputs.clear();
    inputs.shrink_to_fit();
}

// SearchConfig implementation
SearchConfig::SearchConfig()
    : algorithm(SearchAlgorithm::Hybrid)
    , maxDepth(50000)
    , maxNodes(1000000)
    , maxTime(30.0f)
    , maxSolutions(10)
    , beamWidth(5000)
    , useHeuristic(true)
    , heuristicWeight(0.1f)
    , useDedupe(true)
    , useCapWaterfill(true)
    , fallbackToBeam(true)
    , randomSeed(0) {}

// SearchResult implementation
SearchResult::SearchResult()
    : found(false)
    , timeout(false)
    , bestInputs()
    , finalState()
    , bestScore(std::numeric_limits<float>::infinity())
    , nodesExplored(0)
    , maxDepthReached(0)
    , searchTime()
    , algorithmUsed()
    , searchTree()
    , trace() {}

SearchResult::SearchResult(const SearchResult& other)
    : found(other.found)
    , timeout(other.timeout)
    , bestInputs(other.bestInputs)
    , finalState(other.finalState)
    , bestScore(other.bestScore)
    , nodesExplored(other.nodesExplored)
    , maxDepthReached(other.maxDepthReached)
    , searchTime(other.searchTime)
    , algorithmUsed(other.algorithmUsed)
    , searchTree(other.searchTree)
    , trace(other.trace) {}

SearchResult::SearchResult(SearchResult&& other) noexcept
    : found(other.found)
    , timeout(other.timeout)
    , bestInputs(std::move(other.bestInputs))
    , finalState(std::move(other.finalState))
    , bestScore(other.bestScore)
    , nodesExplored(other.nodesExplored)
    , maxDepthReached(other.maxDepthReached)
    , searchTime(std::move(other.searchTime))
    , algorithmUsed(std::move(other.algorithmUsed))
    , searchTree(std::move(other.searchTree))
    , trace(std::move(other.trace)) {}

SearchResult& SearchResult::operator=(const SearchResult& other) {
    if (this != &other) {
        found = other.found;
        timeout = other.timeout;
        bestInputs = other.bestInputs;
        finalState = other.finalState;
        bestScore = other.bestScore;
        nodesExplored = other.nodesExplored;
        maxDepthReached = other.maxDepthReached;
        searchTime = other.searchTime;
        algorithmUsed = other.algorithmUsed;
        searchTree = other.searchTree;
        trace = other.trace;
    }
    return *this;
}

SearchResult& SearchResult::operator=(SearchResult&& other) noexcept {
    if (this != &other) {
        found = other.found;
        timeout = other.timeout;
        bestInputs = std::move(other.bestInputs);
        finalState = std::move(other.finalState);
        bestScore = other.bestScore;
        nodesExplored = other.nodesExplored;
        maxDepthReached = other.maxDepthReached;
        searchTime = std::move(other.searchTime);
        algorithmUsed = std::move(other.algorithmUsed);
        searchTree = std::move(other.searchTree);
        trace = std::move(other.trace);
    }
    return *this;
}

bool SearchResult::hasSolution() const {
    return found && !bestInputs.empty();
}

int SearchResult::getSolutionLength() const {
    return static_cast<int>(bestInputs.size());
}

std::vector<TickInput> SearchResult::getInputSchedule() const {
    return bestInputs;
}

} // namespace gdautobot
