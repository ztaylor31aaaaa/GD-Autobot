#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <string>
#include <cstdint>

#include "pathfinder.hpp"
#include "physics_simulator/physics_simulator.hpp"

namespace gdautobot {

namespace replay_gen {

// Replay generation for saving/loading bot runs
// Based on GDSolver's replay system (MIT licensed)

// Replay format version
constexpr float REPLAY_VERSION = 1.0f;

// Replay frame (one tick)
struct ReplayFrame {
    int tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    float rotation = 0.0f;
    float xVel = 0.0f;
    float yVel = 0.0f;
    int8_t gameMode = 0;
    bool gravity = false;
    int8_t speed = 0;
    int8_t size = 0;
    bool isDual = false;
    bool isMirrored = false;
    bool onGround = false;
    bool onCeiling = false;
    bool pressed = false;
    bool held = false;
    bool released = false;
    bool died = false;          // Whether player died this tick
    TickInput input;            // Input for this tick
};

// Complete replay data
struct ReplayData {
    std::vector<ReplayFrame> frames;
    float version = REPLAY_VERSION;
    int levelId = 0;
    std::string levelName;
    int attempt = 0;
    uint64_t timestamp = 0;
};

// Generate replay from search result
ReplayData generateReplay(const SearchResult& result,
                          const LevelData& levelData,
                          PhysicsSimulator* physicsSim);

// Generate replay from state sequence (for learning mode)
ReplayData generateReplayFromStates(const std::vector<SearchState>& states,
                                    const LevelData& levelData);

// Export replay to binary format
bool exportReplayBinary(const ReplayData& replay, const std::string& path);

// Export replay to JSON format (human readable)
bool exportReplayJson(const ReplayData& replay, const std::string& path);

// Import replay from binary
bool importReplayBinary(const std::string& path, ReplayData& replay);

// Convert replay to input schedule for playback
std::vector<TickInput> replayToInputSchedule(const ReplayData& replay);

// Validate replay by re-simulating
bool validateReplay(const ReplayData& replay,
                    const LevelData& levelData,
                    PhysicsSimulator* physicsSim,
                    float tolerance = 5.0f);

} // namespace replay_gen

} // namespace gdautobot