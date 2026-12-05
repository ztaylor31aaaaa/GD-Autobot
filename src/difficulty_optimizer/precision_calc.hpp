#pragma once

#include "difficulty_optimizer.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include <vector>
#include <cmath>

namespace gdautobot {

namespace precision_calc {

// Precision calculation for difficulty analysis
// Measures how precise player positioning needs to be

struct PrecisionPoint {
    int tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    float requiredPrecision = 0.0f;  // 0-1, how precise positioning must be
    float clearance = 0.0f;          // Distance to nearest hazard
    bool isCritical = false;         // True if failure = death
};

// Calculate precision requirements along a route
inline std::vector<PrecisionPoint> calculatePrecision(
    const SearchResult& result,
    const LevelData& levelData,
    PhysicsSimulator* physicsSim
) {
    std::vector<PrecisionPoint> points;

    if (result.bestInputs.empty()) return points;

    PlayerState state;
    state.reset();

    for (int tick = 0; tick < static_cast<int>(result.bestInputs.size()); ++tick) {
        const auto& input = result.bestInputs[tick];

        // Check nearby hazards
        float clearance = std::numeric_limits<float>::infinity();
        bool nearHazard = false;

        // Query nearby hazards
        auto hazards = levelData.queryObjectsAt(state.x, 50.0f);
        for (const auto* hazard : hazards) {
            if (hazard->type == ObjectType::Hazard || hazard->slopeHazard) {
                float dx = hazard->position.x - state.x;
                float dy = hazard->position.y - state.y;
                float dist = std::sqrt(dx*dx + dy*dy);
                float playerRadius = state.getEffectiveSize() * 7.5f;
                float hazardRadius = std::max(hazard->size.width, hazard->size.height) / 2.0f;
                float gap = dist - playerRadius - hazardRadius;

                if (gap < clearance) {
                    clearance = gap;
                }

                if (gap < 10.0f) nearHazard = true;
            }
        }

        // Also check solids for ceiling/floor clearance
        auto solids = levelData.queryObjectsAt(state.x, 50.0f);
        for (const auto* solid : solids) {
            if (solid->type == ObjectType::Solid) {
                float dx = solid->position.x - state.x;
                float dy = solid->position.y - state.y;
                float dist = std::sqrt(dx*dx + dy*dy);
                float playerRadius = state.getEffectiveSize() * 7.5f;
                float solidRadius = std::max(solid->size.width, solid->size.height) / 2.0f;
                float gap = dist - playerRadius - solidRadius;

                if (gap < clearance) {
                    clearance = gap;
                }
            }
        }

        // Calculate required precision
        // Tight spaces require more precision
        float precision = 0.0f;
        if (clearance < 5.0f) {
            precision = 1.0f - clearance / 5.0f;  // 0-1
        }

        // Orbs/pads require precision to hit
        auto orbs = levelData.queryOrbsAt(state.x, state.y, 25.0f);
        auto pads = levelData.queryPadsAt(state.x, state.y, 25.0f);

        bool atOrbPad = !orbs.empty() || !pads.empty();
        if (atOrbPad) {
            // Need to be in activation range
            precision = std::max(precision, 0.5f);
        }

        PrecisionPoint point;
        point.tick = tick;
        point.x = state.x;
        point.y = state.y;
        point.requiredPrecision = std::clamp(precision, 0.0f, 1.0f);
        point.clearance = clearance;
        point.isCritical = nearHazard && clearance < 2.0f;

        points.push_back(point);

        // Step simulation
        ::gdautobot::SimResult simResult = physicsSim->step(state, input, state.holding, physicsSim->getPhysicsDt());
        if (simResult.died) {
            state.dead = true;
        }
    }

    return points;
}

// Get precision statistics
struct PrecisionStats {
    float avgPrecision = 0.0f;
    float maxPrecision = 0.0f;
    float avgClearance = 0.0f;
    float minClearance = 0.0f;
    int criticalPoints = 0;
    float precisionVariance = 0.0f;
};

inline PrecisionStats getPrecisionStats(const std::vector<PrecisionPoint>& points) {
    using namespace metrics;
    PrecisionStats stats;

    if (points.empty()) return stats;

    std::vector<float> precisions;
    std::vector<float> clearances;
    precisions.reserve(points.size());
    clearances.reserve(points.size());

    for (const auto& p : points) {
        precisions.push_back(p.requiredPrecision);
        clearances.push_back(p.clearance == std::numeric_limits<float>::infinity() ? 100.0f : p.clearance);
        if (p.isCritical) stats.criticalPoints++;
    }

    stats.avgPrecision = mean(precisions);
    stats.maxPrecision = maxVal(precisions);
    stats.precisionVariance = variance(precisions, stats.avgPrecision);
    stats.avgClearance = mean(clearances);
    stats.minClearance = minVal(clearances);

    return stats;
}

// Calculate precision score for a segment
inline float segmentPrecisionScore(const std::vector<PrecisionPoint>& points, int startTick, int endTick) {
    if (startTick >= endTick || startTick >= static_cast<int>(points.size())) return 0.0f;
    endTick = std::min(endTick, static_cast<int>(points.size()));

    float sum = 0.0f;
    int count = 0;
    for (int i = startTick; i < endTick; ++i) {
        sum += points[i].requiredPrecision;
        count++;
    }

    return count > 0 ? sum / count : 0.0f;
}

// Find high-precision sections
inline std::vector<std::pair<int, int>> findHighPrecisionSections(
    const std::vector<PrecisionPoint>& points,
    float threshold = 0.7f,
    int minLength = 5
) {
    std::vector<std::pair<int, int>> sections;

    int start = -1;
    for (size_t i = 0; i < points.size(); ++i) {
        if (points[i].requiredPrecision >= threshold) {
            if (start == -1) start = static_cast<int>(i);
        } else if (start != -1) {
            if (static_cast<int>(i) - start >= minLength) {
                sections.emplace_back(start, static_cast<int>(i));
            }
            start = -1;
        }
    }

    if (start != -1 && static_cast<int>(points.size()) - start >= minLength) {
        sections.emplace_back(start, static_cast<int>(points.size()));
    }

    return sections;
}

// Precision difficulty for specific game modes
inline float modePrecisionMultiplier(int8_t mode) {
    switch (mode) {
        case 0: return 1.0f;   // Cube
        case 1: return 0.8f;   // Ship (more forgiving)
        case 2: return 1.1f;   // Ball (gravity flips need precision)
        case 3: return 0.9f;   // Bird
        case 4: return 1.3f;   // Wave (very precise)
        case 5: return 1.0f;   // Robot
        case 6: return 1.2f;   // Spider (teleport precision)
        case 7: return 1.1f;   // Swing
        case 8: return 1.0f;   // Platformer
        default: return 1.0f;
    }
}

} // namespace precision_calc

} // namespace gdautobot