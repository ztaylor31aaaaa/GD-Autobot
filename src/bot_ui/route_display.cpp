// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <memory>

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/binding/FLAlertLayer.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "route_display.hpp"
#include "bot_ui.hpp"


// RouteDisplay implementation
gdautobot::bot_ui::RouteDisplay::RouteDisplay()
    : m_popup(nullptr)
    , m_scrollLayer(nullptr)
    , m_contentLayer(nullptr)
    , m_selectedRoute(nullptr) {}

gdautobot::bot_ui::RouteDisplay::~RouteDisplay() = default;

void gdautobot::bot_ui::RouteDisplay::show(const std::vector<gdautobot::ScoredRoute>& routes, const LevelData& levelData) {
    m_routes = routes;
    m_levelData = levelData;
    createPopup();
    if (m_popup) {
        updateRouteList();
    }
}

void gdautobot::bot_ui::RouteDisplay::hide() {
    if (m_popup) {
        m_popup->removeFromParent();
        m_popup = nullptr;
    }
}

void gdautobot::bot_ui::RouteDisplay::updateRoutes(const std::vector<gdautobot::ScoredRoute>& routes) {
    m_routes = routes;
    if (isVisible()) {
        updateRouteList();
    }
}

void gdautobot::bot_ui::RouteDisplay::setLevelData(const LevelData& levelData) {
    m_levelData = levelData;
}

const gdautobot::ScoredRoute* gdautobot::bot_ui::RouteDisplay::getSelectedRoute() const {
    return m_selectedRoute;
}

void gdautobot::bot_ui::RouteDisplay::setSelectedRoute(const gdautobot::ScoredRoute* route) {
    m_selectedRoute = route;
    if (isVisible()) {
        updatePreview(route);
    }
}

bool gdautobot::bot_ui::RouteDisplay::isVisible() const {
    return m_popup != nullptr;
}

void gdautobot::bot_ui::RouteDisplay::createPopup() {
    // Use FLAlertLayer's createQuickPopup for a simple modal dialog
    // Note: For a full route display with scroll layer, a custom Popup subclass would be needed.
    // This is a simplified version using the quick popup.
    auto popup = geode::ui::createQuickPopup(
        "Route Display",
        "Route list and preview would go here",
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
    // - Preview panel with trajectory visualization
    // - Click windows display
    // - Difficulty heatmap
}

void gdautobot::bot_ui::RouteDisplay::createRouteList() {
    // Implemented in updateRouteList
}

void gdautobot::bot_ui::RouteDisplay::createPreviewPanel() {
    // Placeholder for preview panel in custom Popup subclass
}

void gdautobot::bot_ui::RouteDisplay::updateRouteList() {
    // Placeholder
}

void gdautobot::bot_ui::RouteDisplay::updatePreview(const gdautobot::ScoredRoute* route) {
    // Placeholder
}

void gdautobot::bot_ui::RouteDisplay::onRouteSelected(cocos2d::CCObject* sender) {
    auto btn = static_cast<cocos2d::CCMenuItemSpriteExtra*>(sender);
    int index = btn->getTag();
    if (index >= 0 && index < static_cast<int>(m_routes.size())) {
        m_selectedRoute = &m_routes[index];
        if (m_onRouteSelect) {
            m_onRouteSelect(m_selectedRoute);
        }
        updatePreview(m_selectedRoute);
    }
}

void gdautobot::bot_ui::RouteDisplay::onVisualizeClicked(const gdautobot::ScoredRoute* route) {
    if (m_onVisualize && route && route->result.hasSolution()) {
        m_onVisualize(route->result);
    }
}