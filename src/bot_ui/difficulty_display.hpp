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
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/SliderNode.hpp>

#include "difficulty_optimizer/difficulty_optimizer.hpp"

namespace gdautobot {

namespace bot_ui {

// Difficulty metrics display

class DifficultyDisplay {
public:
    DifficultyDisplay();
    ~DifficultyDisplay();

    // Show difficulty display for routes
    void show(const std::vector<gdautobot::ScoredRoute>& routes);

    // Hide display
    void hide();

    // Update with new routes
    void updateRoutes(const std::vector<gdautobot::ScoredRoute>& routes);

    // Set selected route for detailed view
    void setSelectedRoute(const gdautobot::ScoredRoute* route);

    // Check if visible
    bool isVisible() const { return m_popup != nullptr; }

    // Callbacks
    void setWeightsChangeCallback(std::function<void(const DifficultyWeights&)> callback) {
        m_onWeightsChange = callback;
    }

private:
    geode::ui::Popup* m_popup = nullptr;
    std::vector<gdautobot::ScoredRoute> m_routes;
    const gdautobot::ScoredRoute* m_selectedRoute = nullptr;

    // UI elements
    geode::ui::ScrollLayer* m_summaryList = nullptr;
    cocos2d::CCLayer* m_detailPanel = nullptr;
    geode::ui::SliderNode* m_weightSliders[5] = {nullptr};  // clicks, timing, precision, risk, consistency
    geode::ui::Label* m_weightLabels[5] = {nullptr};
    DifficultyWeights m_currentWeights;

    // Callback
    std::function<void(const DifficultyWeights&)> m_onWeightsChange;

    void createPopup();
    void createSummaryList();
    void createDetailPanel();
    void createWeightControls();
    void updateSummaryList();
    void updateDetailPanel();
    void onWeightChanged(float value, int weightIndex);
    void onClose(cocos2d::CCObject* sender);

    std::string formatMetric(float value, const std::string& unit = "") const;
    cocos2d::ccColor3B getRatingColor(const std::string& rating) const;

    // Chart drawing helpers
    void drawRadarChart(
        cocos2d::CCDrawNode* node,
        const cocos2d::CCPoint& center,
        float radius,
        const gdautobot::RouteDifficulty& metrics,
        const cocos2d::ccColor4F& color = {1.0f, 1.0f, 1.0f, 1.0f}
    );

    // Draw a bar chart
    void drawBarChart(
        cocos2d::CCDrawNode* node,
        const cocos2d::CCRect& rect,
        const gdautobot::RouteDifficulty& metrics,
        const cocos2d::ccColor4F& color = {1.0f, 1.0f, 1.0f, 1.0f}
    );

    // Draw difficulty history graph
    void drawHistoryGraph(
        cocos2d::CCDrawNode* node,
        const cocos2d::CCRect& rect,
        const std::vector<float>& history,
        const cocos2d::ccColor4F& color = {0.0f, 1.0f, 0.0f, 1.0f}
    );
};

// In-game difficulty indicator
class InGameDifficultyIndicator {
public:
    InGameDifficultyIndicator();
    ~InGameDifficultyIndicator();

    void initialize(cocos2d::CCLayer* parentLayer);
    void setDifficulty(float score, const std::string& rating);
    void setClickCount(int clicks);
    void setTimingWindow(float avgWindow, float minWindow);
    void show();
    void hide();
    void setPosition(const cocos2d::CCPoint& pos);

private:
    cocos2d::CCLayer* m_parent = nullptr;
    cocos2d::CCNode* m_container = nullptr;
    geode::ui::Label* m_ratingLabel = nullptr;
    geode::ui::Label* m_scoreLabel = nullptr;
    geode::ui::Label* m_clicksLabel = nullptr;
    geode::ui::Label* m_timingLabel = nullptr;
    cocos2d::CCSprite* m_ratingIcon = nullptr;
    bool m_visible = false;

    void createIndicator();
    void updateDisplay();
};

// Difficulty comparison view
class DifficultyComparison {
public:
    DifficultyComparison();
    ~DifficultyComparison();

    void show(const gdautobot::ScoredRoute& routeA, const gdautobot::ScoredRoute& routeB);
    void hide();

private:
    geode::ui::Popup* m_popup = nullptr;

    void createPopup(const gdautobot::RouteDifficulty& comparison);
    void onClose(cocos2d::CCObject* sender);
};

// Difficulty breakdown chart
class DifficultyChart {
public:
    DifficultyChart();
    ~DifficultyChart() = default;

    // Draw a radial/spider chart for difficulty breakdown
    void drawRadarChart(
        cocos2d::CCDrawNode* node,
        const cocos2d::CCPoint& center,
        float radius,
        const gdautobot::RouteDifficulty& metrics,
        const cocos2d::ccColor4F& color = {1.0f, 1.0f, 1.0f, 1.0f}
    );

    // Draw a bar chart
    void drawBarChart(
        cocos2d::CCDrawNode* node,
        const cocos2d::CCRect& rect,
        const gdautobot::RouteDifficulty& metrics,
        const cocos2d::ccColor4F& color = {1.0f, 1.0f, 1.0f, 1.0f}
    );

    // Draw difficulty history graph
    void drawHistoryGraph(
        cocos2d::CCDrawNode* node,
        const cocos2d::CCRect& rect,
        const std::vector<float>& history,
        const cocos2d::ccColor4F& color = {0.0f, 1.0f, 0.0f, 1.0f}
    );

private:
    std::vector<std::string> m_categories = {"Clicks", "Timing", "Precision", "Risk", "Consistency"};
    std::vector<cocos2d::ccColor4F> m_categoryColors = {
        {1.0f, 0.3f, 0.3f, 1.0f},  // Red - clicks
        {1.0f, 0.7f, 0.2f, 1.0f},  // Orange - timing
        {0.3f, 0.7f, 1.0f, 1.0f},  // Blue - precision
        {1.0f, 0.3f, 0.7f, 1.0f},  // Pink - risk
        {0.3f, 1.0f, 0.5f, 1.0f}   // Green - consistency
    };
};

} // namespace bot_ui

} // namespace gdautobot