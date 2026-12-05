// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <memory>

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Slider.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/binding/FLAlertLayer.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "difficulty_display.hpp"
#include "bot_ui.hpp"


// DifficultyDisplay implementation
gdautobot::bot_ui::DifficultyDisplay::DifficultyDisplay()
    : m_popup(nullptr)
    , m_selectedRoute(nullptr)
    , m_summaryList(nullptr)
    , m_detailPanel(nullptr)
    , m_onWeightsChange(nullptr) {
    for (int i = 0; i < 5; ++i) {
        m_weightSliders[i] = nullptr;
        m_weightLabels[i] = nullptr;
    }
}

gdautobot::bot_ui::DifficultyDisplay::~DifficultyDisplay() = default;

void gdautobot::bot_ui::DifficultyDisplay::show(const std::vector<gdautobot::ScoredRoute>& routes) {
    m_routes = routes;
    createPopup();
    if (m_popup) {
        updateSummaryList();
        if (!m_routes.empty()) {
            setSelectedRoute(&m_routes[0]);
        }
    }
}

void gdautobot::bot_ui::DifficultyDisplay::hide() {
    if (m_popup) {
        m_popup->removeFromParent();
        m_popup = nullptr;
    }
}

void gdautobot::bot_ui::DifficultyDisplay::updateRoutes(const std::vector<gdautobot::ScoredRoute>& routes) {
    m_routes = routes;
    if (isVisible()) {
        updateSummaryList();
    }
}

void gdautobot::bot_ui::DifficultyDisplay::setSelectedRoute(const gdautobot::ScoredRoute* route) {
    m_selectedRoute = route;
    if (isVisible()) {
        updateDetailPanel();
    }
}

void gdautobot::bot_ui::DifficultyDisplay::createPopup() {
    // Use FLAlertLayer's createQuickPopup for a simple modal dialog
    // Note: For a full difficulty display with scroll layer, a custom Popup subclass would be needed.
    // This is a simplified version using the quick popup.
    auto popup = geode::ui::createQuickPopup(
        "Difficulty Analysis",
        "Route analysis content would go here",
        "Close",
        "OK",
        [this](FLAlertLayer* alert, bool btn2) {
            m_popup = nullptr;
        },
        true
    );

    m_popup = popup;
    // createQuickPopup shows the popup immediately, no need to call show()
    // Note: In a full implementation, you'd create a custom Popup subclass with:
    // - ScrollLayer for route list
    // - Detail panel with difficulty metrics
    // - Weight sliders
}

void gdautobot::bot_ui::DifficultyDisplay::createSummaryList() {
    // Placeholder for summary list creation in custom Popup subclass
}

void gdautobot::bot_ui::DifficultyDisplay::createDetailPanel() {
    // Placeholder for detail panel creation in custom Popup subclass
}

void gdautobot::bot_ui::DifficultyDisplay::createWeightControls() {
    // Placeholder for weight controls in custom Popup subclass
}

void gdautobot::bot_ui::DifficultyDisplay::updateSummaryList() {
    // Placeholder
}

void gdautobot::bot_ui::DifficultyDisplay::updateDetailPanel() {
    // Placeholder
}

void gdautobot::bot_ui::DifficultyDisplay::onRouteSelected(cocos2d::CCObject* sender) {
    auto btn = static_cast<cocos2d::CCMenuItemSpriteExtra*>(sender);
    int index = btn->getTag();
    if (index >= 0 && index < static_cast<int>(m_routes.size())) {
        setSelectedRoute(&m_routes[index]);
    }
}

void gdautobot::bot_ui::DifficultyDisplay::onWeightChanged(float value, int weightIndex) {
    if (m_onWeightsChange) {
        m_onWeightsChange(m_currentWeights);
    }
}

void gdautobot::bot_ui::DifficultyDisplay::onClose(cocos2d::CCObject* sender) {
    hide();
}

std::string gdautobot::bot_ui::DifficultyDisplay::formatMetric(float value, const std::string& unit) const {
    return std::to_string(value).substr(0, 5) + unit;
}

cocos2d::ccColor3B gdautobot::bot_ui::DifficultyDisplay::getRatingColor(const std::string& rating) const {
    if (rating == "Easy" || rating == "Auto") return {0, 255, 0};
    if (rating == "Normal") return {0, 255, 255};
    if (rating == "Hard") return {255, 255, 0};
    if (rating == "Harder") return {255, 165, 0};
    if (rating == "Insane") return {255, 0, 255};
    if (rating == "Demon") return {255, 0, 0};
    return {255, 255, 255};
}

void gdautobot::bot_ui::DifficultyDisplay::drawRadarChart(
    cocos2d::CCDrawNode* node,
    const cocos2d::CCPoint& center,
    float radius,
    const gdautobot::RouteDifficulty& metrics,
    const cocos2d::ccColor4F& color
) {
    // Placeholder for radar chart drawing
}

void gdautobot::bot_ui::DifficultyDisplay::drawBarChart(
    cocos2d::CCDrawNode* node,
    const cocos2d::CCRect& rect,
    const gdautobot::RouteDifficulty& metrics,
    const cocos2d::ccColor4F& color
) {
    // Placeholder for bar chart drawing
}

void gdautobot::bot_ui::DifficultyDisplay::drawHistoryGraph(
    cocos2d::CCDrawNode* node,
    const cocos2d::CCRect& rect,
    const std::vector<float>& history,
    const cocos2d::ccColor4F& color
) {
    // Placeholder for history graph drawing
}

// InGameDifficultyIndicator implementation
gdautobot::bot_ui::InGameDifficultyIndicator::InGameDifficultyIndicator()
    : m_parent(nullptr)
    , m_container(nullptr)
    , m_ratingLabel(nullptr)
    , m_scoreLabel(nullptr)
    , m_clicksLabel(nullptr)
    , m_timingLabel(nullptr)
    , m_ratingIcon(nullptr)
    , m_visible(false) {}

gdautobot::bot_ui::InGameDifficultyIndicator::~InGameDifficultyIndicator() = default;

void gdautobot::bot_ui::InGameDifficultyIndicator::initialize(cocos2d::CCLayer* parentLayer) {
    m_parent = parentLayer;
    createIndicator();
}

void gdautobot::bot_ui::InGameDifficultyIndicator::createIndicator() {
    if (!m_parent) return;

    m_container = cocos2d::CCLayer::create();
    m_parent->addChild(m_container, 50);

    auto bg = cocos2d::CCLayerColor::create({0, 0, 0, 150}, 180, 100);
    bg->setPosition({10, 10});
    m_container->addChild(bg);

    m_ratingIcon = cocos2d::CCSprite::create("GJ_difficultyIcon_001.png");
    m_ratingIcon->setPosition({30, 60});
    m_ratingIcon->setScale(0.5f);
    m_container->addChild(m_ratingIcon);

    m_ratingLabel = cocos2d::CCLabelBMFont::create("Auto", "bigFont.fnt");
    m_ratingLabel->setScale(0.4f);
    m_ratingLabel->setAnchorPoint({0, 0.5f});
    m_ratingLabel->setPosition({60, 70});
    m_container->addChild(m_ratingLabel);

    m_scoreLabel = cocos2d::CCLabelBMFont::create("Score: 0%", "chatFont.fnt");
    m_scoreLabel->setScale(0.35f);
    m_scoreLabel->setAnchorPoint({0, 0.5f});
    m_scoreLabel->setPosition({60, 50});
    m_container->addChild(m_scoreLabel);

    m_clicksLabel = cocos2d::CCLabelBMFont::create("Clicks: 0", "chatFont.fnt");
    m_clicksLabel->setScale(0.35f);
    m_clicksLabel->setAnchorPoint({0, 0.5f});
    m_clicksLabel->setPosition({60, 30});
    m_container->addChild(m_clicksLabel);

    m_timingLabel = cocos2d::CCLabelBMFont::create("Timing: 0ms", "chatFont.fnt");
    m_timingLabel->setScale(0.35f);
    m_timingLabel->setAnchorPoint({0, 0.5f});
    m_timingLabel->setPosition({60, 10});
    m_container->addChild(m_timingLabel);

    m_container->setVisible(false);
}

void gdautobot::bot_ui::InGameDifficultyIndicator::setDifficulty(float score, const std::string& rating) {
    if (m_scoreLabel) m_scoreLabel->setString(("Score: " + std::to_string(static_cast<int>(score * 100)) + "%").c_str());
    if (m_ratingLabel) m_ratingLabel->setString(rating.c_str());
    updateDisplay();
}

void gdautobot::bot_ui::InGameDifficultyIndicator::setClickCount(int clicks) {
    if (m_clicksLabel) m_clicksLabel->setString(("Clicks: " + std::to_string(clicks)).c_str());
}

void gdautobot::bot_ui::InGameDifficultyIndicator::setTimingWindow(float avgWindow, float minWindow) {
    if (m_timingLabel) m_timingLabel->setString(("Timing: " + std::to_string(avgWindow).substr(0, 5) + "ms").c_str());
}

void gdautobot::bot_ui::InGameDifficultyIndicator::show() {
    if (m_container) m_container->setVisible(true);
    m_visible = true;
}

void gdautobot::bot_ui::InGameDifficultyIndicator::hide() {
    if (m_container) m_container->setVisible(false);
    m_visible = false;
}

void gdautobot::bot_ui::InGameDifficultyIndicator::setPosition(const cocos2d::CCPoint& pos) {
    if (m_container) m_container->setPosition(pos);
}

void gdautobot::bot_ui::InGameDifficultyIndicator::updateDisplay() {
    // Update visual state based on difficulty
}