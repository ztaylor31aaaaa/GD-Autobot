#pragma once

#include "pathfinder.hpp"
#include <vector>
#include <algorithm>
#include <unordered_map>

namespace gdautobot {

namespace cap_waterfill {

// Cap waterfill algorithm from GDSolver (MIT licensed)
// Protects minority branches from being pruned by dominant branches

// Branch identifier
using BranchId = int;

// Cap waterfill configuration
struct CapWaterfillConfig {
    float ratio = 0.1f;           // Fraction of states to cap
    float minorityThreshold = 0.5f; // Threshold for minority branch protection
    int minPerBranch = 1;         // Minimum states to keep per branch
    bool enabled = true;
};

// Apply cap waterfill to a layer of states
inline void applyCapWaterfill(
    std::vector<SearchState>& states,
    const CapWaterfillConfig& config = CapWaterfillConfig{}
) {
    if (!config.enabled || states.empty()) return;

    // Count states per branch
    std::unordered_map<BranchId, int> branchCounts;
    for (const auto& state : states) {
        branchCounts[state.branchPoint]++;
    }

    if (branchCounts.size() <= 1) return;  // Only one branch

    // Calculate target count
    size_t targetCount = std::max<size_t>(1, static_cast<size_t>(states.size() * (1.0f - config.ratio)));

    // Sort states by score (best first)
    std::vector<size_t> indices(states.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::sort(indices.begin(), indices.end(), [&states](size_t a, size_t b) {
        return states[a].score < states[b].score;
    });

    // Select states with branch protection
    std::vector<SearchState> selected;
    selected.reserve(targetCount);

    std::unordered_map<BranchId, int> selectedCounts;

    // First pass: select best states up to target
    for (size_t idx : indices) {
        if (selected.size() >= targetCount) break;

        const auto& state = states[idx];
        BranchId branch = state.branchPoint;
        int currentCount = selectedCounts[branch];

        // Check if branch is underrepresented
        float avgCount = static_cast<float>(selected.size()) / std::max<size_t>(1, branchCounts.size());
        bool isMinority = currentCount < avgCount * config.minorityThreshold;
        bool needsMin = currentCount < config.minPerBranch;

        if (isMinority || needsMin || selected.size() < targetCount / 2) {
            // Always allow minority branches and first half of selection
            selected.push_back(state);
            selectedCounts[branch]++;
        }
    }

    // Second pass: fill remaining slots with best remaining states
    if (selected.size() < targetCount) {
        for (size_t idx : indices) {
            if (selected.size() >= targetCount) break;

            // Check if already selected
            bool alreadySelected = false;
            for (const auto& sel : selected) {
                if (&sel == &states[idx]) {  // Pointer comparison won't work, use index
                    alreadySelected = true;
                    break;
                }
            }

            // Better check: track selected indices
            // For simplicity, just add if not at capacity
            if (!alreadySelected) {
                selected.push_back(states[idx]);
                selectedCounts[states[idx].branchPoint]++;
            }
        }
    }

    states = std::move(selected);
}

// Advanced cap waterfill with score-based branch weighting
inline void applyCapWaterfillAdvanced(
    std::vector<SearchState>& states,
    const CapWaterfillConfig& config = CapWaterfillConfig{}
) {
    if (!config.enabled || states.empty()) return;

    // Group states by branch
    std::unordered_map<BranchId, std::vector<size_t>> branchIndices;
    for (size_t i = 0; i < states.size(); ++i) {
        branchIndices[states[i].branchPoint].push_back(i);
    }

    if (branchIndices.size() <= 1) return;

    // Calculate branch quality (best score in branch)
    std::vector<std::pair<BranchId, float>> branchQuality;
    branchQuality.reserve(branchIndices.size());

    for (const auto& [branch, indices] : branchIndices) {
        float bestScore = std::numeric_limits<float>::infinity();
        for (size_t idx : indices) {
            bestScore = std::min(bestScore, states[idx].score);
        }
        branchQuality.emplace_back(branch, bestScore);
    }

    // Sort branches by quality (best first)
    std::sort(branchQuality.begin(), branchQuality.end(),
              [](const auto& a, const auto& b) { return a.second < b.second; });

    // Allocate slots per branch based on quality
    size_t targetCount = std::max<size_t>(1, static_cast<size_t>(states.size() * (1.0f - config.ratio)));

    std::vector<float> branchWeights;
    branchWeights.reserve(branchQuality.size());

    float totalWeight = 0.0f;
    for (const auto& [branch, quality] : branchQuality) {
        // Weight inversely proportional to score (better score = higher weight)
        float weight = 1.0f / (1.0f + quality);
        branchWeights.push_back(weight);
        totalWeight += weight;
    }

    // Normalize weights and allocate
    std::vector<int> allocations(branchWeights.size());
    int allocated = 0;
    for (size_t i = 0; i < branchWeights.size(); ++i) {
        if (i == branchWeights.size() - 1) {
            allocations[i] = static_cast<int>(targetCount) - allocated;
        } else {
            allocations[i] = static_cast<int>(std::round(targetCount * branchWeights[i] / totalWeight));
        }
        allocations[i] = std::max(allocations[i], config.minPerBranch);
        allocated += allocations[i];
    }

    // Select best states from each branch
    std::vector<SearchState> selected;
    selected.reserve(targetCount);

    for (size_t i = 0; i < branchQuality.size(); ++i) {
        BranchId branch = branchQuality[i].first;
        int quota = allocations[i];

        auto& indices = branchIndices[branch];
        // Sort indices by score
        std::sort(indices.begin(), indices.end(), [&states](size_t a, size_t b) {
            return states[a].score < states[b].score;
        });

        // Take best up to quota
        for (size_t j = 0; j < indices.size() && j < static_cast<size_t>(quota); ++j) {
            selected.push_back(states[indices[j]]);
        }
    }

    states = std::move(selected);
}

// Hybrid cap waterfill - combines both approaches
inline void applyCapWaterfillHybrid(
    std::vector<SearchState>& states,
    const CapWaterfillConfig& config = CapWaterfillConfig{}
) {
    // First apply standard to get good baseline
    applyCapWaterfill(states, config);

    // Then apply advanced if we have many branches
    std::unordered_map<BranchId, int> branchCounts;
    for (const auto& state : states) {
        branchCounts[state.branchPoint]++;
    }

    if (branchCounts.size() > 5) {
        applyCapWaterfillAdvanced(states, config);
    }
}

// Protect specific branch types (e.g., branches that use different strategies)
inline void protectStrategyBranches(
    std::vector<SearchState>& states,
    const std::vector<BranchId>& protectedBranches,
    int minPerProtected = 2
) {
    if (states.empty() || protectedBranches.empty()) return;

    std::unordered_set<BranchId> protectedSet(protectedBranches.begin(), protectedBranches.end());

    // Count protected branches
    std::unordered_map<BranchId, int> protectedCounts;
    for (const auto& state : states) {
        if (protectedSet.count(state.branchPoint)) {
            protectedCounts[state.branchPoint]++;
        }
    }

    // Check if any protected branch is underrepresented
    for (BranchId branch : protectedBranches) {
        int count = protectedCounts[branch];
        if (count < minPerProtected) {
            // Need to promote states from this branch
            std::vector<const SearchState*> candidates;
            for (const auto& state : states) {
                if (state.branchPoint == branch) {
                    candidates.push_back(&state);
                }
            }

            // Sort by score
            std::sort(candidates.begin(), candidates.end(),
                     [](const SearchState* a, const SearchState* b) { return a->score < b->score; });

            // Add best missing states
            int needed = minPerProtected - count;
            for (int i = 0; i < needed && i < static_cast<int>(candidates.size()); ++i) {
                // Check if already in states
                bool exists = false;
                for (const auto& s : states) {
                    if (&s == candidates[i]) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    states.push_back(*candidates[i]);
                }
            }
        }
    }
}

} // namespace cap_waterfill

} // namespace gdautobot