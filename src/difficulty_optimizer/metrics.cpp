// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>

#include "metrics.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// DifficultyWeights implementation
DifficultyWeights::DifficultyWeights()
    : clickWeight(1.0f)
    , timingWindowWeight(2.0f)
    , precisionWeight(1.5f)
    , riskWeight(3.0f)
    , consistencyWeight(2.0f)
    , lengthWeight(0.1f)
    , modeChangeWeight(0.5f)
    , orbWeight(1.0f)
    , portalWeight(0.5f) {}

// ClickMetrics implementation
ClickMetrics::ClickMetrics()
    : count(0)
    , avgTimingWindow(0.0f)
    , minTimingWindow(std::numeric_limits<float>::infinity())
    , maxTimingWindow(0.0f)
    , precisionSum(0.0f)
    , riskSum(0.0f) {}

// TimingWindowMetrics implementation
TimingWindowMetrics::TimingWindowMetrics()
    : totalWindows(0)
    , tightWindows(0)
    , veryTightWindows(0)
    , impossibleWindows(0)
    , avgWindowSize(0.0f)
    , minWindowSize(std::numeric_limits<float>::infinity()) {}

// PrecisionMetrics implementation
PrecisionMetrics::PrecisionMetrics()
    : avgPrecision(0.0f)
    , minPrecision(std::numeric_limits<float>::infinity())
    , maxPrecision(0.0f)
    , precisionVariance(0.0f)
    , framePerfectClicks(0)
    , subFrameClicks(0) {}

// RiskMetrics implementation
RiskMetrics::RiskMetrics()
    : deathProbability(0.0f)
    , avgDeathRisk(0.0f)
    , maxDeathRisk(0.0f)
    , nearMissCount(0)
    , recoveryOpportunities(0)
    , consistencyScore(0.0f) {}

// ConsistencyMetrics implementation
ConsistencyMetrics::ConsistencyMetrics()
    : successRate(0.0f)
    , variance(0.0f)
    , stdDev(0.0f)
    , minScore(std::numeric_limits<float>::infinity())
    , maxScore(0.0f)
    , sampleCount(0) {}

// RouteDifficulty implementation
RouteDifficulty::RouteDifficulty()
    : totalScore(0.0f)
    , clickScore(0.0f)
    , timingScore(0.0f)
    , precisionScore(0.0f)
    , riskScore(0.0f)
    , consistencyScore(0.0f)
    , lengthScore(0.0f)
    , modeChangeScore(0.0f)
    , orbScore(0.0f)
    , portalScore(0.0f)
    , clickMetrics()
    , timingMetrics()
    , precisionMetrics()
    , riskMetrics()
    , consistencyMetrics() {}

// CombinedMetrics implementation
CombinedMetrics::CombinedMetrics()
    : routeDifficulty()
    , estimatedAttempts(0)
    , confidence(0.0f)
    , isViable(false) {}

} // namespace gdautobot