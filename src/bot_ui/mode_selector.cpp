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
#include <Geode/ui/Popup.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "mode_selector.hpp"
#include "bot_ui.hpp"



// ModeSelector implementation
gdautobot::bot_ui::ModeSelector::ModeSelector()
    : m_popup(nullptr)
    , m_onSelect(nullptr)
    , m_currentMode(gdautobot::gameplay_executor::ExecutionMode::Auto) {}

gdautobot::bot_ui::ModeSelector::~ModeSelector() = default;

void gdautobot::bot_ui::ModeSelector::show(const std::function<void(gdautobot::gameplay_executor::ExecutionMode)>& onSelect) {
    m_onSelect = onSelect;
    createPopup();
}

void gdautobot::bot_ui::ModeSelector::hide() {
    if (m_popup) {
        m_popup->removeFromParent();
        m_popup = nullptr;
    }
}

void gdautobot::bot_ui::ModeSelector::setCurrentMode(gdautobot::gameplay_executor::ExecutionMode mode) {
    m_currentMode = mode;
    updateSelection();
}

gdautobot::gameplay_executor::ExecutionMode gdautobot::bot_ui::ModeSelector::getCurrentMode() const {
    return m_currentMode;
}

bool gdautobot::bot_ui::ModeSelector::isVisible() const {
    return m_popup != nullptr;
}

void gdautobot::bot_ui::ModeSelector::createPopup() {
    // Use FLAlertLayer's createQuickPopup for a simple modal dialog
    auto popup = geode::ui::createQuickPopup(
        "Select Mode",
        "Choose the execution mode:",
        "Cancel",
        "OK",
        [this](FLAlertLayer* alert, bool btn2) {
            if (btn2 && m_onSelect) {
                m_onSelect(m_currentMode);
            }
            m_popup = nullptr;
        },
        true
    );

    m_popup = popup;
    // Note: For a full mode selector with multiple buttons, a custom Popup subclass would be needed.
    // This is a simplified version using the quick popup.
}

void gdautobot::bot_ui::ModeSelector::createModeButton(ModeButton& btn, const std::string& name, const std::string& description, int index) {
    btn.mode = MODE_INFOS[index].mode;

    btn.button = cocos2d::CCMenuItemSpriteExtra::create(
        geode::ui::Button::createWithLabel(name, "bigFont.fnt",
            [this, mode = btn.mode](geode::ui::Button*) { onModeSelected(mode); }),
        this,
        nullptr
    );
    btn.button->setScale(0.8f);

    btn.label = geode::ui::Label::create(name, "bigFont.fnt");
    btn.label->setScale(0.5f);
    btn.label->setPosition({0, -25});

    if (m_popup) {
        m_popup->addChild(btn.button);
        btn.button->addChild(btn.label);
    }
}

void gdautobot::bot_ui::ModeSelector::onModeSelected(gdautobot::gameplay_executor::ExecutionMode mode) {
    m_currentMode = mode;
    updateSelection();
    if (m_onSelect) {
        m_onSelect(mode);
    }
    hide();
}

void gdautobot::bot_ui::ModeSelector::updateSelection() {
    for (auto& btn : m_modeButtons) {
        btn.selected = (btn.mode == m_currentMode);
        if (btn.button) {
            btn.button->setColor(btn.selected ? ccYELLOW : ccWHITE);
        }
    }
}

void gdautobot::bot_ui::ModeSelector::onClose(cocos2d::CCObject* sender) {
    hide();
}

const std::vector<gdautobot::bot_ui::ModeSelector::ModeInfo> gdautobot::bot_ui::ModeSelector::MODE_INFOS = {
    {gdautobot::gameplay_executor::ExecutionMode::Auto, "Auto", "Fully automatic: solve and execute", "GJ_autoBtn_001.png"},
    {gdautobot::gameplay_executor::ExecutionMode::Manual, "Manual", "Manual play with bot assistance", "GJ_manualBtn_001.png"},
    {gdautobot::gameplay_executor::ExecutionMode::Learn, "Learn", "Record inputs for training", "GJ_learnBtn_001.png"},
    {gdautobot::gameplay_executor::ExecutionMode::Replay, "Replay", "Play back recorded inputs", "GJ_replayBtn_001.png"}
};