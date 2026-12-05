// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <memory>
#include <algorithm>

#include <Geode/ui/ProgressBar.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "progress_tracker.hpp"
#include "bot_ui.hpp"



// ProgressTracker implementation
gdautobot::bot_ui::ProgressTracker::ProgressTracker()
    : m_overlayLayer(nullptr)
    , m_progressBar(nullptr)
    , m_progressLabel(nullptr)
    , m_attemptLabel(nullptr)
    , m_stateLabel(nullptr)
    , m_statsLabel(nullptr)
    , m_levelLabel(nullptr)
    , m_stopButton(nullptr)
    , m_pauseButton(nullptr)
    , m_retryButton(nullptr)
    , m_detailPopup(nullptr)
    , m_visible(false)
    , m_progress(0.0f)
    , m_currentAttempt(0)
    , m_totalAttempts(0)
    , m_bestProgress(0.0f)
    , m_state(gdautobot::gameplay_executor::BotState::Stopped) {}

gdautobot::bot_ui::ProgressTracker::~ProgressTracker() = default;

void gdautobot::bot_ui::ProgressTracker::show() {
    if (m_visible) return;
    m_visible = true;
    createOverlay();
}

void gdautobot::bot_ui::ProgressTracker::hide() {
    if (!m_visible) return;
    m_visible = false;
    if (m_overlayLayer) {
        m_overlayLayer->removeFromParent();
        m_overlayLayer = nullptr;
    }
}

void gdautobot::bot_ui::ProgressTracker::setProgress(float progress) {
    m_progress = std::clamp(progress, 0.0f, 1.0f);
    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::setAttempt(int current, int total) {
    m_currentAttempt = current;
    m_totalAttempts = total;
    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::setBestProgress(float progress) {
    m_bestProgress = std::clamp(progress, 0.0f, 1.0f);
    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::setState(gdautobot::gameplay_executor::BotState state) {
    m_state = state;
    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::updateStats(const gdautobot::gameplay_executor::ExecutionStats& stats) {
    m_stats = stats;
    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::setLevelInfo(const std::string& levelName, int levelId, const std::string& creator) {
    m_levelName = levelName;
    m_levelId = levelId;
    m_creator = creator;
    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::createOverlay() {
    m_overlayLayer = cocos2d::CCLayer::create();
    cocos2d::CCDirector::sharedDirector()->getRunningScene()->addChild(m_overlayLayer, 200);

    auto winSize = cocos2d::CCDirector::sharedDirector()->getWinSize();
    float width = 200;
    float height = 150;
    float x = winSize.width - width - 10;
    float y = winSize.height - height - 10;

    // Background
    auto bg = cocos2d::CCLayerColor::create({0, 0, 0, 180}, width, height);
    bg->setPosition({x, y});
    m_overlayLayer->addChild(bg);

    // Progress bar
    m_progressBar = cocos2d::CCProgressTimer::create(cocos2d::CCSprite::create("GJ_progressBar_001.png"));
    m_progressBar->setType(cocos2d::CCProgressTimerType::kCCProgressTimerTypeBar);
    m_progressBar->setMidpoint({0, 0.5f});
    m_progressBar->setBarChangeRate({1, 0});
    m_progressBar->setPosition({x + width / 2, y + height - 20});
    m_progressBar->setScale(0.8f);
    m_overlayLayer->addChild(m_progressBar);

    // Labels
    m_progressLabel = geode::ui::Label::create("0%", "bigFont.fnt");
    m_progressLabel->setScale(0.5f);
    m_progressLabel->setPosition({x + width / 2, y + height - 40});
    m_overlayLayer->addChild(m_progressLabel);

    m_attemptLabel = geode::ui::Label::create("Attempt: 0/0", "chatFont.fnt");
    m_attemptLabel->setScale(0.5f);
    m_attemptLabel->setAnchorPoint({0, 0.5f});
    m_attemptLabel->setPosition({x + 10, y + height - 60});
    m_overlayLayer->addChild(m_attemptLabel);

    m_stateLabel = geode::ui::Label::create("State: Stopped", "chatFont.fnt");
    m_stateLabel->setScale(0.5f);
    m_stateLabel->setAnchorPoint({0, 0.5f});
    m_stateLabel->setPosition({x + 10, y + height - 80});
    m_overlayLayer->addChild(m_stateLabel);

    // Buttons
    auto menu = cocos2d::CCMenu::create();
    menu->setPosition({0, 0});
    m_overlayLayer->addChild(menu);

    m_stopButton = cocos2d::CCMenuItemSpriteExtra::create(
        geode::ui::Button::createWithLabel("Stop", "goldFont.fnt",
            [this](geode::ui::Button*) { if (m_onStop) m_onStop(); }),
        this,
        nullptr
    );
    m_stopButton->setPosition({x + width / 2 - 60, y + 15});
    menu->addChild(m_stopButton);

    m_pauseButton = cocos2d::CCMenuItemSpriteExtra::create(
        geode::ui::Button::createWithLabel("Pause", "goldFont.fnt",
            [this](geode::ui::Button*) { if (m_onPause) m_onPause(); }),
        this,
        nullptr
    );
    m_pauseButton->setPosition({x + width / 2, y + 15});
    menu->addChild(m_pauseButton);

    m_retryButton = cocos2d::CCMenuItemSpriteExtra::create(
        geode::ui::Button::createWithLabel("Retry", "goldFont.fnt",
            [this](geode::ui::Button*) { if (m_onRetry) m_onRetry(); }),
        this,
        nullptr
    );
    m_retryButton->setPosition({x + width / 2 + 60, y + 15});
    menu->addChild(m_retryButton);

    updateOverlay();
}

void gdautobot::bot_ui::ProgressTracker::updateOverlay() {
    if (!m_overlayLayer) return;

    if (m_progressBar) m_progressBar->setPercentage(m_progress * 100);
    if (m_progressLabel) m_progressLabel->setString((std::to_string(static_cast<int>(m_progress * 100)) + "%").c_str());
    if (m_attemptLabel) m_attemptLabel->setString(("Attempt: " + std::to_string(m_currentAttempt) + "/" + std::to_string(m_totalAttempts)).c_str());
    if (m_stateLabel) m_stateLabel->setString(("State: " + getStateString(m_state)).c_str());
}

std::string gdautobot::bot_ui::ProgressTracker::formatTime(float seconds) const {
    int mins = static_cast<int>(seconds) / 60;
    int secs = static_cast<int>(seconds) % 60;
    return std::to_string(mins) + ":" + (secs < 10 ? "0" : "") + std::to_string(secs);
}

std::string gdautobot::bot_ui::ProgressTracker::getStateString(gdautobot::gameplay_executor::BotState state) const {
    switch (state) {
        case gdautobot::gameplay_executor::BotState::Stopped: return "Stopped";
        case gdautobot::gameplay_executor::BotState::Analyzing: return "Analyzing";
        case gdautobot::gameplay_executor::BotState::Searching: return "Searching";
        case gdautobot::gameplay_executor::BotState::Executing: return "Executing";
        case gdautobot::gameplay_executor::BotState::Paused: return "Paused";
        case gdautobot::gameplay_executor::BotState::Recovering: return "Recovering";
        case gdautobot::gameplay_executor::BotState::Failed: return "Failed";
        default: return "Unknown";
    }
}

// InGameProgressBar implementation
gdautobot::bot_ui::InGameProgressBar::InGameProgressBar()
    : m_parent(nullptr)
    , m_bar(nullptr)
    , m_background(nullptr)
    , m_label(nullptr)
    , m_visible(false)
    , m_state(gdautobot::gameplay_executor::BotState::Stopped) {}

gdautobot::bot_ui::InGameProgressBar::~InGameProgressBar() = default;

void gdautobot::bot_ui::InGameProgressBar::initialize(cocos2d::CCLayer* parentLayer) {
    m_parent = parentLayer;
    createBar();
}

void gdautobot::bot_ui::InGameProgressBar::setProgress(float progress) {
    if (m_bar) m_bar->setPercentage(std::clamp(progress, 0.0f, 1.0f) * 100);
}

void gdautobot::bot_ui::InGameProgressBar::setState(gdautobot::gameplay_executor::BotState state) {
    m_state = state;
    updateAppearance();
}

void gdautobot::bot_ui::InGameProgressBar::show() {
    if (m_background) m_background->setVisible(true);
    if (m_bar) m_bar->setVisible(true);
    if (m_label) m_label->setVisible(true);
    m_visible = true;
}

void gdautobot::bot_ui::InGameProgressBar::hide() {
    if (m_background) m_background->setVisible(false);
    if (m_bar) m_bar->setVisible(false);
    if (m_label) m_label->setVisible(false);
    m_visible = false;
}

void gdautobot::bot_ui::InGameProgressBar::setPosition(const cocos2d::CCPoint& pos) {
    if (m_background) m_background->setPosition(pos);
    if (m_bar) m_bar->setPosition(pos);
    if (m_label) m_label->setPosition(pos);
}

void gdautobot::bot_ui::InGameProgressBar::setSize(float width, float height) {
    // Resize logic
}

void gdautobot::bot_ui::InGameProgressBar::createBar() {
    if (!m_parent) return;

    m_background = cocos2d::CCSprite::create("GJ_progressBarBG_001.png");
    m_bar = cocos2d::CCProgressTimer::create(cocos2d::CCSprite::create("GJ_progressBar_001.png"));
    m_bar->setType(cocos2d::CCProgressTimerType::kCCProgressTimerTypeBar);
    m_bar->setMidpoint({0, 0.5f});
    m_bar->setBarChangeRate({1, 0});
    m_bar->setPercentage(0);

    m_label = geode::ui::Label::create("0%", "chatFont.fnt");
    m_label->setScale(0.5f);

    m_parent->addChild(m_background);
    m_parent->addChild(m_bar);
    m_parent->addChild(m_label);

    updateAppearance();
}

void gdautobot::bot_ui::InGameProgressBar::updateAppearance() {
    // Update colors based on state
}

// AttemptHistory implementation
void gdautobot::bot_ui::AttemptHistory::recordAttempt(const AttemptRecord& record) {
    m_history.push_back(record);
    if (m_history.size() > MAX_HISTORY) {
        m_history.erase(m_history.begin());
    }
}

const gdautobot::bot_ui::AttemptHistory::AttemptRecord* gdautobot::bot_ui::AttemptHistory::getBestAttempt() const {
    if (m_history.empty()) return nullptr;
    return &*std::max_element(m_history.begin(), m_history.end(),
        [](const AttemptRecord& a, const AttemptRecord& b) { return a.progress < b.progress; });
}

void gdautobot::bot_ui::AttemptHistory::clear() {
    m_history.clear();
}

float gdautobot::bot_ui::AttemptHistory::getAverageProgress() const {
    if (m_history.empty()) return 0.0f;
    float sum = 0.0f;
    for (const auto& r : m_history) sum += r.progress;
    return sum / m_history.size();
}

float gdautobot::bot_ui::AttemptHistory::getSuccessRate() const {
    if (m_history.empty()) return 0.0f;
    int successes = 0;
    for (const auto& r : m_history) if (r.progress >= 1.0f) successes++;
    return static_cast<float>(successes) / m_history.size();
}

float gdautobot::bot_ui::AttemptHistory::getTotalTime() const {
    float total = 0.0f;
    for (const auto& r : m_history) total += r.time;
    return total;
}

bool gdautobot::bot_ui::AttemptHistory::save(const std::string& path) const {
    // Save to file
    return false;
}

bool gdautobot::bot_ui::AttemptHistory::load(const std::string& path) {
    // Load from file
    return false;
}