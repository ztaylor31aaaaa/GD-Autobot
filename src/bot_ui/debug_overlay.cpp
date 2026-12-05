// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max
#undef ERROR
#undef GetMessage
#undef CreateWindow
#undef min
#undef max
#undef near
#undef far
#undef RGB
#undef RGBA

// Force standard library headers to be parsed first in a clean context
#include <ranges>
#include <algorithm>
#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <memory>
#include <chrono>
#include <cmath>
#include <limits>

#include <cocos2d.h>

// Geode headers - include ALL needed UI headers at global scope BEFORE bot_ui.hpp
// This ensures geode::ui namespace is fully defined before namespace aliases are created
// NOTE: Do NOT include Geode/Geode.hpp as it may pull in headers in wrong order
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/ui/SliderNode.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/Event.hpp>
#include <Geode/utils/ZStringView.hpp>
#include <Geode/utils/function.hpp>

// Include bot_ui.hpp FIRST (at global scope) so its included headers aren't processed inside a namespace
#include "bot_ui.hpp"
#include "debug_overlay.hpp"
#include "gameplay_executor/gameplay_executor.hpp"
#include "pathfinder/pathfinder.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "level_analyzer/level_analyzer.hpp"

// DebugOverlay implementation
gdautobot::bot_ui::DebugOverlay::DebugOverlay()
    : m_visible(false)
    , m_initialized(false)
    , m_parentLayer(nullptr)
    , m_overlayNode(nullptr)
    , m_executor(nullptr)
    , m_physicsSim(nullptr)
    , m_pathfinder(nullptr)
    , m_levelData(nullptr)
    , m_showPhysics(true)
    , m_showSearch(true)
    , m_showInputs(true)
    , m_showPerformance(true)
    , m_showCollision(false)
    , m_showMemory(false)
    , m_logLevel(LogLevel::Debug)
    , m_fpsLabel(nullptr)
    , m_physicsLabel(nullptr)
    , m_stateLabel(nullptr)
    , m_searchLabel(nullptr)
    , m_inputLabel(nullptr)
    , m_memoryLabel(nullptr)
    , m_logLabel(nullptr) {}

gdautobot::bot_ui::DebugOverlay::~DebugOverlay() = default;

void gdautobot::bot_ui::DebugOverlay::initialize(cocos2d::CCLayer* parentLayer) {
    m_parentLayer = parentLayer;
    m_initialized = true;
    createOverlay();
}

void gdautobot::bot_ui::DebugOverlay::createOverlay() {
    if (!m_parentLayer) return;

    m_overlayNode = cocos2d::CCNode::create();
    m_parentLayer->addChild(m_overlayNode, 1000); // High z-order

    // Background
    auto bg = cocos2d::CCLayerColor::create({0, 0, 0, 200});
    bg->setContentSize({300, 400});
    bg->setAnchorPoint({0, 0});
    bg->setPosition(10, 10);
    m_overlayNode->addChild(bg);

    // Labels for debug info - use geode::ui::Label for Geode 6.x compatibility
    auto createLabel = [](const char* text, const cocos2d::CCPoint& pos) {
        auto label = geode::ui::Label::create(text, "chatFont.fnt");
        label->setAnchorPoint({0, 1});
        label->setPosition(pos);
        label->setScale(0.5f);
        return label;
    };

    m_fpsLabel = createLabel("FPS: 0", {20, 390});
    m_physicsLabel = createLabel("Physics: --", {20, 370});
    m_stateLabel = createLabel("State: Stopped", {20, 350});
    m_searchLabel = createLabel("Search: --", {20, 330});
    m_inputLabel = createLabel("Input: --", {20, 310});
    m_memoryLabel = createLabel("Mem: 0 KB", {20, 290});
    m_logLabel = createLabel("Logs:", {20, 270});

    m_overlayNode->addChild(m_fpsLabel);
    m_overlayNode->addChild(m_physicsLabel);
    m_overlayNode->addChild(m_stateLabel);
    m_overlayNode->addChild(m_searchLabel);
    m_overlayNode->addChild(m_inputLabel);
    m_overlayNode->addChild(m_memoryLabel);
    m_overlayNode->addChild(m_logLabel);

    m_overlayNode->setVisible(m_visible);
}

void gdautobot::bot_ui::DebugOverlay::show() {
    m_visible = true;
    if (m_overlayNode) m_overlayNode->setVisible(true);
}

void gdautobot::bot_ui::DebugOverlay::hide() {
    m_visible = false;
    if (m_overlayNode) m_overlayNode->setVisible(false);
}

void gdautobot::bot_ui::DebugOverlay::toggle() {
    if (m_visible) hide();
    else show();
}

void gdautobot::bot_ui::DebugOverlay::update(float deltaTime) {
    if (!m_visible || !m_initialized) return;

    updatePerformanceInfo();
    updatePhysicsInfo();
    updateSearchInfo();
    updateInputInfo();
    updateMemoryInfo();
    updateLogDisplay();
}

void gdautobot::bot_ui::DebugOverlay::addDebugLine(const std::string& category, const std::string& message) {
    DebugLine line;
    line.category = category;
    line.message = message;
    line.level = LogLevel::Info;
    line.timestamp = std::chrono::steady_clock::now();
    line.lifetime = 10.0f;

    m_debugLines.push_back(line);
    if (m_debugLines.size() > MAX_DEBUG_LINES) {
        m_debugLines.erase(m_debugLines.begin());
    }
}

void gdautobot::bot_ui::DebugOverlay::clearDebugLines() {
    m_debugLines.clear();
}

void gdautobot::bot_ui::DebugOverlay::log(LogLevel level, const std::string& category, const std::string& message) {
    if (static_cast<int>(level) >= static_cast<int>(m_logLevel)) {
        addDebugLine(category, message);
    }
}

// Private method implementations

void gdautobot::bot_ui::DebugOverlay::updatePhysicsInfo() {
    if (!m_showPhysics || !m_physicsLabel) return;

    std::string text = "Physics: ";
    if (m_physicsSim) {
        text += "Sim OK";
    } else {
        text += "No Sim";
    }
    if (m_executor) {
        text += " | Exec OK";
    }
    m_physicsLabel->setString(text.c_str());
}

void gdautobot::bot_ui::DebugOverlay::updateSearchInfo() {
    if (!m_showSearch || !m_searchLabel) return;

    std::string text = "Search: ";
    if (m_pathfinder) {
        auto stats = m_pathfinder->getStats();
        text += "Nodes: " + std::to_string(stats.avgNodesExplored);
        text += " | Time: " + std::to_string(stats.avgSearchTimeMs) + "ms";
    } else {
        text += "No Pathfinder";
    }
    m_searchLabel->setString(text.c_str());
}

void gdautobot::bot_ui::DebugOverlay::updateInputInfo() {
    if (!m_showInputs || !m_inputLabel) return;

    std::string text = "Input: ";
    if (m_executor) {
        auto state = m_executor->getState();
        text += "State: " + std::to_string(static_cast<int>(state));
    }
    m_inputLabel->setString(text.c_str());
}

void gdautobot::bot_ui::DebugOverlay::updatePerformanceInfo() {
    if (!m_showPerformance || !m_fpsLabel) return;

    m_frameCount++;
    m_timeAccumulator += 1.0f / 60.0f; // Approximate

    if (m_timeAccumulator >= 1.0f) {
        m_perfStats.fps = m_frameCount;
        m_frameCount = 0;
        m_timeAccumulator = 0.0f;

        std::string text = "FPS: " + std::to_string(m_perfStats.fps);
        m_fpsLabel->setString(text.c_str());
    }
}

void gdautobot::bot_ui::DebugOverlay::updateMemoryInfo() {
    if (!m_showMemory || !m_memoryLabel) return;

    // Approximate memory usage
    m_perfStats.memoryUsage = 0; // Would need platform-specific code
    std::string text = "Mem: " + std::to_string(m_perfStats.memoryUsage) + " KB";
    m_memoryLabel->setString(text.c_str());
}

void gdautobot::bot_ui::DebugOverlay::updateLogDisplay() {
    if (!m_logLabel) return;

    std::string text = "Logs: ";
    for (auto it = m_debugLines.rbegin(); it != m_debugLines.rend() && it != m_debugLines.rbegin() + 5; ++it) {
        text += "[" + it->category + "] " + it->message + "\n";
    }
    m_logLabel->setString(text.c_str());
}

void gdautobot::bot_ui::DebugOverlay::cleanupOldLogs() {
    auto now = std::chrono::steady_clock::now();
    m_debugLines.erase(
        std::remove_if(m_debugLines.begin(), m_debugLines.end(),
            [now](const DebugLine& line) {
                auto elapsed = std::chrono::duration<float>(now - line.timestamp).count();
                return elapsed > line.lifetime;
            }),
        m_debugLines.end()
    );
}

std::string gdautobot::bot_ui::DebugOverlay::getLogLevelPrefix(LogLevel level) const {
    switch (level) {
        case LogLevel::Trace: return "[TRACE]";
        case LogLevel::Debug: return "[DEBUG]";
        case LogLevel::Info: return "[INFO]";
        case LogLevel::Warning: return "[WARN]";
        case LogLevel::Error: return "[ERROR]";
        default: return "[UNK]";
    }
}

cocos2d::ccColor3B gdautobot::bot_ui::DebugOverlay::getLogLevelColor(LogLevel level) const {
    switch (level) {
        case LogLevel::Trace: return {128, 128, 128};
        case LogLevel::Debug: return {0, 255, 255};
        case LogLevel::Info: return {0, 255, 0};
        case LogLevel::Warning: return {255, 255, 0};
        case LogLevel::Error: return {255, 0, 0};
        default: return {255, 255, 255};
    }
}

void gdautobot::bot_ui::DebugOverlay::drawPhysicsDebug(cocos2d::CCDrawNode* node) {
    // Placeholder for physics debug drawing
}

void gdautobot::bot_ui::DebugOverlay::drawSearchDebug(cocos2d::CCDrawNode* node) {
    // Placeholder for search debug drawing
}

void gdautobot::bot_ui::DebugOverlay::drawCollisionDebug(cocos2d::CCDrawNode* node) {
    // Placeholder for collision debug drawing
}

// Set data sources
void gdautobot::bot_ui::DebugOverlay::setExecutor(gameplay_executor::GameplayExecutor* executor) {
    m_executor = executor;
}

void gdautobot::bot_ui::DebugOverlay::setPhysicsSim(PhysicsSimulator* sim) {
    m_physicsSim = sim;
}

void gdautobot::bot_ui::DebugOverlay::setPathfinder(Pathfinder* pf) {
    m_pathfinder = pf;
}

void gdautobot::bot_ui::DebugOverlay::setLevelData(const LevelData* level) {
    m_levelData = level;
}

// Set display options
void gdautobot::bot_ui::DebugOverlay::setShowPhysics(bool show) {
    m_showPhysics = show;
}

void gdautobot::bot_ui::DebugOverlay::setShowSearch(bool show) {
    m_showSearch = show;
}

void gdautobot::bot_ui::DebugOverlay::setShowInputs(bool show) {
    m_showInputs = show;
}

void gdautobot::bot_ui::DebugOverlay::setShowPerformance(bool show) {
    m_showPerformance = show;
}

void gdautobot::bot_ui::DebugOverlay::setShowCollision(bool show) {
    m_showCollision = show;
}

void gdautobot::bot_ui::DebugOverlay::setShowMemory(bool show) {
    m_showMemory = show;
}

void gdautobot::bot_ui::DebugOverlay::setLogLevel(LogLevel level) {
    m_logLevel = level;
}