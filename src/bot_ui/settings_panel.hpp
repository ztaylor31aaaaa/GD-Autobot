#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <string>
#include <vector>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/loader/Mod.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/ui/SliderNode.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>

#include "gameplay_executor/gameplay_executor.hpp"
#include "pathfinder/pathfinder.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"

namespace gdautobot {

namespace bot_ui {

// Settings panel for bot configuration

class SettingsPanel {
public:
    SettingsPanel();
    ~SettingsPanel();

    // Settings storage (mirrors mod.json settings) - public for SettingsManager access
    struct Settings {
        // General
        bool enabled = true;
        gameplay_executor::ExecutionMode mode = gameplay_executor::ExecutionMode::Auto;
        bool autoRestart = true;
        int maxRetries = 3;

        // Search
        SearchAlgorithm searchAlgorithm = SearchAlgorithm::LayerDP;
        float maxSearchTime = 30.0f;
        int beamWidth = 1000;
        int maxStates = 100000;
        bool useDedupe = true;
        bool useCapWaterfill = true;

        // Difficulty
        DifficultyWeights difficultyWeights;
        float targetDifficulty = 0.5f;

        // Execution
        float timeScale = 1.0f;
        bool syncPhysics = true;
        int maxDesyncTicks = 5;
        bool enableRecovery = true;
        int maxRecoveries = 3;

        // Visualization
        bool showTrajectory = true;
        bool showClickWindows = true;
        bool showDifficulty = true;
        bool showHazards = true;
        bool showCheckpoints = true;
        float trajectoryAlpha = 0.7f;
        float ghostAlpha = 0.3f;

        // Advanced
        bool debugMode = false;
        bool logPhysics = false;
        bool logSearch = false;
        bool logInputs = false;
        int physicsSubSteps = 1;
        bool deterministicMode = true;
    };

    // Show settings panel
    void show();

    // Hide settings panel
    void hide();

    // Check if visible
    bool isVisible() const { return m_popup != nullptr; }

    // Load settings from mod config
    void loadSettings();

    // Save settings to mod config
    void saveSettings();

    // Reset to defaults
    void resetToDefaults();

    // Callbacks
    void setSettingsChangedCallback(std::function<void()> callback) {
        m_onSettingsChanged = callback;
    }

    // Get current settings
    const Settings& getSettings() const { return m_settings; }
    Settings& getSettings() { return m_settings; }

private:
    geode::ui::Popup* m_popup = nullptr;
    std::function<void()> m_onSettingsChanged;

    // Setting categories
    enum class Category {
        General,
        Search,
        Difficulty,
        Execution,
        Visualization,
        Advanced,
        Count
    };

    // UI elements per category
    struct CategoryUI {
        cocos2d::CCNode* container = nullptr;
        CCMenuItemSpriteExtra* tabButton = nullptr;
        bool created = false;
    };
    CategoryUI m_categories[static_cast<int>(Category::Count)];

    // Current category
    Category m_currentCategory = Category::General;

    // Settings storage
    Settings m_settings;

    void createPopup();
    void createTabs();
    void createCategoryContent(Category cat);
    void switchCategory(Category cat);
    void createGeneralSettings();
    void createSearchSettings();
    void createDifficultySettings();
    void createExecutionSettings();
    void createVisualizationSettings();
    void createAdvancedSettings();

    // Setting widgets
    geode::ui::Toggler* createToggle(const std::string& label, bool& value, const std::string& description = "");
    geode::ui::SliderNode* createSlider(const std::string& label, float& value, float min, float max, float step, const std::string& format = "%.1f");
    CCMenuItemSpriteExtra* createDropdown(const std::string& label, int& value, const std::vector<std::string>& options);
    geode::ui::Button* createButton(const std::string& label, std::function<void()> callback);
    geode::ui::TextInput* createTextInput(const std::string& label, std::string& value, const std::string& placeholder = "");

    void onSettingChanged();
    void onSave(cocos2d::CCObject* sender);
    void onReset(cocos2d::CCObject* sender);
    void onClose(cocos2d::CCObject* sender);

    // Geode settings integration
    void applyToModSettings();
    void loadFromModSettings();
};

// Settings manager for Geode integration
class SettingsManager {
public:
    static SettingsManager& getInstance();

    // Register all mod settings
    static void registerSettings(geode::Mod* mod);

    // Get setting value
    template<typename T>
    T getSetting(const std::string& key, T defaultValue = T{}) const;

    // Set setting value
    template<typename T>
    void setSetting(const std::string& key, T value);

    // Setting keys
    static constexpr const char* ENABLED = "enabled";
    static constexpr const char* MODE = "mode";
    static constexpr const char* AUTO_RESTART = "auto_restart";
    static constexpr const char* MAX_RETRIES = "max_retries";
    static constexpr const char* SEARCH_ALGORITHM = "search_algorithm";
    static constexpr const char* MAX_SEARCH_TIME = "max_search_time";
    static constexpr const char* BEAM_WIDTH = "beam_width";
    static constexpr const char* MAX_STATES = "max_states";
    static constexpr const char* USE_DEDUPE = "use_dedupe";
    static constexpr const char* USE_CAP_WATERFILL = "use_cap_waterfill";
    static constexpr const char* WEIGHT_CLICKS = "weight_clicks";
    static constexpr const char* WEIGHT_TIMING = "weight_timing";
    static constexpr const char* WEIGHT_PRECISION = "weight_precision";
    static constexpr const char* WEIGHT_RISK = "weight_risk";
    static constexpr const char* WEIGHT_CONSISTENCY = "weight_consistency";
    static constexpr const char* TARGET_DIFFICULTY = "target_difficulty";
    static constexpr const char* TIME_SCALE = "time_scale";
    static constexpr const char* SYNC_PHYSICS = "sync_physics";
    static constexpr const char* MAX_DESYNC_TICKS = "max_desync_ticks";
    static constexpr const char* ENABLE_RECOVERY = "enable_recovery";
    static constexpr const char* MAX_RECOVERIES = "max_recoveries";
    static constexpr const char* SHOW_TRAJECTORY = "show_trajectory";
    static constexpr const char* SHOW_CLICK_WINDOWS = "show_click_windows";
    static constexpr const char* SHOW_DIFFICULTY = "show_difficulty";
    static constexpr const char* SHOW_HAZARDS = "show_hazards";
    static constexpr const char* SHOW_CHECKPOINTS = "show_checkpoints";
    static constexpr const char* TRAJECTORY_ALPHA = "trajectory_alpha";
    static constexpr const char* GHOST_ALPHA = "ghost_alpha";
    static constexpr const char* DEBUG_MODE = "debug_mode";
    static constexpr const char* LOG_PHYSICS = "log_physics";
    static constexpr const char* LOG_SEARCH = "log_search";
    static constexpr const char* LOG_INPUTS = "log_inputs";
    static constexpr const char* PHYSICS_SUB_STEPS = "physics_sub_steps";
    static constexpr const char* DETERMINISTIC_MODE = "deterministic_mode";

private:
    SettingsManager() = default;
    geode::Mod* m_mod = nullptr;
};

// Settings validation
namespace settings_validator {

bool validateSettings(const SettingsPanel::Settings& settings);
std::string getValidationError(const SettingsPanel::Settings& settings);
void clampSettings(SettingsPanel::Settings& settings);

} // namespace settings_validator

} // namespace bot_ui

} // namespace gdautobot