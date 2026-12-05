#pragma once

#include "physics_simulator/game_modes.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/time_warp.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "metrics.hpp"
#include <vector>
#include <unordered_map>

namespace gdautobot {

namespace risk_assessor {

// using namespace ::gdautobot::metrics;  // Removed to avoid namespace confusion

// Risk assessment for difficulty calculation
// Evaluates probability of death at each point in the route

struct RiskPoint {
    int tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    float deathProbability = 0.0f;  // 0-1
    float hazardProximity = 0.0f;   // Distance to nearest hazard
    int hazardCount = 0;            // Number of nearby hazards
    bool isChokePoint = false;      // Narrow passage
    bool isFastSection = false;     // High speed
    bool isBlindJump = false;       // Can't see landing
};

// Assess risk along a route
inline std::vector<RiskPoint> assessRisk(
    const SearchResult& result,
    const LevelData& levelData,
    PhysicsSimulator* physicsSim
) {
    std::vector<RiskPoint> risks;

    if (result.bestInputs.empty()) return risks;

    PlayerState state;
    state.reset();

    for (int tick = 0; tick < static_cast<int>(result.bestInputs.size()); ++tick) {
        const auto& input = result.bestInputs[tick];

        RiskPoint risk;
        risk.tick = tick;
        risk.x = state.x;
        risk.y = state.y;

        // Check hazard proximity
        float minDist = std::numeric_limits<float>::infinity();
        int hazardCount = 0;

        auto hazards = levelData.queryObjectsAt(state.x, 100.0f);
        for (const auto* hazard : hazards) {
            if (hazard->type == ObjectType::Hazard || hazard->slopeHazard) {
                hazardCount++;
                float dx = hazard->position.x - state.x;
                float dy = hazard->position.y - state.y;
                float dist = std::sqrt(dx*dx + dy*dy);
                minDist = std::min(minDist, dist);
            }
        }

        risk.hazardProximity = minDist;
        risk.hazardCount = hazardCount;

        // Calculate death probability based on proximity
        float prob = 0.0f;
        if (minDist < 5.0f) {
            prob = 1.0f - minDist / 5.0f;
        } else if (minDist < 20.0f) {
            prob = 0.3f * (1.0f - (minDist - 5.0f) / 15.0f);
        }

        // Speed increases risk
        float speed = std::sqrt(state.xVel * state.xVel + state.yVel * state.yVel);
        if (speed > 15.0f) {
            prob += 0.2f * (speed - 15.0f) / 10.0f;
            risk.isFastSection = true;
        }

        // Check for choke points (narrow gaps)
        auto solids = levelData.queryObjectsAt(state.x, 50.0f);
        float verticalClearance = std::numeric_limits<float>::infinity();
        float horizontalClearance = std::numeric_limits<float>::infinity();

        for (const auto* solid : solids) {
            if (solid->type == ObjectType::Solid) {
                float dy = std::abs(solid->position.y - state.y);
                float dx = std::abs(solid->position.x - state.x);
                float playerRadius = state.getEffectiveSize() * 7.5f;

                verticalClearance = std::min(verticalClearance, dy - playerRadius);
                horizontalClearance = std::min(horizontalClearance, dx - playerRadius);
            }
        }

        if (verticalClearance < 20.0f || horizontalClearance < 20.0f) {
            risk.isChokePoint = true;
            prob += 0.15f;
        }

        // Check for blind jumps (falling without seeing landing)
        if (state.yVel < -10.0f && !state.onGround) {
            // Look ahead for ground
            bool hasLanding = false;
            for (const auto* solid : solids) {
                if (solid->type == ObjectType::Solid && solid->position.y < state.y) {
                    float dx = solid->position.x - state.x;
                    if (std::abs(dx) < 50.0f) {
                        hasLanding = true;
                        break;
                    }
                }
            }
            if (!hasLanding) {
                risk.isBlindJump = true;
                prob += 0.25f;
            }
        }

        // Orb/pad timing risk
        auto orbs = levelData.queryOrbsAt(state.x, state.y, 30.0f);
        if (!orbs.empty()) {
            // Tight click window = higher risk
            auto window = time_warp::frame_timing::calculateClickWindow(state, orbs[0]);
            int totalWindow = window.first + window.second + 1;
            if (totalWindow <= 2) prob += 0.2f;
            else if (totalWindow <= 4) prob += 0.1f;
        }

        risk.deathProbability = std::clamp(prob, 0.0f, 1.0f);
        risks.push_back(risk);

        // Step simulation
        physicsSim->step(state, input, state.holding, physicsSim->getPhysicsDt());
    }

    return risks;
}

// Risk statistics
struct RiskStats {
    float avgRisk = 0.0f;
    float maxRisk = 0.0f;
    float riskVariance = 0.0f;
    int highRiskPoints = 0;      // > 0.5
    int criticalPoints = 0;      // > 0.8
    float chokePointRatio = 0.0f;
    float fastSectionRatio = 0.0f;
    float blindJumpRatio = 0.0f;
};

inline RiskStats getRiskStats(const std::vector<RiskPoint>& risks) {
    using namespace metrics;
    RiskStats stats;

    if (risks.empty()) return stats;

    std::vector<float> probs;
    probs.reserve(risks.size());

    for (const auto& r : risks) {
        probs.push_back(r.deathProbability);
        if (r.deathProbability > 0.5f) stats.highRiskPoints++;
        if (r.deathProbability > 0.8f) stats.criticalPoints++;
        if (r.isChokePoint) stats.chokePointRatio++;
        if (r.isFastSection) stats.fastSectionRatio++;
        if (r.isBlindJump) stats.blindJumpRatio++;
    }

    stats.avgRisk = mean(probs);
    stats.maxRisk = maxVal(probs);
    stats.riskVariance = variance(probs, stats.avgRisk);

    float n = static_cast<float>(risks.size());
    stats.chokePointRatio /= n;
    stats.fastSectionRatio /= n;
    stats.blindJumpRatio /= n;

    return stats;
}

// Calculate overall death probability for a route
inline float calculateRouteDeathProbability(const std::vector<RiskPoint>& risks) {
    if (risks.empty()) return 0.0f;

    // Probability of surviving all points = product of (1 - p_i)
    // Probability of dying = 1 - survival probability
    float survival = 1.0f;
    for (const auto& r : risks) {
        survival *= (1.0f - r.deathProbability);
        if (survival < 0.001f) break;  // Essentially certain death
    }

    return 1.0f - survival;
}

// Find riskiest sections
inline std::vector<std::pair<int, int>> findRiskySections(
    const std::vector<RiskPoint>& risks,
    float threshold = 0.4f,
    int minLength = 3
) {
    std::vector<std::pair<int, int>> sections;

    int start = -1;
    for (size_t i = 0; i < risks.size(); ++i) {
        if (risks[i].deathProbability >= threshold) {
            if (start == -1) start = static_cast<int>(i);
        } else if (start != -1) {
            if (static_cast<int>(i) - start >= minLength) {
                sections.emplace_back(start, static_cast<int>(i));
            }
            start = -1;
        }
    }

    if (start != -1 && static_cast<int>(risks.size()) - start >= minLength) {
        sections.emplace_back(start, static_cast<int>(risks.size()));
    }

    return sections;
}

// Risk by game mode
inline float modeRiskMultiplier(int8_t mode) {
    switch (mode) {
        case 0: return 1.0f;   // Cube
        case 1: return 1.2f;   // Ship (ceiling/floor hazards)
        case 2: return 1.1f;   // Ball
        case 3: return 1.1f;   // Bird
        case 4: return 1.3f;   // Wave (very risky)
        case 5: return 1.0f;   // Robot
        case 6: return 1.1f;   // Spider
        case 7: return 1.2f;   // Swing
        case 8: return 1.0f;   // Platformer
        default: return 1.0f;
    }
}

// Monte Carlo risk estimation (sample multiple simulations)
inline float monteCarloRisk(
    const PlayerState& startState,
    const std::vector<TickInput>& inputs,
    const LevelData& /*levelData*/,
    PhysicsSimulator* physicsSim,
    int samples = 100
) {
    int deaths = 0;

    for (int i = 0; i < samples; ++i) {
        PlayerState state = startState;
        // Add small random noise to initial conditions
        state.x += (rand() / (float)RAND_MAX - 0.5f) * 0.1f;
        state.y += (rand() / (float)RAND_MAX - 0.5f) * 0.1f;
        state.xVel += (rand() / (float)RAND_MAX - 0.5f) * 0.05f;
        state.yVel += (rand() / (float)RAND_MAX - 0.5f) * 0.05f;

        bool died = false;
        for (const auto& input : inputs) {
            ::gdautobot::SimResult result = physicsSim->step(state, input, state.holding, physicsSim->getPhysicsDt());
            if (state.dead || result.died) {
                died = true;
                break;
            }
        }

        if (died) deaths++;
    }

    return static_cast<float>(deaths) / samples;
}

} // namespace risk_assessor

} // namespace gdautobot