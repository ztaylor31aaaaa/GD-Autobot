// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <limits>

#include "cap_waterfill.hpp"
#include "state.hpp"
#include "search_key.hpp"

namespace gdautobot {

namespace cap_waterfill {

// Cap Waterfill Algorithm (from GDSolver, MIT licensed)
// Protects minority branches by ensuring diversity in the search frontier
// Uses "water filling" to allocate capacity across groups proportionally

struct WaterfillContext {
    int maxCapacity;
    float minorityProtection;  // Minimum fraction for small groups
    float diversityWeight;     // Weight for diversity vs quality
};

// Group states by high-level characteristics
struct BranchGroup {
    int8_t gameMode;
    bool gravity;
    int8_t speed;
    int8_t size;
    bool isDual;
    bool isMirrored;

    bool operator==(const BranchGroup& other) const {
        return gameMode == other.gameMode &&
               gravity == other.gravity &&
               speed == other.speed &&
               size == other.size &&
               isDual == other.isDual &&
               isMirrored == other.isMirrored;
    }
};

struct BranchGroupHash {
    size_t operator()(const BranchGroup& k) const noexcept {
        size_t h = k.gameMode;
        h = h * 31 + k.gravity;
        h = h * 31 + k.speed;
        h = h * 31 + k.size;
        h = h * 31 + k.isDual;
        h = h * 31 + k.isMirrored;
        return h;
    }
};

// Apply cap waterfill to layer
void apply(std::unordered_map<SearchKey, SearchState, SearchKeyHash>& layer,
           int maxCapacity,
           const SearchConfig& config) {
    if (static_cast<int>(layer.size()) <= maxCapacity) return;

    WaterfillContext ctx;
    ctx.maxCapacity = maxCapacity;
    ctx.minorityProtection = 0.1f;  // At least 10% for each group
    ctx.diversityWeight = 0.3f;

    // Group states
    std::unordered_map<BranchGroup, std::vector<SearchState>, BranchGroupHash> groups;

    for (auto& kv : layer) {
        const SearchState& state = kv.second;

        BranchGroup group;
        group.gameMode = state.playerState.gameMode;
        group.gravity = state.playerState.gravity;
        group.speed = state.playerState.speed;
        group.size = state.playerState.size;
        group.isDual = state.playerState.isDual;
        group.isMirrored = state.playerState.isMirrored;

        groups[group].push_back(state);
    }

    // Sort each group by cost (best first)
    for (auto& gkv : groups) {
        std::sort(gkv.second.begin(), gkv.second.end(),
                  [](const SearchState& a, const SearchState& b) {
                      return a.cost < b.cost;
                  });
    }

    // Calculate target sizes using water fill
    int numGroups = static_cast<int>(groups.size());
    if (numGroups == 0) return;

    int minPerGroup = std::max(1, static_cast<int>(maxCapacity * ctx.minorityProtection));
    int remainingCapacity = maxCapacity;

    // First pass: allocate minimum to each group
    std::unordered_map<BranchGroup, int, BranchGroupHash> targets;
    for (auto& gkv : groups) {
        int target = std::min(minPerGroup, static_cast<int>(gkv.second.size()));
        targets[gkv.first] = target;
        remainingCapacity -= target;
    }

    // Second pass: water fill remaining capacity by quality
    // Sort groups by best state cost
    std::vector<std::pair<BranchGroup, float>> groupQuality;
    groupQuality.reserve(groups.size());

    for (auto& gkv : groups) {
        float bestCost = gkv.second.empty() ? std::numeric_limits<float>::infinity()
                                            : gkv.second.front().cost;
        groupQuality.emplace_back(gkv.first, bestCost);
    }

    std::sort(groupQuality.begin(), groupQuality.end(),
              [](const auto& a, const auto& b) {
                  return a.second < b.second;  // Better quality first
              });

    // Distribute remaining capacity
    for (size_t i = 0; i < groupQuality.size() && remainingCapacity > 0; ++i) {
        const auto& group = groupQuality[i].first;
        auto& states = groups[group];
        int available = static_cast<int>(states.size()) - targets[group];
        int add = std::min(available, remainingCapacity);
        targets[group] += add;
        remainingCapacity -= add;
    }

    // Build result
    std::unordered_map<SearchKey, SearchState, SearchKeyHash> result;
    result.reserve(maxCapacity);

    for (auto& gkv : groups) {
        const auto& group = gkv.first;
        auto& states = gkv.second;
        int target = targets[group];

        for (int i = 0; i < target && i < static_cast<int>(states.size()); ++i) {
            SearchKey key = makeSearchKey(states[i]);
            result.emplace(std::move(key), std::move(states[i]));
        }
    }

    layer = std::move(result);
}

// Apply cap waterfill to vector (for beam search)
void apply(std::vector<SearchState>& states, int maxCapacity,
           const SearchConfig& config) {
    if (static_cast<int>(states.size()) <= maxCapacity) return;

    // Convert to map for processing
    std::unordered_map<SearchKey, SearchState, SearchKeyHash> layer;
    layer.reserve(states.size());
    for (auto& state : states) {
        SearchKey key = makeSearchKey(state);
        layer.emplace(std::move(key), std::move(state));
    }

    apply(layer, maxCapacity, config);

    // Convert back to vector
    states.clear();
    states.reserve(layer.size());
    for (auto& kv : layer) {
        states.push_back(std::move(kv.second));
    }
}

// Advanced waterfill with diversity scoring
void applyWithDiversity(std::unordered_map<SearchKey, SearchState, SearchKeyHash>& layer,
                        int maxCapacity,
                        const SearchConfig& config) {
    if (static_cast<int>(layer.size()) <= maxCapacity) return;

    // Group by branch characteristics
    std::unordered_map<BranchGroup, std::vector<SearchState>, BranchGroupHash> groups;

    for (auto& kv : layer) {
        const SearchState& state = kv.second;

        BranchGroup group;
        group.gameMode = state.playerState.gameMode;
        group.gravity = state.playerState.gravity;
        group.speed = state.playerState.speed;
        group.size = state.playerState.size;
        group.isDual = state.playerState.isDual;
        group.isMirrored = state.playerState.isMirrored;

        groups[group].push_back(state);
    }

    // Sort each group by cost
    for (auto& gkv : groups) {
        std::sort(gkv.second.begin(), gkv.second.end(),
                  [](const SearchState& a, const SearchState& b) {
                      return a.cost < b.cost;
                  });
    }

    // Score each state with diversity bonus
    struct ScoredState {
        SearchState state;
        float score;
        BranchGroup group;
    };

    std::vector<ScoredState> allScored;
    allScored.reserve(layer.size());

    int numGroups = static_cast<int>(groups.size());

    for (auto& gkv : groups) {
        const BranchGroup& group = gkv.first;
        auto& states = gkv.second;

        for (size_t i = 0; i < states.size(); ++i) {
            ScoredState ss;
            ss.state = states[i];
            ss.group = group;
            // Base score is negative cost (lower cost = higher score)
            // Diversity bonus for states in underrepresented groups
            float diversityBonus = 1.0f / (1.0f + states.size()) * 0.1f;
            ss.score = -states[i].cost + diversityBonus;
            allScored.push_back(std::move(ss));
        }
    }

    // Sort by score (highest first)
    std::sort(allScored.begin(), allScored.end(),
              [](const ScoredState& a, const ScoredState& b) {
                  return a.score > b.score;
              });

    // Keep top states
    std::unordered_map<SearchKey, SearchState, SearchKeyHash> result;
    result.reserve(maxCapacity);

    for (size_t i = 0; i < allScored.size() && static_cast<int>(result.size()) < maxCapacity; ++i) {
        SearchKey key = makeSearchKey(allScored[i].state);
        result.emplace(std::move(key), std::move(allScored[i].state));
    }

    layer = std::move(result);
}

} // namespace cap_waterfill

} // namespace gdautobot
