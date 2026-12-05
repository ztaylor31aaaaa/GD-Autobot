// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <cmath>
#include <numeric>

#include "route_scorer.hpp"
#include "metrics.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// RouteScorer implementation
RouteScorer::RouteScorer() = default;

RouteScorer::~RouteScorer() = default;

void RouteScorer::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
}

RouteDifficulty RouteScorer::scoreRoute(const SearchResult& result,
                                        const DifficultyWeights& weights) const {
    RouteDifficulty difficulty;

    if (!result.hasSolution()) {
        difficulty.totalScore = std::numeric_limits<float>::infinity();
        return difficulty;
    }

    const auto& inputs = result.getInputSchedule();
    const auto& levelData = *m_levelData;
    const auto* physicsSim = m_physicsSim;

    // Analyze clicks
    ClickAnalyzer clickAnalyzer;
    clickAnalyzer.initialize(levelData, physicsSim);
    ClickMetrics clickMetrics = clickAnalyzer.analyzeClicks(result, weights);
    difficulty.clickMetrics = clickMetrics;

    // Analyze timing windows
    TimingWindowMetrics timingMetrics = clickAnalyzer.analyzeTimingWindows(result, weights);
    difficulty.timingMetrics = timingMetrics;

    // Analyze precision
    PrecisionMetrics precisionMetrics;
    precisionMetrics.avgPrecision = clickMetrics.precisionSum / std::max(1, clickMetrics.count);
    precisionMetrics.minPrecision = 1.0f / (clickMetrics.maxTimingWindow + 0.001f);
    precisionMetrics.maxPrecision = 1.0f / (clickMetrics.minTimingWindow + 0.001f);
    precisionMetrics.framePerfectClicks = clickMetrics.count; // Simplified
    difficulty.precisionMetrics = precisionMetrics;

    // Assess risk
    RiskAssessor riskAssessor;
    riskAssessor.initialize(levelData, physicsSim);
    RiskMetrics riskMetrics = riskAssessor.assessRisk(result, weights);
    difficulty.riskMetrics = riskMetrics;

    // Calculate consistency (simplified - would need multiple runs for real consistency)
    ConsistencyMetrics consistencyMetrics;
    consistencyMetrics.successRate = 1.0f - riskMetrics.deathProbability;
    consistencyMetrics.variance = riskMetrics.avgDeathRisk * 0.1f;
    consistencyMetrics.stdDev = std::sqrt(consistencyMetrics.variance);
    consistencyMetrics.sampleCount = 1;
    difficulty.consistencyMetrics = consistencyMetrics;

    // Calculate weighted scores
    difficulty.clickScore = clickMetrics.count * weights.clickWeight;
    difficulty.timingScore = (timingMetrics.tightWindows * 2.0f + timingMetrics.veryTightWindows * 5.0f + timingMetrics.impossibleWindows * 10.0f) * weights.timingWindowWeight;
    difficulty.precisionScore = precisionMetrics.avgPrecision * weights.precisionWeight;
    difficulty.riskScore = riskMetrics.deathProbability * weights.riskWeight;
    difficulty.consistencyScore = (1.0f - consistencyMetrics.successRate) * weights.consistencyWeight;
    difficulty.lengthScore = static_cast<float>(inputs.size()) * weights.lengthWeight;
    difficulty.modeChangeScore = countModeChanges(result) * weights.modeChangeWeight;
    difficulty.orbScore = countOrbs(result, levelData) * weights.orbWeight;
    difficulty.portalScore = countPortals(result, levelData) * weights.portalWeight;

    // Total score
    difficulty.totalScore = difficulty.clickScore + difficulty.timingScore + difficulty.precisionScore +
                           difficulty.riskScore + difficulty.consistencyScore + difficulty.lengthScore +
                           difficulty.modeChangeScore + difficulty.orbScore + difficulty.portalScore;

    return difficulty;
}

int RouteScorer::countModeChanges(const SearchResult& result) const {
    if (!result.hasSolution()) return 0;

    const auto& inputs = result.getInputSchedule();
    const auto& levelData = *m_levelData;
    const auto* physicsSim = m_physicsSim;

    int changes = 0;
    int8_t lastMode = -1;

    PlayerState state = levelData.getStartPosition();
    state.reset();

    for (const auto& input : inputs) {
        auto simResult = physicsSim->step(state, input, input.held, physicsSim->getPhysicsDt());
        if (simResult.died) break;

        if (lastMode != -1 && state.gameMode != lastMode) {
            changes++;
        }
        lastMode = state.gameMode;
    }

    return changes;
}

int RouteScorer::countOrbs(const SearchResult& result, const LevelData& levelData) const {
    // Simplified: count orbs near the path
    int count = 0;
    for (const auto& obj : levelData.objects) {
        if (obj.type == ObjectType::Orb) count++;
    }
    return count;
}

int RouteScorer::countPortals(const SearchResult& result, const LevelData& levelData) const {
    // Simplified: count portals near the path
    int count = 0;
    for (const auto& obj : levelData.objects) {
        if (obj.type == ObjectType::Portal) count++;
    }
    return count;
}

CombinedMetrics RouteScorer::evaluateRoute(const SearchResult& result,
                                           const DifficultyWeights& weights) const {
    CombinedMetrics metrics;
    metrics.routeDifficulty = scoreRoute(result, weights);
    metrics.estimatedAttempts = estimateAttempts(metrics.routeDifficulty);
    metrics.confidence = calculateConfidence(metrics.routeDifficulty);
    metrics.isViable = metrics.routeDifficulty.totalScore < 1000.0f && metrics.confidence > 0.3f;
    return metrics;
}

int RouteScorer::estimateAttempts(const RouteDifficulty& difficulty) const {
    // Rough estimate based on difficulty score
    if (difficulty.totalScore < 100.0f) return 1;
    if (difficulty.totalScore < 300.0f) return 5;
    if (difficulty.totalScore < 600.0f) return 20;
    if (difficulty.totalScore < 1000.0f) return 100;
    return 1000;
}

float RouteScorer::calculateConfidence(const RouteDifficulty& difficulty) const {
    // Confidence based on risk and consistency
    float confidence = 1.0f;
    confidence -= difficulty.riskMetrics.deathProbability * 0.5f;
    confidence -= std::min(difficulty.timingMetrics.impossibleWindows * 0.1f, 0.5f);
    confidence -= std::min(difficulty.timingMetrics.veryTightWindows * 0.05f, 0.3f);
    return std::max(confidence, 0.0f);
}

} // namespace gdautobot