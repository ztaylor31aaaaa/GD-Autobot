#pragma once

// Required before <Geode/Geode.hpp> which may include <numeric>
#include <functional>
#include <type_traits>

#include "difficulty_types.hpp"
#include "click_analyzer.hpp"
#include "precision_calc.hpp"
#include "risk_assessor.hpp"
#include "metrics.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include <vector>
#include <algorithm>
#include <limits>

namespace gdautobot {

// Scored route for ranking
struct RouteScore {
    int index = 0;
    float overallScore = 0.0f;
    RouteDifficulty difficulty;
    int rank = 0;
};

// Consistency metrics
struct ConsistencyMetrics {
    float successRate = 0.0f;
    float variance = 0.0f;
    float consistency = 0.0f;
};

// RouteScorer - analyzes route consistency and scores routes
class RouteScorer {
public:
    RouteScorer();
    ~RouteScorer();

    void initialize(const LevelData& levelData, PhysicsSimulator* physicsSim);

    // Calculate overall difficulty score
    float calculateOverallScore(const RouteDifficulty& difficulty, const DifficultyWeights& weights);

    // Analyze consistency by running multiple simulations with variations
    ConsistencyMetrics analyzeConsistency(const SearchResult& result, const DifficultyWeights& weights);

    // Score all routes and rank them
    std::vector<RouteScore> scoreAllRoutes(const std::vector<SearchResult>& results, const DifficultyWeights& weights);

    // Select best route
    RouteScore selectBestRoute(const std::vector<SearchResult>& results, const DifficultyWeights& weights);

    // Quick route analysis
    RouteDifficulty analyzeRoute(const SearchResult& result, const DifficultyWeights& weights);

private:
    const LevelData* m_levelData = nullptr;
    PhysicsSimulator* m_physicsSim = nullptr;
};

} // namespace gdautobot