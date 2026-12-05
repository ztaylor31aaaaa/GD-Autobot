#pragma once

#include "pathfinder.hpp"
#include <cstdint>

// MSVC compatibility for popcount
#if defined(_MSC_VER)
    #include <intrin.h>
    #pragma intrinsic(_mm_popcnt_u64)
    inline int popcount64(uint64_t x) {
        return static_cast<int>(_mm_popcnt_u64(x));
    }
#else
    inline int popcount64(uint64_t x) {
        return __builtin_popcountll(x);
    }
#endif

namespace gdautobot {

namespace search_key {

// Search key generation for deduplication and state comparison
// Based on GDSolver's search key implementation (MIT licensed)

// Compact search key (64-bit)
struct SearchKey {
    uint64_t value = 0;

    bool operator==(const SearchKey& other) const { return value == other.value; }
    bool operator!=(const SearchKey& other) const { return value != other.value; }
    bool operator<(const SearchKey& other) const { return value < other.value; }
};

// Hash function for unordered_map
struct SearchKeyHash {
    size_t operator()(const SearchKey& key) const noexcept {
        return std::hash<uint64_t>{}(key.value);
    }
};

// Generate search key from player state
inline SearchKey generateKey(const PlayerState& state, int tick) {
    SearchKey key;

    // Pack state into 64 bits:
    // Bits 0-15:  x position (quantized to 0.01, range ~655 units)
    // Bits 16-31: y position (quantized to 0.01, range ~655 units)
    // Bits 32-39: x velocity (quantized, 8 bits)
    // Bits 40-47: y velocity (quantized, 8 bits)
    // Bits 48-51: mode (4 bits, 0-15)
    // Bit 52:     mini
    // Bit 53:     upsideDown
    // Bit 54:     onGround
    // Bits 55-58: speed (quantized, 4 bits)
    // Bits 59-63: tick (5 bits, modulo 32)

    uint64_t x = (static_cast<uint64_t>(state.x * 100.0f) & 0xFFFF);
    uint64_t y = (static_cast<uint64_t>(state.y * 100.0f) & 0xFFFF);
    uint64_t xv = (static_cast<uint64_t>((state.xVel + 16.0f) * 8.0f) & 0xFF);
    uint64_t yv = (static_cast<uint64_t>((state.yVel + 16.0f) * 8.0f) & 0xFF);
    uint64_t mode = (state.mode & 0xF);
    uint64_t mini = (state.mini ? 1 : 0);
    uint64_t upsideDown = (state.upsideDown ? 1 : 0);
    uint64_t onGround = (state.onGround ? 1 : 0);
    uint64_t speed = (static_cast<uint64_t>(state.speed * 10.0f) & 0xF);
    uint64_t tickBits = (tick & 0x1F);

    key.value = x | (y << 16) | (xv << 32) | (yv << 40) |
                (mode << 48) | (mini << 52) | (upsideDown << 53) |
                (onGround << 54) | (speed << 55) | (tickBits << 59);

    return key;
}

// Generate detailed search key (128-bit using two 64-bit)
struct DetailedSearchKey {
    uint64_t lo = 0;
    uint64_t hi = 0;

    bool operator==(const DetailedSearchKey& other) const {
        return lo == other.lo && hi == other.hi;
    }
    bool operator!=(const DetailedSearchKey& other) const {
        return lo != other.lo || hi != other.hi;
    }
    bool operator<(const DetailedSearchKey& other) const {
        return hi < other.hi || (hi == other.hi && lo < other.lo);
    }
};

struct DetailedSearchKeyHash {
    size_t operator()(const DetailedSearchKey& key) const noexcept {
        return std::hash<uint64_t>{}(key.lo) ^ (std::hash<uint64_t>{}(key.hi) << 1);
    }
};

// Generate detailed key with more precision
inline DetailedSearchKey generateDetailedKey(const PlayerState& state, int tick) {
    DetailedSearchKey key;

    // Low 64 bits: position, velocity, mode
    key.lo = generateKey(state, tick).value;

    // High 64 bits: rotation, dash state, robot state, spider state
    uint64_t rot = (static_cast<uint64_t>(state.rotation + 360.0f) * 100.0f) & 0xFFFFF;  // 20 bits
    uint64_t dashing = (state.dashing ? 1 : 0);
    uint64_t dashDir = (state.dashDirection & 0x3);
    uint64_t dashTime = (static_cast<uint64_t>(state.dashTime * 10.0f) & 0xFF);
    uint64_t robotPhase = (state.robotJumpPhase & 0xF);
    uint64_t spiderWall = (state.spiderOnWall ? 1 : 0);
    uint64_t spiderCeiling = (state.spiderOnCeiling ? 1 : 0);
    uint64_t birdBoost = (static_cast<uint64_t>(state.birdBoost * 100.0f) & 0xFF);
    uint64_t waveAngle = (static_cast<uint64_t>(state.waveAngle + 180.0f) * 100.0f) & 0xFFFF;
    uint64_t swingAngle = (static_cast<uint64_t>(state.swingAngle + 180.0f) * 100.0f) & 0xFFFF;
    uint64_t platformerJumps = (state.platformerJumps & 0x3);

    key.hi = rot | (dashing << 20) | (dashDir << 21) | (dashTime << 23) |
             (robotPhase << 31) | (spiderWall << 35) | (spiderCeiling << 36) |
             (birdBoost << 37) | (waveAngle << 45) | (swingAngle << 61);

    return key;
}

// Key for specific game modes (less state for vehicle modes)
inline SearchKey generateModeKey(const PlayerState& state, int tick) {
    if (state.mode == 1 || state.mode == 3 || state.mode == 4) {  // Ship, Bird, Dart
        // Vehicles don't need ground state, rotation is derived
        SearchKey key;
        uint64_t x = (static_cast<uint64_t>(state.x * 100.0f) & 0xFFFF);
        uint64_t y = (static_cast<uint64_t>(state.y * 100.0f) & 0xFFFF);
        uint64_t xv = (static_cast<uint64_t>((state.xVel + 16.0f) * 8.0f) & 0xFF);
        uint64_t yv = (static_cast<uint64_t>((state.yVel + 16.0f) * 8.0f) & 0xFF);
        uint64_t mode = (state.mode & 0xF);
        uint64_t mini = (state.mini ? 1 : 0);
        uint64_t upsideDown = (state.upsideDown ? 1 : 0);
        uint64_t speed = (static_cast<uint64_t>(state.speed * 10.0f) & 0xF);
        uint64_t tickBits = (tick & 0x1F);

        key.value = x | (y << 16) | (xv << 32) | (yv << 40) |
                    (mode << 48) | (mini << 52) | (upsideDown << 53) |
                    (speed << 54) | (tickBits << 58);
        return key;
    }
    return generateKey(state, tick);
}

// Distance between two keys (for similarity)
inline int keyDistance(const SearchKey& a, const SearchKey& b) {
    // XOR and count bits (Hamming distance approximation)
    uint64_t diff = a.value ^ b.value;
    return popcount64(diff);
}

// Check if keys are similar (within threshold)
inline bool keysSimilar(const SearchKey& a, const SearchKey& b, int threshold = 10) {
    return keyDistance(a, b) <= threshold;
}

// Extract components from key (for debugging)
inline void decodeKey(const SearchKey& key, PlayerState& outState, int& outTick) {
    outState.x = (key.value & 0xFFFF) / 100.0f;
    outState.y = ((key.value >> 16) & 0xFFFF) / 100.0f;
    outState.xVel = ((key.value >> 32) & 0xFF) / 8.0f - 16.0f;
    outState.yVel = ((key.value >> 40) & 0xFF) / 8.0f - 16.0f;
    outState.mode = (key.value >> 48) & 0xF;
    outState.mini = (key.value >> 52) & 1;
    outState.upsideDown = (key.value >> 53) & 1;
    outState.onGround = (key.value >> 54) & 1;
    outState.speed = ((key.value >> 55) & 0xF) / 10.0f;
    outTick = (key.value >> 59) & 0x1F;
}

} // namespace search_key

} // namespace gdautobot