// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <memory>

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/ui/SliderNode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/binding/FLAlertLayer.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "settings_panel.hpp"
#include "bot_ui.hpp"

// SettingsPanel implementation
gdautobot::bot_ui::SettingsPanel::SettingsPanel()
    : m_popup(nullptr)
    , m_onSettingsChanged(nullptr)
    , m_currentCategory(Category::General)
    , m_settings() {}

gdautobot::bot_ui::SettingsPanel::~SettingsPanel() = default;

void gdautobot::bot_ui::SettingsPanel::show() {
    if (m_popup) return;
    createPopup();
}

void gdautobot::bot_ui::SettingsPanel::hide() {
    if (!m_popup) return;
    m_popup->removeFromParent();
    m_popup = nullptr;
}

bool gdautobot::bot_ui::SettingsPanel::isVisible() const {
    return m_popup != nullptr;
}

void gdautobot::bot_ui::SettingsPanel::createPopup() {
    // Use FLAlertLayer's createQuickPopup for a simple modal dialog
    // Note: For a full settings panel with tabs, sliders, toggles, a custom Popup subclass would be needed.
    // This is a simplified version using the quick popup.
    auto popup = geode::ui::createQuickPopup(
        "Settings",
        "Settings panel content would go here",
        "Close",
        "Save",
        [this](FLAlertLayer* alert, bool btn2) {
            if (btn2) {
                saveSettings();
            }
            m_popup = nullptr;
        },
        true
    );

    m_popup = popup;
}

void gdautobot::bot_ui::SettingsPanel::createTabs() {
    // Tab creation would go here for a full implementation
}

void gdautobot::bot_ui::SettingsPanel::createCategoryContent(Category cat) {
    // Category content creation would go here for a full implementation
}

void gdautobot::bot_ui::SettingsPanel::switchCategory(Category cat) {
    m_currentCategory = cat;
}

void gdautobot::bot_ui::SettingsPanel::createGeneralSettings() {
    // General settings creation would go here
}

void gdautobot::bot_ui::SettingsPanel::createSearchSettings() {
    // Search settings creation would go here
}

void gdautobot::bot_ui::SettingsPanel::createDifficultySettings() {
    // Difficulty settings creation would go here
}

void gdautobot::bot_ui::SettingsPanel::createExecutionSettings() {
    // Execution settings creation would go here
}

void gdautobot::bot_ui::SettingsPanel::createVisualizationSettings() {
    // Visualization settings creation would go here
}

void gdautobot::bot_ui::SettingsPanel::createAdvancedSettings() {
    // Advanced settings creation would go here
}

geode::ui::Toggler* gdautobot::bot_ui::SettingsPanel::createToggle(const std::string& label, bool& value, const std::string& description) {
    // Simplified toggle creation for Geode 6.x
    auto toggler = geode::ui::Toggler::create(
        [&value](bool newValue) { value = newValue; },
        value
    );
    return toggler;
}

geode::ui::SliderNode* gdautobot::bot_ui::SettingsPanel::createSlider(const std::string& label, float& value, float min, float max, float step, const std::string& format) {
    // Simplified slider creation for Geode 6.x
    auto slider = geode::ui::SliderNode::create(
        [&value](float newValue) { value = newValue; },
        min, max, step
    );
    slider->setValue(value);
    return slider;
}

CCMenuItemSpriteExtra* gdautobot::bot_ui::SettingsPanel::createDropdown(const std::string& label, int& value, const std::vector<std::string>& options) {
    // Simplified dropdown creation - would need a proper implementation
    return nullptr;
}

geode::ui::Button* gdautobot::bot_ui::SettingsPanel::createButton(const std::string& label, std::function<void()> callback) {
    return geode::ui::Button::createWithLabel(label, "bigFont.fnt", [callback](geode::ui::Button*) { callback(); });
}

geode::ui::TextInput* gdautobot::bot_ui::SettingsPanel::createTextInput(const std::string& label, std::string& value, const std::string& placeholder) {
    // Simplified text input creation - would need proper implementation
    return nullptr;
}

void gdautobot::bot_ui::SettingsPanel::onSettingChanged() {
    if (!m_popup) return;

    // Get mod settings and update
    auto mod = geode::Mod::get();
    if (!mod) return;

    // Update the setting
    // Note: In real implementation, this would use mod->setSettingValue(key, value)
    // For now, just notify bot UI
    // m_botUI->onSettingsChanged(mod->getSettings());
}

void gdautobot::bot_ui::SettingsPanel::onSave(cocos2d::CCObject* sender) {
    saveSettings();
    hide();
}

void gdautobot::bot_ui::SettingsPanel::onReset(cocos2d::CCObject* sender) {
    resetToDefaults();
}

void gdautobot::bot_ui::SettingsPanel::onClose(cocos2d::CCObject* sender) {
    hide();
}

void gdautobot::bot_ui::SettingsPanel::loadSettings() {
    auto mod = geode::Mod::get();
    if (!mod) return;

    // Load settings from mod config
    m_settings.enabled = mod->getSettingValue<bool>("enabled");
    m_settings.autoRestart = mod->getSettingValue<bool>("auto_restart");
    m_settings.maxRetries = mod->getSettingValue<int>("max_retries");
    m_settings.searchAlgorithm = static_cast<gdautobot::SearchAlgorithm>(mod->getSettingValue<int>("search_algorithm"));
    m_settings.maxSearchTime = mod->getSettingValue<float>("max_search_time");
    m_settings.beamWidth = mod->getSettingValue<int>("beam_width");
    m_settings.maxStates = mod->getSettingValue<int>("max_states");
    m_settings.useDedupe = mod->getSettingValue<bool>("use_dedupe");
    m_settings.useCapWaterfill = mod->getSettingValue<bool>("use_cap_waterfill");

    m_settings.difficultyWeights.clicks = mod->getSettingValue<float>("weight_clicks");
    m_settings.difficultyWeights.timing = mod->getSettingValue<float>("weight_timing");
    m_settings.difficultyWeights.precision = mod->getSettingValue<float>("weight_precision");
    m_settings.difficultyWeights.risk = mod->getSettingValue<float>("weight_risk");
    m_settings.difficultyWeights.consistency = mod->getSettingValue<float>("weight_consistency");
    m_settings.targetDifficulty = mod->getSettingValue<float>("target_difficulty");

    m_settings.timeScale = mod->getSettingValue<float>("time_scale");
    m_settings.syncPhysics = mod->getSettingValue<bool>("sync_physics");
    m_settings.maxDesyncTicks = mod->getSettingValue<int>("max_desync_ticks");
    m_settings.enableRecovery = mod->getSettingValue<bool>("enable_recovery");
    m_settings.maxRecoveries = mod->getSettingValue<int>("max_recoveries");

    m_settings.showTrajectory = mod->getSettingValue<bool>("show_trajectory");
    m_settings.showClickWindows = mod->getSettingValue<bool>("show_click_windows");
    m_settings.showDifficulty = mod->getSettingValue<bool>("show_difficulty");
    m_settings.showHazards = mod->getSettingValue<bool>("show_hazards");
    m_settings.showCheckpoints = mod->getSettingValue<bool>("show_checkpoints");
    m_settings.trajectoryAlpha = mod->getSettingValue<float>("trajectory_alpha");
    m_settings.ghostAlpha = mod->getSettingValue<float>("ghost_alpha");

    m_settings.debugMode = mod->getSettingValue<bool>("debug_mode");
    m_settings.logPhysics = mod->getSettingValue<bool>("log_physics");
    m_settings.logSearch = mod->getSettingValue<bool>("log_search");
    m_settings.logInputs = mod->getSettingValue<bool>("log_inputs");
    m_settings.physicsSubSteps = mod->getSettingValue<int>("physics_sub_steps");
    m_settings.deterministicMode = mod->getSettingValue<bool>("deterministic_mode");

    // Update UI if visible
    if (m_popup) {
        // Would need to update all UI elements here
    }
}

void gdautobot::bot_ui::SettingsPanel::saveSettings() {
    auto mod = geode::Mod::get();
    if (!mod) return;

    // Save settings to mod config
    mod->setSettingValue("enabled", m_settings.enabled);
    mod->setSettingValue("auto_restart", m_settings.autoRestart);
    mod->setSettingValue("max_retries", m_settings.maxRetries);
    mod->setSettingValue("search_algorithm", static_cast<int>(m_settings.searchAlgorithm));
    mod->setSettingValue("max_search_time", m_settings.maxSearchTime);
    mod->setSettingValue("beam_width", m_settings.beamWidth);
    mod->setSettingValue("max_states", m_settings.maxStates);
    mod->setSettingValue("use_dedupe", m_settings.useDedupe);
    mod->setSettingValue("use_cap_waterfill", m_settings.useCapWaterfill);

    mod->setSettingValue("weight_clicks", m_settings.difficultyWeights.clicks);
    mod->setSettingValue("weight_timing", m_settings.difficultyWeights.timing);
    mod->setSettingValue("weight_precision", m_settings.difficultyWeights.precision);
    mod->setSettingValue("weight_risk", m_settings.difficultyWeights.risk);
    mod->setSettingValue("weight_consistency", m_settings.difficultyWeights.consistency);
    mod->setSettingValue("target_difficulty", m_settings.targetDifficulty);

    mod->setSettingValue("time_scale", m_settings.timeScale);
    mod->setSettingValue("sync_physics", m_settings.syncPhysics);
    mod->setSettingValue("max_desync_ticks", m_settings.maxDesyncTicks);
    mod->setSettingValue("enable_recovery", m_settings.enableRecovery);
    mod->setSettingValue("max_recoveries", m_settings.maxRecoveries);

    mod->setSettingValue("show_trajectory", m_settings.showTrajectory);
    mod->setSettingValue("show_click_windows", m_settings.showClickWindows);
    mod->setSettingValue("show_difficulty", m_settings.showDifficulty);
    mod->setSettingValue("show_hazards", m_settings.showHazards);
    mod->setSettingValue("show_checkpoints", m_settings.showCheckpoints);
    mod->setSettingValue("trajectory_alpha", m_settings.trajectoryAlpha);
    mod->setSettingValue("ghost_alpha", m_settings.ghostAlpha);

    mod->setSettingValue("debug_mode", m_settings.debugMode);
    mod->setSettingValue("log_physics", m_settings.logPhysics);
    mod->setSettingValue("log_search", m_settings.logSearch);
    mod->setSettingValue("log_inputs", m_settings.logInputs);
    mod->setSettingValue("physics_sub_steps", m_settings.physicsSubSteps);
    mod->setSettingValue("deterministic_mode", m_settings.deterministicMode);

    if (m_onSettingsChanged) m_onSettingsChanged();
}

void gdautobot::bot_ui::SettingsPanel::resetToDefaults() {
    m_settings = Settings{};
    if (m_popup) {
        m_popup->removeFromParent();
        m_popup = nullptr;
    }
    createPopup();
}

// SettingsManager implementation
gdautobot::bot_ui::SettingsManager& gdautobot::bot_ui::SettingsManager::getInstance() {
    static gdautobot::bot_ui::SettingsManager instance;
    return instance;
}

void gdautobot::bot_ui::SettingsManager::registerSettings(geode::Mod* mod) {
    m_mod = mod;
}

template<typename T>
T gdautobot::bot_ui::SettingsManager::getSetting(const std::string& key, T defaultValue) const {
    if (!m_mod) return defaultValue;
    return m_mod->getSettingValue<T>(key, defaultValue);
}

template<typename T>
void gdautobot::bot_ui::SettingsManager::setSetting(const std::string& key, T value) {
    if (!m_mod) return;
    m_mod->setSettingValue(key, value);
}

// Explicit template instantiations
template int gdautobot::bot_ui::SettingsManager::getSetting<int>(const std::string&, int) const;
template float gdautobot::bot_ui::SettingsManager::getSetting<float>(const std::string&, float) const;
template bool gdautobot::bot_ui::SettingsManager::getSetting<bool>(const std::string&, bool) const;
template std::string gdautobot::bot_ui::SettingsManager::getSetting<std::string>(const std::string&, std::string) const;

template void gdautobot::bot_ui::SettingsManager::setSetting<int>(const std::string&, int);
template void gdautobot::bot_ui::SettingsManager::setSetting<float>(const std::string&, float);
template void gdautobot::bot_ui::SettingsManager::setSetting<bool>(const std::string&, bool);
template void gdautobot::bot_ui::SettingsManager::setSetting<std::string>(const std::string&, std::string);

// Settings validation
namespace gdautobot {
namespace bot_ui {
namespace settings_validator {

bool validateSettings(const SettingsPanel::Settings& settings) {
    if (settings.maxRetries < 0) return false;
    if (settings.maxSearchTime <= 0) return false;
    if (settings.beamWidth <= 0) return false;
    if (settings.maxStates <= 0) return false;
    if (settings.targetDifficulty < 0.0f || settings.targetDifficulty > 1.0f) return false;
    if (settings.timeScale <= 0.0f) return false;
    if (settings.maxDesyncTicks < 0) return false;
    if (settings.maxRecoveries < 0) return false;
    if (settings.trajectoryAlpha < 0.0f || settings.trajectoryAlpha > 1.0f) return false;
    if (settings.ghostAlpha < 0.0f || settings.ghostAlpha > 1.0f) return false;
    if (settings.physicsSubSteps <= 0) return false;
    return true;
}

std::string getValidationError(const SettingsPanel::Settings& settings) {
    if (settings.maxRetries < 0) return "Max retries must be non-negative";
    if (settings.maxSearchTime <= 0) return "Max search time must be positive";
    if (settings.beamWidth <= 0) return "Beam width must be positive";
    if (settings.maxStates <= 0) return "Max states must be positive";
    if (settings.targetDifficulty < 0.0f || settings.targetDifficulty > 1.0f) return "Target difficulty must be between 0 and 1";
    if (settings.timeScale <= 0.0f) return "Time scale must be positive";
    if (settings.maxDesyncTicks < 0) return "Max desync ticks must be non-negative";
    if (settings.maxRecoveries < 0) return "Max recoveries must be non-negative";
    if (settings.trajectoryAlpha < 0.0f || settings.trajectoryAlpha > 1.0f) return "Trajectory alpha must be between 0 and 1";
    if (settings.ghostAlpha < 0.0f || settings.ghostAlpha > 1.0f) return "Ghost alpha must be between 0 and 1";
    if (settings.physicsSubSteps <= 0) return "Physics sub-steps must be positive";
    return "";
}

void clampSettings(SettingsPanel::Settings& settings) {
    settings.maxRetries = std::max(0, settings.maxRetries);
    settings.maxSearchTime = std::max(0.1f, settings.maxSearchTime);
    settings.beamWidth = std::max(1, settings.beamWidth);
    settings.maxStates = std::max(1, settings.maxStates);
    settings.targetDifficulty = std::clamp(settings.targetDifficulty, 0.0f, 1.0f);
    settings.timeScale = std::max(0.01f, settings.timeScale);
    settings.maxDesyncTicks = std::max(0, settings.maxDesyncTicks);
    settings.maxRecoveries = std::max(0, settings.maxRecoveries);
    settings.trajectoryAlpha = std::clamp(settings.trajectoryAlpha, 0.0f, 1.0f);
    settings.ghostAlpha = std::clamp(settings.ghostAlpha, 0.0f, 1.0f);
    settings.physicsSubSteps = std::max(1, settings.physicsSubSteps);
}

} // namespace settings_validator
} // namespace bot_ui
} // namespace gdautobot