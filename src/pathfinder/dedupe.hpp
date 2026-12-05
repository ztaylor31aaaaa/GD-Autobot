#pragma once

#include "pathfinder.hpp"
#include <unordered_map>
#include <vector>

namespace gdautobot {

namespace dedupe {

// Deduplication strategies for pathfinding
// Based on GDSolver's dedupe implementation (MIT licensed)

// Dedupe key generator
inline int generateKey(const PlayerState& state, int tick) {
    // Combine key state variables into a single integer
    // Using bit packing for efficiency

    int key = 0;

    // Position (quantized to 0.1 units)
    int xQuant = static_cast<int>(state.x * 10.0f) & 0xFFFFF;  // 20 bits
    int yQuant = static_cast<int>(state.y * 10.0f) & 0xFFFFF;  // 20 bits

    // Velocity (quantized)
    int xVelQuant = static_cast<int>(state.xVel * 100.0f + 1000.0f) & 0xFFF;  // 12 bits
    int yVelQuant = static_cast<int>(state.yVel * 100.0f + 1000.0f) & 0xFFF;  // 12 bits

    // Mode (4 bits)
    int mode = state.mode & 0xF;

    // Flags (packed)
    int flags = 0;
    flags |= (state.mini ? 1 : 0) << 0;
    flags |= (state.upsideDown ? 1 : 0) << 1;
    flags |= (state.onGround ? 1 : 0) << 2;
    flags |= (static_cast<int>(state.speed * 10.0f) & 0xF) << 3;

    // Pack into 64-bit key (use two 32-bit ints combined)
    // For simplicity, return a hash
    size_t hash = 0;
    hash = (hash * 31) + xQuant;
    hash = (hash * 31) + yQuant;
    hash = (hash * 31) + xVelQuant;
    hash = (hash * 31) + yVelQuant;
    hash = (hash * 31) + mode;
    hash = (hash * 31) + flags;
    hash = (hash * 31) + (tick & 0xFFFF);

    return static_cast<int>(hash);
}

// Alternative: more detailed key for stricter dedup
inline int generateDetailedKey(const PlayerState& state, int tick) {
    size_t hash = 0;

    // Position (higher precision)
    hash = hash * 1000003 + static_cast<int>(state.x * 100.0f);
    hash = hash * 1000003 + static_cast<int>(state.y * 100.0f);

    // Velocity
    hash = hash * 1000003 + static_cast<int>(state.xVel * 1000.0f);
    hash = hash * 1000003 + static_cast<int>(state.yVel * 1000.0f);

    // Rotation (quantized to 1 degree)
    hash = hash * 1000003 + static_cast<int>(state.rotation);

    // Mode and flags
    hash = hash * 1000003 + state.mode;
    hash = hash * 1000003 + (state.mini ? 1 : 0);
    hash = hash * 1000003 + (state.upsideDown ? 1 : 0);
    hash = hash * 1000003 + (state.onGround ? 1 : 0);
    hash = hash * 1000003 + static_cast<int>(state.speed * 100.0f);

    // Dash state
    hash = hash * 1000003 + (state.dashing ? 1 : 0);
    if (state.dashing) {
        hash = hash * 1000003 + state.dashDirection;
    }

    // Robot state
    hash = hash * 1000003 + state.robotJumpPhase;

    // Spider state
    hash = hash * 1000003 + (state.spiderOnWall ? 1 : 0);
    hash = hash * 1000003 + (state.spiderOnCeiling ? 1 : 0);

    // Tick (for temporal dedup)
    hash = hash * 1000003 + (tick & 0xFFFF);

    return static_cast<int>(hash);
}

// Dedupe a vector of states - keep best per key
inline void dedupeStates(std::vector<SearchState>& states, bool detailed = false) {
    if (states.empty()) return;

    std::unordered_map<int, size_t> bestIndex;
    bestIndex.reserve(states.size() * 2);

    for (size_t i = 0; i < states.size(); ++i) {
        int key = detailed
            ? generateDetailedKey(states[i].playerState, states[i].tick)
            : generateKey(states[i].playerState, states[i].tick);

        states[i].key = key;

        auto it = bestIndex.find(key);
        if (it == bestIndex.end()) {
            bestIndex[key] = i;
        } else if (states[i].score < states[it->second].score) {
            it->second = i;
        }
    }

    // Rebuild vector with only best states
    std::vector<SearchState> result;
    result.reserve(bestIndex.size());

    for (const auto& [key, idx] : bestIndex) {
        result.push_back(states[idx]);
    }

    states = std::move(result);
}

// Multi-key dedupe - dedupe on multiple criteria
inline void multiKeyDedupe(std::vector<SearchState>& states, const std::vector<std::function<int(const SearchState&)>>& keyFuncs) {
    if (states.empty() || keyFuncs.empty()) return;

    // Apply each key function in sequence
    for (const auto& keyFunc : keyFuncs) {
        std::unordered_map<int, size_t> bestIndex;
        bestIndex.reserve(states.size() * 2);

        for (size_t i = 0; i < states.size(); ++i) {
            int key = keyFunc(states[i]);
            auto it = bestIndex.find(key);
            if (it == bestIndex.end()) {
                bestIndex[key] = i;
            } else if (states[i].score < states[it->second].score) {
                it->second = i;
            }
        }

        std::vector<SearchState> result;
        result.reserve(bestIndex.size());
        for (const auto& [key, idx] : bestIndex) {
            result.push_back(states[idx]);
        }
        states = std::move(result);

        if (states.size() <= 1) break;
    }
}

// Common key functions for multi-key dedupe
inline int keyPosition(const SearchState& s) {
    return static_cast<int>(s.playerState.x * 10.0f) * 100000 + static_cast<int>(s.playerState.y * 10.0f);
}

inline int keyVelocity(const SearchState& s) {
    return static_cast<int>(s.playerState.xVel * 100.0f) * 10000 + static_cast<int>(s.playerState.yVel * 100.0f);
}

inline int keyMode(const SearchState& s) {
    return s.playerState.mode | (s.playerState.mini ? 16 : 0) | (s.playerState.upsideDown ? 32 : 0);
}

inline int keyRotation(const SearchState& s) {
    return static_cast<int>(s.playerState.rotation);
}

// Dedupe with position + velocity + mode (standard)
inline void dedupeStandard(std::vector<SearchState>& states) {
    multiKeyDedupe(states, {keyPosition, keyVelocity, keyMode});
}

// Dedupe with position only (loose)
inline void dedupeLoose(std::vector<SearchState>& states) {
    multiKeyDedupe(states, {keyPosition});
}

// Dedupe with full state (strict)
inline void dedupeStrict(std::vector<SearchState>& states) {
    multiKeyDedupe(states, {keyPosition, keyVelocity, keyMode, keyRotation});
}

} // namespace dedupe

} // namespace gdautobot