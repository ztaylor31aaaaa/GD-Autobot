// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <utility>

#include "dedupe.hpp"
#include "state.hpp"
#include "search_key.hpp"

namespace gdautobot {

namespace dedupe {

// Hi/Lo VY Deduplication (from GDSolver, MIT licensed)
// Keeps both highest and lowest y-velocity states for each x-position bucket
// This preserves both "jumping" and "falling" approaches to the same position

struct DedupeContext {
    const SearchConfig& config;
    int bucketCount = 1000;  // X-position buckets
    float bucketSize = 100.0f;  // 100 units per bucket
};

// Get bucket index for X position
int getBucketIndex(float x, const DedupeContext& ctx) {
    int idx = static_cast<int>(x / ctx.bucketSize);
    return std::clamp(idx, 0, ctx.bucketCount - 1);
}

// Deduplicate a single layer
std::unordered_map<SearchKey, SearchState, SearchKeyHash>
deduplicateLayer(const std::unordered_map<SearchKey, SearchState, SearchKeyHash>& layer,
                 const SearchConfig& config) {
    if (layer.empty()) return layer;

    DedupeContext ctx{config};

    // Group by X bucket and mode/gravity/speed
    // Key: (bucket, gameMode, gravity, speed, size, isDual, isMirrored)
    struct GroupKey {
        int bucket;
        int8_t gameMode;
        bool gravity;
        int8_t speed;
        int8_t size;
        bool isDual;
        bool isMirrored;

        bool operator==(const GroupKey& other) const {
            return bucket == other.bucket &&
                   gameMode == other.gameMode &&
                   gravity == other.gravity &&
                   speed == other.speed &&
                   size == other.size &&
                   isDual == other.isDual &&
                   isMirrored == other.isMirrored;
        }
    };

    struct GroupKeyHash {
        size_t operator()(const GroupKey& k) const noexcept {
            size_t h = k.bucket;
            h = h * 31 + k.gameMode;
            h = h * 31 + k.gravity;
            h = h * 31 + k.speed;
            h = h * 31 + k.size;
            h = h * 31 + k.isDual;
            h = h * 31 + k.isMirrored;
            return h;
        }
    };

    // For each group, keep hi and lo vy states
    std::unordered_map<GroupKey, std::vector<SearchState>, GroupKeyHash> groups;

    for (const auto& kv : layer) {
        const SearchState& state = kv.second;
        int bucket = getBucketIndex(state.playerState.x, ctx);

        GroupKey gkey;
        gkey.bucket = bucket;
        gkey.gameMode = state.playerState.gameMode;
        gkey.gravity = state.playerState.gravity;
        gkey.speed = state.playerState.speed;
        gkey.size = state.playerState.size;
        gkey.isDual = state.playerState.isDual;
        gkey.isMirrored = state.playerState.isMirrored;

        groups[gkey].push_back(state);
    }

    // Build deduplicated result
    std::unordered_map<SearchKey, SearchState, SearchKeyHash> result;
    result.reserve(layer.size());

    for (auto& gkv : groups) {
        auto& states = gkv.second;
        if (states.size() <= 2) {
            // Keep all if few states
            for (auto& state : states) {
                SearchKey key = makeSearchKey(state);
                result.emplace(std::move(key), std::move(state));
            }
            continue;
        }

        // Sort by y-velocity
        std::sort(states.begin(), states.end(),
                  [](const SearchState& a, const SearchState& b) {
                      return a.playerState.yVel < b.playerState.yVel;
                  });

        // Keep lowest and highest yVel (plus best cost in middle)
        auto& loState = states.front();
        auto& hiState = states.back();

        SearchKey loKey = makeSearchKey(loState);
        result.emplace(std::move(loKey), loState);

        if (&hiState != &loState) {
            SearchKey hiKey = makeSearchKey(hiState);
            result.emplace(std::move(hiKey), hiState);
        }

        // Also keep best cost state from middle
        if (states.size() > 2) {
            auto bestIt = std::min_element(states.begin() + 1, states.end() - 1,
                                          [](const SearchState& a, const SearchState& b) {
                                              return a.cost < b.cost;
                                          });
            SearchKey bestKey = makeSearchKey(*bestIt);
            result.emplace(std::move(bestKey), std::move(*bestIt));
        }
    }

    return result;
}

// Deduplicate vector of states (for beam search)
std::vector<SearchState> deduplicateVector(const std::vector<SearchState>& states,
                                            const SearchConfig& config) {
    if (states.empty()) return states;

    DedupeContext ctx{config};

    struct GroupKey {
        int bucket;
        int8_t gameMode;
        bool gravity;
        int8_t speed;
        int8_t size;
        bool isDual;
        bool isMirrored;

        bool operator==(const GroupKey& other) const {
            return bucket == other.bucket &&
                   gameMode == other.gameMode &&
                   gravity == other.gravity &&
                   speed == other.speed &&
                   size == other.size &&
                   isDual == other.isDual &&
                   isMirrored == other.isMirrored;
        }
    };

    struct GroupKeyHash {
        size_t operator()(const GroupKey& k) const noexcept {
            size_t h = k.bucket;
            h = h * 31 + k.gameMode;
            h = h * 31 + k.gravity;
            h = h * 31 + k.speed;
            h = h * 31 + k.size;
            h = h * 31 + k.isDual;
            h = h * 31 + k.isMirrored;
            return h;
        }
    };

    std::unordered_map<GroupKey, std::vector<SearchState>, GroupKeyHash> groups;

    for (const auto& state : states) {
        int bucket = getBucketIndex(state.playerState.x, ctx);

        GroupKey gkey;
        gkey.bucket = bucket;
        gkey.gameMode = state.playerState.gameMode;
        gkey.gravity = state.playerState.gravity;
        gkey.speed = state.playerState.speed;
        gkey.size = state.playerState.size;
        gkey.isDual = state.playerState.isDual;
        gkey.isMirrored = state.playerState.isMirrored;

        groups[gkey].push_back(state);
    }

    std::vector<SearchState> result;
    result.reserve(states.size());

    for (auto& gkv : groups) {
        auto& groupStates = gkv.second;
        if (groupStates.size() <= 2) {
            for (auto& state : groupStates) {
                result.push_back(state);
            }
            continue;
        }

        std::sort(groupStates.begin(), groupStates.end(),
                  [](const SearchState& a, const SearchState& b) {
                      return a.playerState.yVel < b.playerState.yVel;
                  });

        result.push_back(groupStates.front());
        result.push_back(groupStates.back());

        if (groupStates.size() > 2) {
            auto bestIt = std::min_element(groupStates.begin() + 1, groupStates.end() - 1,
                                          [](const SearchState& a, const SearchState& b) {
                                              return a.cost < b.cost;
                                          });
            result.push_back(*bestIt);
        }
    }

    return result;
}

// Full dedupe with exact key matching (for final cleanup)
std::unordered_map<SearchKey, SearchState, SearchKeyHash>
exactDeduplicate(const std::unordered_map<SearchKey, SearchState, SearchKeyHash>& layer,
                 const SearchConfig& config) {
    // Exact key matching - keep best cost for each exact key
    std::unordered_map<SearchKey, SearchState, SearchKeyHash> result;
    result.reserve(layer.size());

    for (const auto& kv : layer) {
        auto it = result.find(kv.first);
        if (it == result.end() || kv.second.cost < it->second.cost) {
            result.emplace(kv.first, kv.second);
        }
    }

    return result;
}

} // namespace dedupe

} // namespace gdautobot
