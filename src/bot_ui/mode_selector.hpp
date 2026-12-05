#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>

#include "gameplay_executor/gameplay_executor.hpp"

// Forward declare GD types
class PauseLayer;

namespace gdautobot {

namespace bot_ui {

// Mode selector UI component

class ModeSelector {
public:
    ModeSelector();
    ~ModeSelector();

    // Create and show selector popup
    void show(const std::function<void(gameplay_executor::ExecutionMode)>& onSelect);

    // Hide selector
    void hide();

    // Set current mode (for display)
    void setCurrentMode(gameplay_executor::ExecutionMode mode);

    // Get current mode
    gameplay_executor::ExecutionMode getCurrentMode() const { return m_currentMode; }

    // Check if visible
    bool isVisible() const { return m_popup != nullptr; }

private:
    gameplay_executor::ExecutionMode m_currentMode = gameplay_executor::ExecutionMode::Auto;
    geode::Popup* m_popup = nullptr;
    std::function<void(gameplay_executor::ExecutionMode)> m_onSelect;

    // Mode buttons
    struct ModeButton {
        gameplay_executor::ExecutionMode mode;
        CCMenuItemSpriteExtra* button = nullptr;
        geode::Label* label = nullptr;
        cocos2d::CCSprite* icon = nullptr;
        bool selected = false;
    };
    std::vector<ModeButton> m_modeButtons;

    void createPopup();
    void createModeButton(ModeButton& btn, const std::string& name, const std::string& description, int index);
    void onModeSelected(gameplay_executor::ExecutionMode mode);
    void updateSelection();
    void onClose(cocos2d::CCObject* sender);

    // Mode metadata
    struct ModeInfo {
        gameplay_executor::ExecutionMode mode;
        const char* name;
        const char* description;
        const char* icon;
    };

    static const std::vector<ModeInfo> MODE_INFOS;
};

// In-game mode toggle (for pause menu)
class InGameModeToggle {
public:
    InGameModeToggle();
    ~InGameModeToggle();

    void initialize(PauseLayer* pauseLayer);
    void setMode(gameplay_executor::ExecutionMode mode);
    void setCallback(std::function<void(gameplay_executor::ExecutionMode)> callback);
    void setEnabled(bool enabled);

private:
    PauseLayer* m_pauseLayer = nullptr;
    cocos2d::CCMenu* m_menu = nullptr;
    std::vector<geode::ui::Toggler*> m_toggles;
    gameplay_executor::ExecutionMode m_currentMode = gameplay_executor::ExecutionMode::Auto;
    std::function<void(gameplay_executor::ExecutionMode)> m_callback;
    bool m_enabled = true;

    void createToggles();
    void onToggle(cocos2d::CCObject* sender);
    void updateToggles();
};

} // namespace bot_ui

} // namespace gdautobot