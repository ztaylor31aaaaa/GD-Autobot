// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <memory>

#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/binding/MenuLayer.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "main_button.hpp"
#include "bot_ui.hpp"



// MainButton implementation
gdautobot::bot_ui::MainButton::MainButton()
    : m_button(nullptr)
    , m_label(nullptr)
    , m_botUI(nullptr)
    , m_isRunning(false) {}

gdautobot::bot_ui::MainButton::~MainButton() = default;

void gdautobot::bot_ui::MainButton::initialize(gdautobot::bot_ui::BotUI* botUI) {
    m_botUI = botUI;

    // Create the main button - Geode 6.x Button::create(text, font, callback)
    m_button = geode::ui::Button::create("AutoBot", "bigFont.fnt",
                              [this](geode::ui::Button*) { onClick(); });
    m_button->setScale(0.8f);
    m_button->setID("gd-autobot-main-button"_spr);

    // Create label - Geode 6.x Label::create(text, font)
    m_label = geode::ui::Label::create("START", "bigFont.fnt");
    m_label->setScale(0.6f);
    m_label->setPosition(m_button->getContentSize() / 2);
    m_button->addChild(m_label);
}

void gdautobot::bot_ui::MainButton::show() {
    if (m_button && m_button->getParent()) return;

    // Add to main menu or pause layer
    if (auto menu = gdautobot::MenuLayer::get()) {
        menu->addChild(m_button);
        positionButton();
    }
}

void gdautobot::bot_ui::MainButton::hide() {
    if (m_button) {
        m_button->removeFromParent();
    }
}

void gdautobot::bot_ui::MainButton::update(float dt) {
    if (!m_button || !m_botUI) return;

    // Update button state based on executor
    if (auto executor = m_botUI->getExecutor()) {
        auto state = executor->getState();
        bool wasRunning = m_isRunning;
        m_isRunning = (state == gdautobot::gameplay_executor::BotState::Running || state == gdautobot::gameplay_executor::BotState::Replaying);

        if (m_isRunning != wasRunning) {
            updateButtonText();
        }

        // Update progress
        if (m_isRunning) {
            float progress = executor->getProgress();
            // Could show progress on button
        }
    }
}

void gdautobot::bot_ui::MainButton::onClick() {
    if (!m_botUI) return;

    if (m_isRunning) {
        // Stop the bot
        if (auto executor = m_botUI->getExecutor()) {
            executor->stop();
        }
    } else {
        // Start the bot
        m_botUI->onSearchRequested();
    }
}

void gdautobot::bot_ui::MainButton::updateButtonText() {
    if (!m_label) return;

    if (m_isRunning) {
        m_label->setString("STOP");
    } else {
        m_label->setString("START");
    }
}

void gdautobot::bot_ui::MainButton::positionButton() {
    if (!m_button) return;

    // Position in top-right area of menu
    auto winSize = cocos2d::CCDirector::sharedDirector()->getWinSize();
    m_button->setPosition(winSize.width - 80, winSize.height - 80);
}

cocos2d::CCNode* gdautobot::bot_ui::MainButton::getNode() {
    return m_button;
}