#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <memory>
#include <string>
#include <vector>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/loader/Mod.hpp>

// Forward declarations
namespace gdautobot {
class Pathfinder;
class DifficultyOptimizer;
}

#include "main_button.hpp"
#include "mode_selector.hpp"
#include "route_display.hpp"
#include "progress_tracker.hpp"
#include "difficulty_display.hpp"
#include "settings_panel.hpp"
#include "debug_overlay.hpp"
#include "gameplay_executor/gameplay_executor.hpp"
#include "gameplay_executor/recovery_manager.hpp"

namespace gdautobot {

namespace bot_ui {

// Main UI controller managing all bot UI components

class BotUI {
public:
    BotUI();
    ~BotUI();

    // Initialize UI components
    void initialize();

    // Show/hide main UI
    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }

    // Update UI (called each frame)
    void update(float deltaTime);

    // Set gameplay executor reference
    void setExecutor(gameplay_executor::GameplayExecutor* executor) { m_executor = executor; }

    // Get UI components
    MainButton* getMainButton() { return m_mainButton.get(); }
    ModeSelector* getModeSelector() { return m_modeSelector.get(); }
    RouteDisplay* getRouteDisplay() { return m_routeDisplay.get(); }
    ProgressTracker* getProgressTracker() { return m_progressTracker.get(); }
    DifficultyDisplay* getDifficultyDisplay() { return m_difficultyDisplay.get(); }
    SettingsPanel* getSettingsPanel() { return m_settingsPanel.get(); }
    DebugOverlay* getDebugOverlay() { return m_debugOverlay.get(); }

    // Settings
    void setShowTrajectory(bool show) { m_showTrajectory = show; }
    void setShowClickWindows(bool show) { m_showClickWindows = show; }
    void setShowDifficulty(bool show) { m_showDifficulty = show; }
    void setShowDebugOverlay(bool show) { m_showDebugOverlay = show; }

    bool getShowTrajectory() const { return m_showTrajectory; }
    bool getShowClickWindows() const { return m_showClickWindows; }
    bool getShowDifficulty() const { return m_showDifficulty; }
    bool getShowDebugOverlay() const { return m_showDebugOverlay; }

    // Handle game events
    void onLevelStart(const LevelData& levelData);
    void onLevelComplete();
    void onDeath(int tick, const PlayerState& state);
    void onRouteFound(const SearchResult& route);
    void onRecoveryAttempt(const gdautobot::gameplay_executor::RecoveryAttempt& attempt);

private:
    gameplay_executor::GameplayExecutor* m_executor = nullptr;
    Pathfinder* m_pathfinder = nullptr;
    DifficultyOptimizer* m_difficultyOptimizer = nullptr;
    bool m_visible = false;
    bool m_initialized = false;

    // UI components
    std::unique_ptr<MainButton> m_mainButton;
    std::unique_ptr<ModeSelector> m_modeSelector;
    std::unique_ptr<RouteDisplay> m_routeDisplay;
    std::unique_ptr<ProgressTracker> m_progressTracker;
    std::unique_ptr<DifficultyDisplay> m_difficultyDisplay;
    std::unique_ptr<SettingsPanel> m_settingsPanel;
    std::unique_ptr<DebugOverlay> m_debugOverlay;

    // Visualization settings
    bool m_showTrajectory = true;
    bool m_showClickWindows = true;
    bool m_showDifficulty = true;
    bool m_showDebugOverlay = false;

    // Geode UI integration
    geode::ui::Popup* m_mainPopup = nullptr;

    // Internal methods
    void createMainPopup();
    void createGameOverlay();
    void setupHooks();
    void cleanup();
    void createUI();

public:
    void initialize(gameplay_executor::GameplayExecutor* executor,
                   Pathfinder* pathfinder,
                   DifficultyOptimizer* difficultyOptimizer);
};

// Global UI instance
BotUI& getGlobalUI();

// Geode UI helper functions
namespace ui_utils {

// Create a standard button
CCMenuItemSpriteExtra* createButton(
    const std::string& text,
    const std::function<void()>& callback,
    float width = 120.0f,
    float height = 40.0f
);

// Create a toggle button
CCMenuItemToggler* createToggle(
    bool initialState,
    const std::function<void(bool)>& callback,
    const char* onSprite = "GJ_checkOn_001.png",
    const char* offSprite = "GJ_checkOff_001.png"
);

// Create a slider
geode::ui::SliderNode* createSlider(
    float minValue,
    float maxValue,
    float initialValue,
    const std::function<void(float)>& callback
);

// Create a dropdown/select
CCMenuItemSpriteExtra* createDropdown(
    const std::vector<std::string>& options,
    int selectedIndex,
    const std::function<void(int)>& callback
);

// Create a label
geode::ui::Label* createLabel(
    const std::string& text,
    const std::string& font = "bigFont.fnt",
    float scale = 0.5f
);

// Create a text input
geode::ui::TextInput* createTextInput(
    const std::string& placeholder,
    const std::function<void(const std::string&)>& callback,
    float width = 200.0f
);

// Layout helpers
void centerNode(cocos2d::CCNode* node, cocos2d::CCNode* parent);
void arrangeVertical(cocos2d::CCArray* nodes, float spacing, float startY = 0.0f);
void arrangeHorizontal(cocos2d::CCArray* nodes, float spacing, float startX = 0.0f);

} // namespace ui_utils

} // namespace bot_ui

} // namespace gdautobot