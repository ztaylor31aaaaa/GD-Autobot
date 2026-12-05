// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <algorithm>
#include <limits>

#include "difficulty_optimizer.hpp"
#include "metrics.hpp"
#include "click_analyzer.hpp"
#include "precision_calc.hpp"
#include "risk_assessor.hpp"
#include "route_scorer.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// DifficultyOptimizer implementation
DifficultyOptimizer::DifficultyOptimizer() = default;

DifficultyOptimizer::~DifficultyOptimizer() = default;

void DifficultyOptimizer::initialize(const LevelData& levelData, PhysicsSimulator* physicsSim) {
    m_levelData = &levelData;
    m_physicsSim = physicsSim;
    m_routeScorer.initialize(levelData, physicsSim);
}