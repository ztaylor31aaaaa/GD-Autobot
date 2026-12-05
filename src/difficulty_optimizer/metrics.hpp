#pragma once

// Required before <Geode/Geode.hpp> which may include <numeric>
#include <functional>
#include <type_traits>

#include <vector>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <string>

namespace gdautobot {

namespace metrics {

// Statistical metrics for difficulty analysis

// Mean
inline float mean(const std::vector<float>& values) {
    if (values.empty()) return 0.0f;
    return std::accumulate(values.begin(), values.end(), 0.0f) / values.size();
}

// Variance
inline float variance(const std::vector<float>& values, float meanVal = -1.0f) {
    if (values.size() < 2) return 0.0f;
    if (meanVal < 0) meanVal = mean(values);
    float sum = 0.0f;
    for (float v : values) {
        float diff = v - meanVal;
        sum += diff * diff;
    }
    return sum / values.size();
}

// Standard deviation
inline float stdev(const std::vector<float>& values) {
    return std::sqrt(variance(values));
}

// Min/Max
inline float minVal(const std::vector<float>& values) {
    if (values.empty()) return 0.0f;
    return *std::min_element(values.begin(), values.end());
}

inline float maxVal(const std::vector<float>& values) {
    if (values.empty()) return 0.0f;
    return *std::max_element(values.begin(), values.end());
}

// Percentile
inline float percentile(const std::vector<float>& values, float p) {
    if (values.empty()) return 0.0f;
    std::vector<float> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    size_t idx = static_cast<size_t>(p * (sorted.size() - 1));
    return sorted[idx];
}

// Median
inline float median(const std::vector<float>& values) {
    return percentile(values, 0.5f);
}

// Coefficient of variation (normalized stddev)
inline float cv(const std::vector<float>& values) {
    float m = mean(values);
    if (m == 0) return 0.0f;
    return stdev(values) / m;
}

// Normalize value to 0-1 range
inline float normalize(float value, float min, float max) {
    if (max <= min) return 0.5f;
    return std::clamp((value - min) / (max - min), 0.0f, 1.0f);
}

// Sigmoid normalization
inline float sigmoidNormalize(float value, float center, float scale) {
    return 1.0f / (1.0f + std::exp(-(value - center) / scale));
}

// Difficulty curve functions

// Click difficulty: more clicks = harder, but with diminishing returns
inline float clickDifficulty(int clicks, float maxClicks = 100.0f) {
    if (clicks <= 0) return 0.0f;
    float ratio = static_cast<float>(std::log1p(static_cast<double>(clicks)) / std::log1p(static_cast<double>(maxClicks)));
    return (ratio < 1.0f) ? ratio : 1.0f;
}

// Timing difficulty: tighter windows = harder
inline float timingDifficulty(float avgWindow, float minWindow = 1.0f, float maxWindow = 10.0f) {
    // Invert: smaller window = higher difficulty
    float normalized = normalize(avgWindow, minWindow, maxWindow);
    return 1.0f - normalized;
}

// Precision difficulty: based on required positioning accuracy
inline float precisionDifficulty(float avgPrecision, float maxPrecision = 1.0f) {
    return std::clamp(avgPrecision / maxPrecision, 0.0f, 1.0f);
}

// Risk difficulty: probability of death
inline float riskDifficulty(float deathProbability) {
    return std::clamp(deathProbability, 0.0f, 1.0f);
}

// Consistency difficulty: inverse of consistency
inline float consistencyDifficulty(float consistency) {
    return 1.0f - std::clamp(consistency, 0.0f, 1.0f);
}

// Combined difficulty with weights
inline float combinedDifficulty(
    float clicks, float timing, float precision, float risk, float consistency,
    float wClicks, float wTiming, float wPrecision, float wRisk, float wConsistency
) {
    float totalWeight = wClicks + wTiming + wPrecision + wRisk + wConsistency;
    if (totalWeight == 0) return 0.0f;

    return (clicks * wClicks + timing * wTiming + precision * wPrecision +
            risk * wRisk + consistency * wConsistency) / totalWeight;
}

// Difficulty rating from score
inline std::string difficultyRating(float score) {
    if (score < 0.15f) return "Auto";
    if (score < 0.30f) return "Easy";
    if (score < 0.45f) return "Normal";
    if (score < 0.60f) return "Hard";
    if (score < 0.75f) return "Harder";
    if (score < 0.85f) return "Insane";
    return "Extreme";
}

// GD star rating estimation (1-10 stars)
inline int estimateStars(float score) {
    if (score < 0.1f) return 1;
    if (score < 0.2f) return 2;
    if (score < 0.3f) return 3;
    if (score < 0.4f) return 4;
    if (score < 0.5f) return 5;
    if (score < 0.6f) return 6;
    if (score < 0.7f) return 7;
    if (score < 0.8f) return 8;
    if (score < 0.9f) return 9;
    return 10;
}

} // namespace metrics

} // namespace gdautobot