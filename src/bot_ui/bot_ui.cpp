// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <memory>
#include <string>
#include <vector>

#include <geode/loader/Mod.hpp>
#include <geode/ui/Popup.hpp>
#include <geode/ui/TextInput.hpp>

#include "bot_ui.hpp"
#include "main_button.hpp"
#include "mode_selector.hpp"
#include "route_display.hpp"
#include "progress_tracker.hpp"
#include "difficulty_display.hpp"
#include "settings_panel.hpp"
#include "debug_overlay.hpp"
#include "gameplay_executor/gameplay_executor.hpp"
#include "pathfinder/pathfinder.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"
#include "level_analyzer/level_analyzer.hpp"



// BotUI implementation
gdautobot::bot_ui::BotUI::BotUI()
    : m_mainButton(nullptr)
    , m_modeSelector(nullptr)
    , m_routeDisplay(nullptr)
    , m_progressTracker(nullptr)
    , m_difficultyDisplay(nullptr)
    , m_settingsPanel(nullptr)
    , m_debugOverlay(nullptr)
    , m_executor(nullptr)
    , m_pathfinder(nullptr)
    , m_difficultyOptimizer(nullptr)
    , m_visible(false) {}

gdautobot::bot_ui::BotUI::~BotUI() = default;

void gdautobot::bot_ui::BotUI::initialize(gdautobot::gameplay_executor::GameplayExecutor* executor,
                       gdautobot::Pathfinder* pathfinder,
                       gdautobot::DifficultyOptimizer* difficultyOptimizer) {
    m_executor = executor;
    m_pathfinder = pathfinder;
    m_difficultyOptimizer = difficultyOptimizer;

    createUI();
}

void gdautobot::bot_ui::BotUI::createUI() {
    // Create main button
    m_mainButton = std::make_unique<gdautobot::bot_ui::MainButton>();
    m_mainButton->initialize(this);

    // Create mode selector
    m_modeSelector = std::make_unique<gdautobot::bot_ui::ModeSelector>();
    m_modeSelector->initialize(this);

    // Create route display
    m_routeDisplay = std::make_unique<gdautobot::bot_ui::RouteDisplay>();
    m_routeDisplay->initialize(this);

    // Create progress tracker
    m_progressTracker = std::make_unique<gdautobot::bot_ui::ProgressTracker>();
    m_progressTracker->initialize(this);

    // Create difficulty display
    m_difficultyDisplay = std::make_unique<gdautobot::bot_ui::DifficultyDisplay>();
    m_difficultyDisplay->initialize(this);

    // Create settings panel
    m_settingsPanel = std::make_unique<gdautobot::bot_ui::SettingsPanel>();
    m_settingsPanel->initialize(this);

    // Create debug overlay
    m_debugOverlay = std::make_unique<gdautobot::bot_ui::DebugOverlay>();
    m_debugOverlay->initialize(this);
}

void gdautobot::bot_ui::BotUI::show() {
    if (m_visible) return;
    m_visible = true;

    if (m_mainButton) m_mainButton->show();
    if (m_modeSelector) m_modeSelector->show();
    if (m_routeDisplay) m_routeDisplay->show();
    if (m_progressTracker) m_progressTracker->show();
    if (m_difficultyDisplay) m_difficultyDisplay->show();
    if (m_debugOverlay) m_debugOverlay->show();
}

void gdautobot::bot_ui::BotUI::hide() {
    if (!m_visible) return;
    m_visible = false;

    if (m_mainButton) m_mainButton->hide();
    if (m_modeSelector) m_modeSelector->hide();
    if (m_routeDisplay) m_routeDisplay->hide();
    if (m_progressTracker) m_progressTracker->hide();
    if (m_difficultyDisplay) m_difficultyDisplay->hide();
    if (m_settingsPanel) m_settingsPanel->hide();
    if (m_debugOverlay) m_debugOverlay->hide();
}

void gdautobot::bot_ui::BotUI::toggle() {
    if (m_visible) hide();
    else show();
}

bool gdautobot::bot_ui::BotUI::isVisible() const {
    return m_visible;
}

void gdautobot::bot_ui::BotUI::update(float dt) {
    if (!m_visible) return;

    if (m_mainButton) m_mainButton->update(dt);
    if (m_modeSelector) m_modeSelector->update(dt);
    if (m_routeDisplay) m_routeDisplay->update(dt);
    if (m_progressTracker) m_progressTracker->update(dt);
    if (m_difficultyDisplay) m_difficultyDisplay->update(dt);
    if (m_debugOverlay) m_debugOverlay->update(dt);
}

void gdautobot::bot_ui::BotUI::onModeChanged(gdautobot::gameplay_executor::BotMode mode) {
    if (m_executor) {
        gdautobot::gameplay_executor::ExecutorSettings settings = m_executor->getSettings();
        // Update executor settings based on mode
        m_executor->setSettings(settings);
    }
}

void gdautobot::bot_ui::BotUI::onSearchRequested() {
    if (!m_pathfinder || !m_executor) return;

    // Get current level data
    // In real implementation, this would get the current level from PlayLayer

    // Perform search
    gdautobot::SearchConfig config;
    config.algorithm = gdautobot::SearchAlgorithm::Hybrid;
    config.maxDepth = 50000;
    config.maxNodes = 1000000;
    config.maxTime = 30.0f;
    config.beamWidth = 5000;

    auto result = m_pathfinder->search(config);

    if (result.found) {
        // Analyze difficulty
        gdautobot::DifficultyWeights weights;
        auto difficulty = m_difficultyOptimizer->analyzeRoute(result, weights);

        // Update displays
        if (m_routeDisplay) m_routeDisplay->setRoute(result);
        if (m_difficultyDisplay) m_difficultyDisplay->setDifficulty(difficulty);
        if (m_progressTracker) m_progressTracker->reset();

        // Start execution
        m_executor->start(result);
    }
}

void gdautobot::bot_ui::BotUI::onSettingsChanged(const ModSettings& settings) {
    if (m_executor) {
        gdautobot::gameplay_executor::ExecutorSettings execSettings;
        execSettings.recoveryEnabled = settings.get<bool>("recovery-enabled");
        execSettings.maxRecoveries = settings.get<int>("max-recoveries");
        m_executor->setSettings(execSettings);
    }

    if (m_debugOverlay) {
        m_debugOverlay->setShowTrajectory(settings.get<bool>("show-trajectory"));
        m_debugOverlay->setShowClickWindows(settings.get<bool>("show-click-windows"));
        m_debugOverlay->setShowDifficulty(settings.get<bool>("show-difficulty"));
    }
}

gdautobot::bot_ui::MainButton* gdautobot::bot_ui::BotUI::getMainButton() {
    return m_mainButton.get();
}

gdautobot::bot_ui::ModeSelector* gdautobot::bot_ui::BotUI::getModeSelector() {
    return m_modeSelector.get();
}

gdautobot::bot_ui::RouteDisplay* gdautobot::bot_ui::BotUI::getRouteDisplay() {
    return m_routeDisplay.get();
}

gdautobot::bot_ui::ProgressTracker* gdautobot::bot_ui::BotUI::getProgressTracker() {
    return m_progressTracker.get();
}

gdautobot::bot_ui::DifficultyDisplay* gdautobot::bot_ui::BotUI::getDifficultyDisplay() {
    return m_difficultyDisplay.get();
}

gdautobot::bot_ui::SettingsPanel* gdautobot::bot_ui::BotUI::getSettingsPanel() {
    return m_settingsPanel.get();
}

gdautobot::bot_ui::DebugOverlay* gdautobot::bot_ui::BotUI::getDebugOverlay() {
    return m_debugOverlay.get();
}