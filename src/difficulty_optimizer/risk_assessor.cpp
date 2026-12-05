// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <cmath>

#include "risk_assessor.hpp"
#include "metrics.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/collision.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// RiskAssessor implementation
RiskAssessor::RiskAssessor() = default;

RiskAssessor::~RiskAssessor() = default;

void RiskAssessor::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
}

RiskMetrics RiskAssessor::assessRisk(const SearchResult& result,
                                     const DifficultyWeights& weights) const {
    RiskMetrics metrics;

    if (!result.hasSolution()) {
        metrics.deathProbability = 1.0f;
        return metrics;
    }

    const auto& inputs = result.getInputSchedule();
    const auto& levelData = *m_levelData;
    const auto* physicsSim = m_physicsSim;

    metrics.deathProbability = 0.0f;
    float totalDeathRisk = 0.0f;
    float maxDeathRisk = 0.0f;
    int nearMissCount = 0;
    int recoveryOpportunities = 0;

    PlayerState state = levelData.getStartPosition();
    state.reset();

    for (size_t tick = 0; tick < inputs.size(); ++tick) {
        const auto& input = inputs[tick];

        // Calculate death risk at this position
        float deathRisk = calculateDeathRisk(state, levelData);
        totalDeathRisk += deathRisk;
        maxDeathRisk = std::max(maxDeathRisk, deathRisk);

        if (deathRisk > 0.7f) {
            nearMissCount++;
        }

        // Check for recovery opportunities (pads, orbs, platforms)
        if (hasRecoveryOpportunity(state, levelData)) {
            recoveryOpportunities++;
        }

        // Step simulation
        auto simResult = physicsSim->step(state, input, input.held, physicsSim->getPhysicsDt());
        if (simResult.died) {
            metrics.deathProbability = 1.0f;
            break;
        }
    }

    if (!inputs.empty()) {
        metrics.avgDeathRisk = totalDeathRisk / inputs.size();
        metrics.maxDeathRisk = maxDeathRisk;
        metrics.nearMissCount = nearMissCount;
        metrics.recoveryOpportunities = recoveryOpportunities;
    }

    // Estimate death probability based on risk profile
    metrics.deathProbability = estimateDeathProbability(metrics);

    return metrics;
}

float RiskAssessor::calculateDeathRisk(const PlayerState& state,
                                       const LevelData& levelData) const {
    float risk = 0.0f;

    // Check collision with hazardous objects
    for (const auto& obj : levelData.objects) {
        if (!isHazardous(obj.type)) continue;

        // Check if player is in danger zone
        cocos2d::CCRect hitbox = obj.getHitbox();
        cocos2d::CCPoint playerPos(state.x, state.y);

        if (hitbox.containsPoint(playerPos)) {
            // Direct collision - very high risk
            risk = std::max(risk, 0.9f);
        } else {
            // Near miss - calculate distance-based risk
            float dx = std::abs(playerPos.x - hitbox.getMidX());
            float dy = std::abs(playerPos.y - hitbox.getMidY());
            float dist = std::sqrt(dx * dx + dy * dy);

            if (dist < 50.0f) {
                risk = std::max(risk, 0.5f * (1.0f - dist / 50.0f));
            }
        }
    }

    // Check click window risk
    if (m_physicsSim) {
        float clickWindow = time_warp::frame_timing::calculateClickWindow(
            state, m_physicsSim->getPhysicsDt());

        if (clickWindow < 0.001f) {
            risk = std::max(risk, 0.8f);  // Nearly impossible click
        } else if (clickWindow < 0.005f) {
            risk = std::max(risk, 0.5f);  // Very tight click
        }
    }

    return std::min(risk, 1.0f);
}

bool RiskAssessor::isHazardous(ObjectType type) const {
    switch (type) {
        case ObjectType::Spikes:
        case ObjectType::Saw:
        case ObjectType::DeathTrigger:
            return true;
        default:
            return false;
    }
}

bool RiskAssessor::hasRecoveryOpportunity(const PlayerState& state,
                                          const LevelData& levelData) const {
    for (const auto& obj : levelData.objects) {
        float dx = std::abs(obj.position.x - state.x);
        float dy = std::abs(obj.position.y - state.y);

        if (dx < 150.0f && dy < 150.0f) {
            switch (obj.type) {
                case ObjectType::Pad:
                case ObjectType::Orb:
                case ObjectType::Platform:
                    return true;
                default:
                    break;
            }
        }
    }
    return false;
}

float RiskAssessor::estimateDeathProbability(const RiskMetrics& metrics) const {
    // Combine various risk factors into a death probability estimate
    float prob = 0.0f;

    prob += metrics.avgDeathRisk * 0.4f;
    prob += metrics.maxDeathRisk * 0.3f;
    prob += std::min(metrics.nearMissCount * 0.05f, 0.2f);
    prob -= std::min(metrics.recoveryOpportunities * 0.02f, 0.1f);

    return std::clamp(prob, 0.0f, 1.0f);
}

ConsistencyMetrics RiskAssessor::assessConsistency(const std::vector<SearchResult>& results,
                                                   const DifficultyWeights& weights) const {
    ConsistencyMetrics metrics;

    if (results.empty()) {
        return metrics;
    }

    std::vector<float> scores;
    scores.reserve(results.size());

    for (const auto& result : results) {
        if (result.hasSolution()) {
            RiskMetrics risk = assessRisk(result, weights);
            float score = 1.0f - risk.deathProbability;
            scores.push_back(score);
        }
    }

    metrics.sampleCount = static_cast<int>(scores.size());

    if (metrics.sampleCount == 0) {
        metrics.successRate = 0.0f;
        return metrics;
    }

    // Calculate statistics
    float sum = 0.0f;
    float minScore = std::numeric_limits<float>::infinity();
    float maxScore = 0.0f;

    for (float s : scores) {
        sum += s;
        minScore = std::min(minScore, s);
        maxScore = std::max(maxScore, s);
    }

    float mean = sum / metrics.sampleCount;
    metrics.successRate = mean;
    metrics.minScore = minScore;
    metrics.maxScore = maxScore;

    // Variance
    float variance = 0.0f;
    for (float s : scores) {
        float diff = s - mean;
        variance += diff * diff;
    }
    variance /= metrics.sampleCount;
    metrics.variance = variance;
    metrics.stdDev = std::sqrt(variance);

    return metrics;
}

} // namespace gdautobot