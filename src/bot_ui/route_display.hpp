#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>

// Geode headers MUST be at global scope to avoid namespace pollution
#include <cocos2d.h>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/loader/Mod.hpp>

#include "pathfinder/pathfinder.hpp"
#include "difficulty_optimizer/difficulty_optimizer.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "gameplay_executor/input_scheduler.hpp"
#include "physics_simulator/physics_simulator.hpp"

namespace gdautobot {

namespace bot_ui {

// Route visualization and display

class RouteDisplay {
public:
    RouteDisplay();
    ~RouteDisplay();

    // Show route display popup
    void show(const std::vector<ScoredRoute>& routes, const LevelData& levelData);

    // Hide display
    void hide();

    // Update displayed routes
    void updateRoutes(const std::vector<ScoredRoute>& routes);

    // Set level data
    void setLevelData(const LevelData& levelData);

    // Set visualization options
    void setShowTrajectory(bool show) { m_showTrajectory = show; }
    void setShowClickWindows(bool show) { m_showClickWindows = show; }
    void setShowDifficulty(bool show) { m_showDifficulty = show; }
    void setShowHazards(bool show) { m_showHazards = show; }
    void setShowCheckpoints(bool show) { m_showCheckpoints = show; }

    // Get selected route
    const ScoredRoute* getSelectedRoute() const { return m_selectedRoute; }
    void setSelectedRoute(const ScoredRoute* route) { m_selectedRoute = route; }

    // Check if visible
    bool isVisible() const { return m_popup != nullptr; }

    // Callbacks
    void setRouteSelectCallback(std::function<void(const ScoredRoute*)> callback) {
        m_onRouteSelect = callback;
    }
    void setVisualizeCallback(std::function<void(const SearchResult&)> callback) {
        m_onVisualize = callback;
    }

private:
    geode::ui::Popup* m_popup = nullptr;
    std::vector<ScoredRoute> m_routes;
    LevelData m_levelData;
    const ScoredRoute* m_selectedRoute = nullptr;

    // Visualization options
    bool m_showTrajectory = true;
    bool m_showClickWindows = true;
    bool m_showDifficulty = true;
    bool m_showHazards = true;
    bool m_showCheckpoints = true;

    // UI elements
    geode::ui::ScrollLayer* m_routeList = nullptr;
    cocos2d::CCLayer* m_previewLayer = nullptr;
    cocos2d::CCNode* m_trajectoryNode = nullptr;

    // Callbacks
    std::function<void(const gdautobot::ScoredRoute*)> m_onRouteSelect;
    std::function<void(const SearchResult&)> m_onVisualize;

    void createPopup();
    void createRouteList();
    void createPreviewPanel();
    void updateRouteList();
    void updatePreview(const gdautobot::ScoredRoute* route);
    void onRouteSelected(const gdautobot::ScoredRoute* route);
    void onVisualizeClicked(const gdautobot::ScoredRoute* route);
    void onClose(cocos2d::CCObject* sender);

    // Drawing helpers
    void drawTrajectory(const SearchResult& result);
    void drawClickWindows(const SearchResult& result);
    void drawDifficultyHeatmap(const SearchResult& result);
    void drawHazards(const LevelData& levelData);
    void drawCheckpoints(const SearchResult& result);

    // Color helpers
    cocos2d::ccColor3B getDifficultyColor(float difficulty) const;
    cocos2d::ccColor4B getDifficultyColor4(float difficulty, float alpha = 255) const;
};

// In-game trajectory renderer
class TrajectoryRenderer {
public:
    TrajectoryRenderer();
    ~TrajectoryRenderer();

    // Set route to render
    void setRoute(const SearchResult* route);

    // Set rendering options
    void setShowTrajectory(bool show) { m_showTrajectory = show; }
    void setShowClickWindows(bool show) { m_showClickWindows = show; }
    void setShowVelocity(bool show) { m_showVelocity = show; }
    void setShowGhost(bool show) { m_showGhost = true; }
    void setGhostStates(const std::vector<PlayerState>& states) { m_ghostStates = states; }

    // Render (call from PlayLayer draw)
    void render();

    // Update animation
    void update(float deltaTime);

private:
    const SearchResult* m_route = nullptr;
    std::vector<PlayerState> m_ghostStates;

    bool m_showTrajectory = true;
    bool m_showClickWindows = true;
    bool m_showVelocity = false;
    bool m_showGhost = false;

    // Render state
    float m_animationTime = 0.0f;
    int m_currentSegment = 0;

    // Draw nodes
    cocos2d::CCDrawNode* m_trajectoryNode = nullptr;
    cocos2d::CCDrawNode* m_clickWindowNode = nullptr;
    cocos2d::CCDrawNode* m_velocityNode = nullptr;
    cocos2d::CCDrawNode* m_ghostNode = nullptr;

    void drawPath(const std::vector<TraceSample>& trace);
    void drawClickWindow(const TraceSample& sample, const gdautobot::gameplay_executor::InputScheduler::ClickWindow& window);
    void drawVelocityVector(const TraceSample& sample);
    void drawGhost(const PlayerState& state, float alpha);

    cocos2d::ccColor4F lerpColor(const cocos2d::ccColor4F& a, const cocos2d::ccColor4F& b, float t) const;
};

} // namespace bot_ui

} // namespace gdautobot