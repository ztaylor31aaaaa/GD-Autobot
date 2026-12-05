#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <vector>

#include "pathfinder.hpp"

namespace gdautobot {

namespace search_state {

using ::gdautobot::SearchState;

// State management utilities for pathfinding

// Clone a search state (for branching)
inline SearchState cloneState(const SearchState& state) {
    return state;  // Copy constructor handles it
}

// Merge two states (for beam search merging)
inline bool canMerge(const SearchState& a, const SearchState& b) {
    // States can merge if they have same player state (position, velocity, mode, etc.)
    return a.playerState.x == b.playerState.x &&
           a.playerState.y == b.playerState.y &&
           a.playerState.xVel == b.playerState.xVel &&
           a.playerState.yVel == b.playerState.yVel &&
           a.playerState.mode == b.playerState.mode &&
           a.playerState.mini == b.playerState.mini &&
           a.playerState.upsideDown == b.playerState.upsideDown &&
           a.playerState.speed == b.playerState.speed;
}

// Merge states - keep the one with better score
inline SearchState mergeStates(const SearchState& a, const SearchState& b) {
    return (a.score < b.score) ? a : b;
}

// Check if state is terminal (dead or complete)
inline bool isTerminal(const SearchState& state) {
    return !state.valid || state.complete;
}

// Check if state is promising (worth expanding)
inline bool isPromising(const SearchState& state, float threshold) {
    return state.valid && !state.complete && state.score < threshold;
}

// Get state diversity score (for population diversity)
inline float diversityScore(const SearchState& a, const SearchState& b) {
    float dx = a.playerState.x - b.playerState.x;
    float dy = a.playerState.y - b.playerState.y;
    float dvx = a.playerState.xVel - b.playerState.xVel;
    float dvy = a.playerState.yVel - b.playerState.yVel;
    return std::sqrt(dx*dx + dy*dy + dvx*dvx + dvy*dvy);
}

// Prune similar states
inline void pruneSimilar(std::vector<SearchState>& states, float minDistance = 1.0f) {
    if (states.size() <= 1) return;

    using StateVec = std::vector<SearchState>;
    StateVec pruned;
    pruned.reserve(states.size());

    for (const auto& state : states) {
        bool similar = false;
        for (const auto& kept : pruned) {
            if (diversityScore(state, kept) < minDistance) {
                similar = true;
                break;
            }
        }
        if (!similar) {
            pruned.push_back(state);
        }
    }

    states = std::move(pruned);
}

// State serialization for replay/debug
struct SerializedState {
    int tick;
    float x, y;
    float xVel, yVel;
    float rotation;
    int8_t mode;
    bool mini;
    bool upsideDown;
    float speed;
    bool holding;
    std::vector<uint8_t> inputs;  // Packed tick inputs

    static SerializedState fromSearchState(const SearchState& state) {
        SerializedState s;
        s.tick = state.tick;
        s.x = state.playerState.x;
        s.y = state.playerState.y;
        s.xVel = state.playerState.xVel;
        s.yVel = state.playerState.yVel;
        s.rotation = state.playerState.rotation;
        s.mode = state.playerState.mode;
        s.mini = state.playerState.mini;
        s.upsideDown = state.playerState.upsideDown;
        s.speed = state.playerState.speed;
        s.holding = state.playerState.holding;
        s.inputs.reserve(state.inputs.size());
        for (const auto& input : state.inputs) {
            s.inputs.push_back(input.presses);
            s.inputs.push_back(input.held ? 1 : 0);
        }
        return s;
    }
};

} // namespace search_state

} // namespace gdautobot