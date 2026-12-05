#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>

#include "gameplay_executor/gameplay_executor.hpp"
#include "gameplay_executor/recovery_manager.hpp"
#include "pathfinder/pathfinder.hpp"

namespace gdautobot {

namespace bot_ui {

// Progress tracking UI

class ProgressTracker {
public:
    ProgressTracker();
    ~ProgressTracker();

    // Show progress tracker
    void show();

    // Hide progress tracker
    void hide();

    // Update progress (0-1)
    void setProgress(float progress);

    // Set attempt info
    void setAttempt(int current, int total);
    void setBestProgress(float progress);

    // Set state
    void setState(gameplay_executor::BotState state);

    // Update stats
    void updateStats(const gameplay_executor::ExecutionStats& stats);

    // Set level info
    void setLevelInfo(const std::string& levelName, int levelId, const std::string& creator);

    // Check if visible
    bool isVisible() const { return m_visible; }

    // Get progress for external use
    float getProgress() const { return m_progress; }

    // Callbacks
    void setStopCallback(std::function<void()> callback) { m_onStop = callback; }
    void setPauseCallback(std::function<void()> callback) { m_onPause = callback; }
    void setRetryCallback(std::function<void()> callback) { m_onRetry = callback; }

private:
    bool m_visible = false;
    float m_progress = 0.0f;
    int m_currentAttempt = 0;
    int m_totalAttempts = 0;
    float m_bestProgress = 0.0f;
    gameplay_executor::BotState m_state = gameplay_executor::BotState::Stopped;
    gameplay_executor::ExecutionStats m_stats;

    // Level info
    std::string m_levelName;
    int m_levelId = 0;
    std::string m_creator;

    // UI elements (in-game overlay)
    cocos2d::CCLayer* m_overlayLayer = nullptr;
    cocos2d::CCProgressTimer* m_progressBar = nullptr;
    geode::ui::Label* m_progressLabel = nullptr;
    geode::ui::Label* m_attemptLabel = nullptr;
    geode::ui::Label* m_stateLabel = nullptr;
    geode::ui::Label* m_statsLabel = nullptr;
    geode::ui::Label* m_levelLabel = nullptr;
    CCMenuItemSpriteExtra* m_stopButton = nullptr;
    CCMenuItemSpriteExtra* m_pauseButton = nullptr;
    CCMenuItemSpriteExtra* m_retryButton = nullptr;

    // Popup for detailed stats
    geode::ui::Popup* m_detailPopup = nullptr;

    // Callbacks
    std::function<void()> m_onStop;
    std::function<void()> m_onPause;
    std::function<void()> m_onRetry;

    void createOverlay();
    void createDetailPopup();
    void updateOverlay();
    void updateDetailPopup();
    void onStop(cocos2d::CCObject* sender);
    void onPause(cocos2d::CCObject* sender);
    void onRetry(cocos2d::CCObject* sender);
    void onCloseDetail(cocos2d::CCObject* sender);

    std::string formatTime(float seconds) const;
    std::string getStateString(gameplay_executor::BotState state) const;
};

// In-game progress bar (minimal, non-intrusive)
class InGameProgressBar {
public:
    InGameProgressBar();
    ~InGameProgressBar();

    void initialize(cocos2d::CCLayer* parentLayer);
    void setProgress(float progress);
    void setState(gameplay_executor::BotState state);
    void show();
    void hide();
    void setPosition(const cocos2d::CCPoint& pos);
    void setSize(float width, float height);

private:
    cocos2d::CCLayer* m_parent = nullptr;
    cocos2d::CCProgressTimer* m_bar = nullptr;
    cocos2d::CCSprite* m_background = nullptr;
    geode::ui::Label* m_label = nullptr;
    bool m_visible = false;
    gameplay_executor::BotState m_state = gameplay_executor::BotState::Stopped;

    void createBar();
    void updateAppearance();
};

// Attempt history tracker
class AttemptHistory {
public:
    struct AttemptRecord {
        int attemptNumber = 0;
        float progress = 0.0f;
        float time = 0.0f;
        int deathTick = -1;
        PlayerState deathState;
        gameplay_executor::RecoveryStrategy recoveryStrategy = gameplay_executor::RecoveryStrategy::Resume;
        bool recovered = false;
        int64_t timestamp = 0;
    };

    AttemptHistory();
    ~AttemptHistory() = default;

    void recordAttempt(const AttemptRecord& record);
    const std::vector<AttemptRecord>& getHistory() const { return m_history; }
    const AttemptRecord* getBestAttempt() const;
    void clear();

    // Statistics
    float getAverageProgress() const;
    float getSuccessRate() const;
    int getTotalAttempts() const { return static_cast<int>(m_history.size()); }
    float getTotalTime() const;

    // Save/load
    bool save(const std::string& path) const;
    bool load(const std::string& path);

private:
    std::vector<AttemptRecord> m_history;
    static constexpr int MAX_HISTORY = 1000;
};

} // namespace bot_ui

} // namespace gdautobot