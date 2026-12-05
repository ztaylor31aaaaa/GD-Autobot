// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <cmath>

#include "click_analyzer.hpp"
#include "metrics.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/orb_pad_physics.hpp"
#include "physics_simulator/time_warp.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// ClickAnalyzer implementation
ClickAnalyzer::ClickAnalyzer() = default;

ClickAnalyzer::~ClickAnalyzer() = default;

void ClickAnalyzer::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
}

ClickMetrics ClickAnalyzer::analyzeClicks(const SearchResult& result,
                                          const DifficultyWeights& weights) const {
    ClickMetrics metrics;

    if (!result.hasSolution()) {
        return metrics;
    }

    const auto& inputs = result.getInputSchedule();
    const auto& levelData = *m_levelData;
    const auto* physicsSim = m_physicsSim;

    metrics.count = 0;
    float totalWindow = 0.0f;
    float minWindow = std::numeric_limits<float>::infinity();
    float maxWindow = 0.0f;
    float precisionSum = 0.0f;
    float riskSum = 0.0f;

    // Re-simulate to get click positions and timing
    PlayerState state = levelData.getStartPosition();
    state.reset();

    for (size_t tick = 0; tick < inputs.size(); ++tick) {
        const auto& input = inputs[tick];

        if ((input.presses & 1) != 0) {
            // This is a click - find nearby orb/pad to calculate window
            float clickWindow = 0.016f;  // Default ~1 frame

            auto orbs = levelData.queryOrbsAt(state.x, state.y, 30.0f);
            auto pads = levelData.queryPadsAt(state.x, state.y, 30.0f);

            if (!orbs.empty()) {
                auto window = gdautobot::time_warp::frame_timing::calculateClickWindow(state, orbs[0]);
                clickWindow = (window.first + window.second + 1) * physicsSim->getPhysicsDt();
            } else if (!pads.empty()) {
                auto window = gdautobot::time_warp::frame_timing::calculateClickWindow(state, pads[0]);
                clickWindow = (window.first + window.second + 1) * physicsSim->getPhysicsDt();
            }

            totalWindow += clickWindow;
            minWindow = std::min(minWindow, clickWindow);
            maxWindow = std::max(maxWindow, clickWindow);

            // Calculate precision requirement
            float precision = 1.0f / (clickWindow + 0.001f);
            precisionSum += precision;

            // Assess risk at this click position
            float risk = assessClickRisk(state, levelData);
            riskSum += risk;

            metrics.count++;
        }

        // Step simulation
        auto simResult = physicsSim->step(state, input, input.held, physicsSim->getPhysicsDt());
        if (simResult.died) break;
    }

    if (metrics.count > 0) {
        metrics.avgTimingWindow = totalWindow / metrics.count;
        metrics.minTimingWindow = minWindow;
        metrics.maxTimingWindow = maxWindow;
        metrics.precisionSum = precisionSum;
        metrics.riskSum = riskSum;
    }

    return metrics;
}

float ClickAnalyzer::assessClickRisk(const PlayerState& state,
                                     const LevelData& levelData) const {
    // Risk assessment based on nearby hazards
    float risk = 0.0f;

    // Check for spikes, saws, etc. near click position
    for (const auto& obj : levelData.objects) {
        float dx = std::abs(obj.position.x - state.x);
        float dy = std::abs(obj.position.y - state.y);

        if (dx < 100.0f && dy < 100.0f) {
            // Close to an object - assess risk based on type
            switch (obj.type) {
                case ObjectType::Spikes:
                case ObjectType::Saw:
                    risk += 0.5f;
                    break;
                case ObjectType::Portal:
                    risk += 0.1f;
                    break;
                case ObjectType::Orb:
                case ObjectType::Pad:
                    risk += 0.05f;
                    break;
                default:
                    break;
            }
        }
    }

    return std::min(risk, 1.0f);
}

TimingWindowMetrics ClickAnalyzer::analyzeTimingWindows(const SearchResult& result,
                                                         const DifficultyWeights& weights) const {
    TimingWindowMetrics metrics;

    if (!result.hasSolution()) {
        return metrics;
    }

    const auto& inputs = result.getInputSchedule();
    const auto& levelData = *m_levelData;
    const auto* physicsSim = m_physicsSim;

    metrics.totalWindows = 0;
    metrics.tightWindows = 0;
    metrics.veryTightWindows = 0;
    metrics.impossibleWindows = 0;
    float totalWindowSize = 0.0f;
    float minWindowSize = std::numeric_limits<float>::infinity();

    PlayerState state = levelData.getStartPosition();
    state.reset();

    for (size_t tick = 0; tick < inputs.size(); ++tick) {
        const auto& input = inputs[tick];

        if ((input.presses & 1) != 0) {
            metrics.totalWindows++;

            float clickWindow = 0.016f;  // Default ~1 frame

            auto orbs = levelData.queryOrbsAt(state.x, state.y, 30.0f);
            auto pads = levelData.queryPadsAt(state.x, state.y, 30.0f);

            if (!orbs.empty()) {
                auto window = gdautobot::time_warp::frame_timing::calculateClickWindow(state, orbs[0]);
                clickWindow = (window.first + window.second + 1) * physicsSim->getPhysicsDt();
            } else if (!pads.empty()) {
                auto window = gdautobot::time_warp::frame_timing::calculateClickWindow(state, pads[0]);
                clickWindow = (window.first + window.second + 1) * physicsSim->getPhysicsDt();
            }

            totalWindowSize += clickWindow;
            minWindowSize = std::min(minWindowSize, clickWindow);

            // Categorize window tightness (in seconds)
            if (clickWindow < 0.001f) {  // < 1ms
                metrics.impossibleWindows++;
            } else if (clickWindow < 0.005f) {  // < 5ms
                metrics.veryTightWindows++;
            } else if (clickWindow < 0.016f) {  // < 1 frame at 60fps
                metrics.tightWindows++;
            }
        }

        auto simResult = physicsSim->step(state, input, input.held, physicsSim->getPhysicsDt());
        if (simResult.died) break;
    }

    if (metrics.totalWindows > 0) {
        metrics.avgWindowSize = totalWindowSize / metrics.totalWindows;
        metrics.minWindowSize = minWindowSize;
    }

    return metrics;
}

} // namespace gdautobot