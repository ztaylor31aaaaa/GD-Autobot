#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/ui/Label.hpp>

#include "gameplay_executor/gameplay_executor.hpp"

// Forward declare GD types
class MenuLayer;
class CCMenuItemSpriteExtra;

namespace gdautobot {

namespace bot_ui {

// Main menu button for accessing bot UI

class MainButton {
public:
    MainButton();
    ~MainButton();

    // Initialize button in menu layer
    void initialize(MenuLayer* menuLayer);

    // Show/hide button
    void show();
    void hide();
    void setVisible(bool visible);

    // Set callback for button click
    void setCallback(std::function<void()> callback) { m_callback = callback; }

    // Update button state (running/stopped)
    void setRunning(bool running);
    void setMode(gameplay_executor::ExecutionMode mode);

    // Get button node for positioning
    CCMenuItemSpriteExtra* getNode() const { return m_button; }

    // Check if button exists
    bool exists() const { return m_button != nullptr; }

private:
    CCMenuItemSpriteExtra* m_button = nullptr;
    cocos2d::CCSprite* m_buttonSprite = nullptr;
    ::geode::Label* m_label = nullptr;
    std::function<void()> m_callback;
    bool m_running = false;
    gameplay_executor::ExecutionMode m_mode = gameplay_executor::ExecutionMode::Auto;

    // Sprites for different states
    cocos2d::CCSprite* m_playSprite = nullptr;
    cocos2d::CCSprite* m_stopSprite = nullptr;
    cocos2d::CCSprite* m_pauseSprite = nullptr;

    // Animation
    cocos2d::CCAction* m_pulseAction = nullptr;

    void createButton();
    void updateAppearance();
    void onButtonClick(cocos2d::CCObject* sender);
    void startPulseAnimation();
    void stopPulseAnimation();
};

// Menu layer hook for adding main button
class MainButtonHook {
public:
    static void install();
    static void uninstall();
    static MainButtonHook& getInstance();

    MainButton* getButton() { return &m_button; }

private:
    MainButtonHook() = default;
    MainButton m_button;

    static bool init_Hook(MenuLayer* self);
    static void onPlayLayer(MenuLayer* self, cocos2d::CCObject* sender);
};

} // namespace bot_ui

} // namespace gdautobot