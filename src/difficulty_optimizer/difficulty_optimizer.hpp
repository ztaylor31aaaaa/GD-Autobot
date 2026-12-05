#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>

#include <Geode/Geode.hpp>

#include "difficulty_types.hpp"
#include "click_analyzer.hpp"
#include "precision_calc.hpp"
#include "risk_assessor.hpp"
#include "metrics.hpp"
#include "route_scorer.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/player_state.hpp"
#include "pathfinder/pathfinder.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// Scored route for comparison
struct ScoredRoute {
    SearchResult result;
    RouteDifficulty metrics;
    float weightedScore = 0.0f;
    int rank = 0;
};

// DifficultyOptimizer - Evaluates and optimizes route difficulty
class DifficultyOptimizer {
public:
    DifficultyOptimizer();
    ~DifficultyOptimizer();

    // Initialize with level data
    void initialize(const LevelData& levelData, PhysicsSimulator* physicsSim);

    // Set difficulty weights
    void setWeights(float clicks, float timing, float precision, float risk, float consistency);
    void setWeights(const DifficultyWeights& weights);
    const DifficultyWeights& getWeights() const { return m_weights; }

    // Calculate difficulty score for a route
    float calculateScore(const SearchState& state) const;
    float calculateScore(const SearchResult& result) const;
    float calculateScore(const SearchResult& result, const DifficultyWeights& weights) const;
    RouteDifficulty analyzeRoute(const SearchResult& result) const;
    RouteDifficulty analyzeRoute(const SearchResult& result, const DifficultyWeights& weights) const;

    // Analyze multiple routes
    std::vector<RouteDifficulty> analyzeRoutes(
        const std::vector<SearchResult>& results,
        const DifficultyWeights& weights
    );

    // Compare and rank routes
    std::vector<ScoredRoute> rankRoutes(const std::vector<SearchResult>& routes) const;
    ScoredRoute selectBestRoute(const std::vector<SearchResult>& routes) const;

    // Optimize route for difficulty (local search)
    SearchResult optimizeRoute(const SearchResult& initial, int iterations = 100);

    // Get difficulty breakdown for UI
    struct DifficultyBreakdown {
        float clickDifficulty = 0.0f;
        float timingDifficulty = 0.0f;
        float precisionDifficulty = 0.0f;
        float riskDifficulty = 0.0f;
        float consistencyDifficulty = 0.0f;
        float total = 0.0f;
        std::string rating;  // "Easy", "Medium", "Hard", "Extreme"
    };
    DifficultyBreakdown getBreakdown(const RouteDifficulty& metrics) const;

    // Settings
    void setClickWindowThreshold(float ticks) { m_clickWindowThreshold = ticks; }
    void setPrecisionThreshold(float threshold) { m_precisionThreshold = threshold; }

private:
    DifficultyWeights m_weights;
    const LevelData* m_levelData = nullptr;
    PhysicsSimulator* m_physicsSim = nullptr;

    RouteScorer m_routeScorer;

    float m_clickWindowThreshold = 2.0f;
    float m_precisionThreshold = 0.5f;
};

} // namespace gdautobot