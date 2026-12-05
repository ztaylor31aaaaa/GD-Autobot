// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <memory>
#include <string>
#include <vector>

#include <Geode/Geode.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/Event.hpp>
#include <Geode/ui/GeodeUI.hpp>

#include "level_analyzer/level_analyzer.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/pathfinder.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"
#include "gameplay_executor/gameplay_executor.hpp"
#include "bot_ui/bot_ui.hpp"

using namespace geode::prelude;

namespace gdautobot {

// Global module instances
static std::unique_ptr<LevelAnalyzer> g_levelAnalyzer;
static std::unique_ptr<PhysicsSimulator> g_physicsSimulator;
static std::unique_ptr<Pathfinder> g_pathfinder;
static std::unique_ptr<DifficultyOptimizer> g_difficultyOptimizer;
static std::unique_ptr<GameplayExecutor> g_gameplayExecutor;
static std::unique_ptr<BotUI> g_botUI;

// Settings
static bool g_enabled = false;
static std::string g_mode = "auto";
static std::string g_searchAlgorithm = "layer-dp";
static float g_difficultyWeightClicks = 1.0f;
static float g_difficultyWeightTiming = 1.5f;
static float g_difficultyWeightPrecision = 1.0f;
static float g_difficultyWeightRisk = 2.0f;
static float g_difficultyWeightConsistency = 1.0f;
static int g_maxSearchTimeMs = 5000;
static bool g_showTrajectory = true;
static bool g_showClickWindows = true;
static bool g_showDifficulty = true;
static bool g_recoveryEnabled = true;
static int g_maxRecoveries = 5;

} // namespace gdautobot

// Mod entry point
$on_mod(Loaded) {
    using namespace gdautobot;

    log::info("GD Autonomous Bot loaded!");

    // Initialize modules
    g_levelAnalyzer = std::make_unique<LevelAnalyzer>();
    g_physicsSimulator = std::make_unique<PhysicsSimulator>();
    g_pathfinder = std::make_unique<Pathfinder>();
    g_difficultyOptimizer = std::make_unique<DifficultyOptimizer>();
    g_gameplayExecutor = std::make_unique<GameplayExecutor>();
    g_botUI = std::make_unique<BotUI>();

    // Load settings
    auto& settings = Mod::get()->getSettings();
    g_enabled = settings.get<bool>("enabled");
    g_mode = settings.get<std::string>("mode");
    g_searchAlgorithm = settings.get<std::string>("search-algorithm");
    g_difficultyWeightClicks = settings.get<float>("difficulty-weight-clicks");
    g_difficultyWeightTiming = settings.get<float>("difficulty-weight-timing");
    g_difficultyWeightPrecision = settings.get<float>("difficulty-weight-precision");
    g_difficultyWeightRisk = settings.get<float>("difficulty-weight-risk");
    g_difficultyWeightConsistency = settings.get<float>("difficulty-weight-consistency");
    g_maxSearchTimeMs = settings.get<int>("max-search-time");
    g_showTrajectory = settings.get<bool>("show-trajectory");
    g_showClickWindows = settings.get<bool>("show-click-windows");
    g_showDifficulty = settings.get<bool>("show-difficulty");
    g_recoveryEnabled = settings.get<bool>("recovery-enabled");
    g_maxRecoveries = settings.get<int>("max-recoveries");

    // Initialize modules with settings
    g_pathfinder->setAlgorithm(g_searchAlgorithm);
    g_pathfinder->setMaxSearchTime(g_maxSearchTimeMs);
    g_difficultyOptimizer->setWeights(g_difficultyWeightClicks, g_difficultyWeightTiming,
                                      g_difficultyWeightPrecision, g_difficultyWeightRisk,
                                      g_difficultyWeightConsistency);
    g_gameplayExecutor->setRecoverySettings(g_recoveryEnabled, g_maxRecoveries);
    g_botUI->setDisplayOptions(g_showTrajectory, g_showClickWindows, g_showDifficulty);

    if (g_enabled) {
        g_gameplayExecutor->start(g_mode);
    }

    // Initialize UI
    g_botUI->initialize();
}

// Setting changed handler
$on_mod(SettingChanged) {
    using namespace gdautobot;

    // Geode 6.x: use geode::event to access the SettingChanged event
    auto& setting = geode::event->getSetting();
    auto key = setting.getKey();

    if (key == "enabled") {
        g_enabled = setting.get<bool>();
        if (g_enabled) {
            g_gameplayExecutor->start(g_mode);
        } else {
            g_gameplayExecutor->stop();
        }
    } else if (key == "mode") {
        g_mode = setting.get<std::string>();
        if (g_enabled) {
            g_gameplayExecutor->setMode(g_mode);
        }
    } else if (key == "search-algorithm") {
        g_searchAlgorithm = setting.get<std::string>();
        g_pathfinder->setAlgorithm(g_searchAlgorithm);
    } else if (key == "difficulty-weight-clicks") {
        g_difficultyWeightClicks = setting.get<float>();
        g_difficultyOptimizer->setWeights(g_difficultyWeightClicks, g_difficultyWeightTiming,
                                          g_difficultyWeightPrecision, g_difficultyWeightRisk,
                                          g_difficultyWeightConsistency);
    } else if (key == "difficulty-weight-timing") {
        g_difficultyWeightTiming = setting.get<float>();
        g_difficultyOptimizer->setWeights(g_difficultyWeightClicks, g_difficultyWeightTiming,
                                          g_difficultyWeightPrecision, g_difficultyWeightRisk,
                                          g_difficultyWeightConsistency);
    } else if (key == "difficulty-weight-precision") {
        g_difficultyWeightPrecision = setting.get<float>();
        g_difficultyOptimizer->setWeights(g_difficultyWeightClicks, g_difficultyWeightTiming,
                                          g_difficultyWeightPrecision, g_difficultyWeightRisk,
                                          g_difficultyWeightConsistency);
    } else if (key == "difficulty-weight-risk") {
        g_difficultyWeightRisk = setting.get<float>();
        g_difficultyOptimizer->setWeights(g_difficultyWeightClicks, g_difficultyWeightTiming,
                                          g_difficultyWeightPrecision, g_difficultyWeightRisk,
                                          g_difficultyWeightConsistency);
    } else if (key == "difficulty-weight-consistency") {
        g_difficultyWeightConsistency = setting.get<float>();
        g_difficultyOptimizer->setWeights(g_difficultyWeightClicks, g_difficultyWeightTiming,
                                          g_difficultyWeightPrecision, g_difficultyWeightRisk,
                                          g_difficultyWeightConsistency);
    } else if (key == "max-search-time") {
        g_maxSearchTimeMs = setting.get<int>();
        g_pathfinder->setMaxSearchTime(g_maxSearchTimeMs);
    } else if (key == "show-trajectory") {
        g_showTrajectory = setting.get<bool>();
        g_botUI->setDisplayOptions(g_showTrajectory, g_showClickWindows, g_showDifficulty);
    } else if (key == "show-click-windows") {
        g_showClickWindows = setting.get<bool>();
        g_botUI->setDisplayOptions(g_showTrajectory, g_showClickWindows, g_showDifficulty);
    } else if (key == "show-difficulty") {
        g_showDifficulty = setting.get<bool>();
        g_botUI->setDisplayOptions(g_showTrajectory, g_showClickWindows, g_showDifficulty);
    } else if (key == "recovery-enabled") {
        g_recoveryEnabled = setting.get<bool>();
        g_gameplayExecutor->setRecoverySettings(g_recoveryEnabled, g_maxRecoveries);
    } else if (key == "max-recoveries") {
        g_maxRecoveries = setting.get<int>();
        g_gameplayExecutor->setRecoverySettings(g_recoveryEnabled, g_maxRecoveries);
    }
}

// Gameplay hooks
$execute {
    // Hook PlayLayer::init for level analysis
    Mod::get()->hook("PlayLayer::init", [](auto self, auto level) {
        auto result = self->original(level);
        if (result && gdautobot::g_gameplayExecutor->isActive()) {
            gdautobot::g_levelAnalyzer->analyzeLevel(level);
            gdautobot::g_gameplayExecutor->onLevelStart(level);
        }
        return result;
    }, hook::priority::Normal);

    // Hook PlayLayer::update for gameplay execution
    Mod::get()->hook("PlayLayer::update", [](auto self, float dt) {
        if (gdautobot::g_gameplayExecutor->isActive()) {
            gdautobot::g_gameplayExecutor->onUpdate(dt);
        }
        return self->original(dt);
    }, hook::priority::Normal);

    // Hook PlayLayer::playerDestroyed for death recovery
    Mod::get()->hook("PlayLayer::playerDestroyed", [](auto self, auto player, auto object) {
        if (gdautobot::g_gameplayExecutor->isActive()) {
            gdautobot::g_gameplayExecutor->onDeath(player, object);
        }
        return self->original(player, object);
    }, hook::priority::Normal);

    // Hook PlayLayer::checkCollisions for state sync
    Mod::get()->hook("PlayLayer::checkCollisions", [](auto self, auto player, auto obj, float dt, bool p3) {
        if (gdautobot::g_gameplayExecutor->isActive()) {
            gdautobot::g_gameplayExecutor->onCollisionCheck(player, obj, dt, p3);
        }
        return self->original(player, obj, dt, p3);
    }, hook::priority::Normal);

    // Hook MenuLayer::init for main menu button
    Mod::get()->hook("MenuLayer::init", [](auto self) {
        auto result = self->original();
        if (result) {
            gdautobot::g_botUI->createMainMenuButton();
        }
        return result;
    }, hook::priority::Normal);

    // Hook PauseLayer::init for pause overlay
    Mod::get()->hook("PauseLayer::init", [](auto self) {
        auto result = self->original();
        if (result && gdautobot::g_gameplayExecutor->isActive()) {
            gdautobot::g_botUI->createPauseOverlay();
        }
        return result;
    }, hook::priority::Normal);
}