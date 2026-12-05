#pragma once

// Required before <Geode/Geode.hpp> which may include <numeric>
#include <functional>
#include <type_traits>

#include <vector>
#include <string>
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// Difficulty weights for route scoring
struct DifficultyWeights {
    float clicks = 1.0f;         // Weight for number of clicks
    float timing = 1.5f;         // Weight for timing window tightness
    float precision = 1.0f;      // Weight for precision requirements
    float risk = 2.0f;           // Weight for death risk
    float consistency = 1.0f;    // Weight for consistency (inverse of variance)

    // Aliases for RouteScorer compatibility
    float clickWeight = 1.0f;
    float timingWindowWeight = 1.5f;
    float precisionWeight = 1.0f;
    float riskWeight = 2.0f;
    float consistencyWeight = 1.0f;

    DifficultyWeights() = default;
    DifficultyWeights(float c, float t, float p, float r, float con)
        : clicks(c), timing(t), precision(p), risk(r), consistency(con),
          clickWeight(c), timingWindowWeight(t), precisionWeight(p), riskWeight(r), consistencyWeight(con) {}

    bool operator==(const DifficultyWeights& other) const {
        return clicks == other.clicks && timing == other.timing &&
               precision == other.precision && risk == other.risk &&
               consistency == other.consistency;
    }
};

// Route difficulty metrics
struct RouteDifficulty {
    int clickCount = 0;
    float totalTimingWindow = 0.0f;
    float minTimingWindow = 0.0f;
    float maxTimingWindow = 0.0f;
    float avgPrecision = 0.0f;
    float minPrecision = 0.0f;
    float riskScore = 0.0f;
    float consistencyScore = 1.0f;
    float overallScore = 0.0f;
    float variance = 0.0f;

    std::vector<cocos2d::CCPoint> clickPositions;
    std::vector<float> precisionRequirements;
    std::vector<int> deathPoints;
    float recoveryDifficulty = 0.0f;
};

// Difficulty breakdown for UI
struct DifficultyBreakdown {
    float clickDifficulty = 0.0f;
    float timingDifficulty = 0.0f;
    float precisionDifficulty = 0.0f;
    float riskDifficulty = 0.0f;
    float consistencyDifficulty = 0.0f;
    float total = 0.0f;
    std::string rating;  // "Easy", "Medium", "Hard", "Extreme"
};

} // namespace gdautobot