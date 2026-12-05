#pragma once

// Required before <Geode/Geode.hpp> which may include <numeric>
#include <functional>
#include <type_traits>

#include <vector>
#include <algorithm>

#include "physics_simulator/game_modes.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "pathfinder/pathfinder.hpp"
#include "metrics.hpp"
#include "physics_simulator/time_warp.hpp"

namespace gdautobot {

namespace click_analyzer {

using namespace gdautobot::metrics;

// Click analysis for difficulty calculation

struct ClickInfo {
    int tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    OrbType orbType = OrbType::Unknown;
    PadType padType = PadType::Unknown;
    bool isOrb = false;
    bool isPad = false;
    int earlyWindow = 0;   // Ticks before contact
    int lateWindow = 0;    // Ticks after contact
    int totalWindow = 0;   // Total window size
    float difficulty = 0.0f;  // 0-1
};

// Analyze clicks in a route
inline std::vector<ClickInfo> analyzeClicks(
    const SearchResult& result,
    const LevelData& levelData,
    PhysicsSimulator* physicsSim
) {
    std::vector<ClickInfo> clicks;

    if (result.bestInputs.empty()) return clicks;

    // Simulate and track orb/pad contacts
    PlayerState state;
    state.reset();

    bool wasHolding = false;
    for (int tick = 0; tick < static_cast<int>(result.bestInputs.size()); ++tick) {
        const auto& input = result.bestInputs[tick];
        bool holding = input.held;
        bool pressed = (input.presses & 1) != 0;

        // Detect click (press without hold)
        if (pressed && !wasHolding) {
            // Find nearby orb/pad
            auto orbs = levelData.queryOrbsAt(state.x, state.y, 30.0f);
            auto pads = levelData.queryPadsAt(state.x, state.y, 30.0f);

            ClickInfo click;
            click.tick = tick;
            click.x = state.x;
            click.y = state.y;

            if (!orbs.empty()) {
                click.isOrb = true;
                click.orbType = orbs[0]->orbType;
                // Calculate click window for this orb type
                auto window = time_warp::frame_timing::calculateClickWindow(state, orbs[0]);
                click.earlyWindow = window.first;
                click.lateWindow = window.second;
                click.totalWindow = click.earlyWindow + click.lateWindow + 1;
            } else if (!pads.empty()) {
                click.isPad = true;
                click.padType = pads[0]->padType;
                // Pads have instant activation
                click.earlyWindow = 1;
                click.lateWindow = 0;
                click.totalWindow = 1;
            }

            // Calculate click difficulty based on window
            click.difficulty = 1.0f - std::clamp(click.totalWindow / 10.0f, 0.0f, 1.0f);

            clicks.push_back(click);
        }

        // Step simulation
        ::gdautobot::SimResult simResult = physicsSim->step(state, input, holding, physicsSim->getPhysicsDt());
        wasHolding = holding;

        // Check for death during analysis
        if (simResult.died) {
            state.dead = true;
        }
    }

    return clicks;
}

// Calculate timing windows for each click
inline std::vector<float> calculateClickWindows(const std::vector<ClickInfo>& clicks) {
    std::vector<float> windows;
    windows.reserve(clicks.size());

    for (const auto& click : clicks) {
        windows.push_back(static_cast<float>(click.totalWindow));
    }

    return windows;
}

// Get click statistics
struct ClickStats {
    int totalClicks = 0;
    float avgWindow = 0.0f;
    float minWindow = 0.0f;
    float maxWindow = 0.0f;
    float windowVariance = 0.0f;
    int orbClicks = 0;
    int padClicks = 0;
    float avgDifficulty = 0.0f;
};

inline ClickStats getClickStats(const std::vector<ClickInfo>& clicks) {
    using namespace metrics;
    ClickStats stats;
    stats.totalClicks = static_cast<int>(clicks.size());

    if (clicks.empty()) return stats;

    std::vector<float> windows;
    windows.reserve(clicks.size());

    for (const auto& click : clicks) {
        windows.push_back(static_cast<float>(click.totalWindow));
        if (click.isOrb) stats.orbClicks++;
        if (click.isPad) stats.padClicks++;
    }

    stats.avgWindow = mean(windows);
    stats.minWindow = minVal(windows);
    stats.maxWindow = maxVal(windows);
    stats.windowVariance = variance(windows, stats.avgWindow);

    float diffSum = 0.0f;
    for (const auto& click : clicks) {
        diffSum += click.difficulty;
    }
    stats.avgDifficulty = diffSum / clicks.size();

    return stats;
}

// Predict click positions for a planned route
inline std::vector<ClickInfo> predictClicks(
    const PlayerState& startState,
    const std::vector<TickInput>& inputs,
    const LevelData& levelData,
    PhysicsSimulator* physicsSim
) {
    std::vector<ClickInfo> clicks;

    PlayerState state = startState;
    bool wasHolding = false;

    for (int tick = 0; tick < static_cast<int>(inputs.size()); ++tick) {
        const auto& input = inputs[tick];
        bool holding = input.held;
        bool pressed = (input.presses & 1) != 0;

        if (pressed && !wasHolding) {
            auto orbs = levelData.queryOrbsAt(state.x, state.y, 30.0f);
            auto pads = levelData.queryPadsAt(state.x, state.y, 30.0f);

            ClickInfo click;
            click.tick = tick;
            click.x = state.x;
            click.y = state.y;

            if (!orbs.empty()) {
                click.isOrb = true;
                click.orbType = orbs[0]->orbType;
                auto window = time_warp::frame_timing::calculateClickWindow(state, orbs[0]);
                click.earlyWindow = window.first;
                click.lateWindow = window.second;
                click.totalWindow = click.earlyWindow + click.lateWindow + 1;
            } else if (!pads.empty()) {
                click.isPad = true;
                click.padType = pads[0]->padType;
                click.earlyWindow = 1;
                click.lateWindow = 0;
                click.totalWindow = 1;
            }

            click.difficulty = 1.0f - std::clamp(click.totalWindow / 10.0f, 0.0f, 1.0f);
            clicks.push_back(click);
        }

        ::gdautobot::SimResult simResult = physicsSim->step(state, input, holding, physicsSim->getPhysicsDt());
        wasHolding = holding;

        if (simResult.died) {
            state.dead = true;
        }
    }

    return clicks;
}

} // namespace click_analyzer

} // namespace gdautobot