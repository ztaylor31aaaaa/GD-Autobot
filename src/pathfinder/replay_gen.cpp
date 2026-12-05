// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <cstdint>

#include "replay_gen.hpp"
#include "state.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "physics_simulator/easing.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace replay_gen {

// Replay generation (from GDSolver, MIT licensed)
// Converts search results into replay format for playback

// Generate replay from search result
ReplayData generateReplay(const SearchResult& result,
                          const LevelData& levelData,
                          PhysicsSimulator* physicsSim) {
    ReplayData replay;
    replay.levelId = levelData.levelId;
    replay.levelName = levelData.levelName;
    replay.timestamp = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());

    replay.frames.reserve(result.bestInputs.size() + 1);

    // Simulate to generate frame data
    PlayerState state = levelData.getStartPosition();
    state.reset();

    // Initial frame
    ReplayFrame initial;
    initial.tick = 0;
    initial.x = state.x;
    initial.y = state.y;
    initial.rotation = state.rotation;
    initial.xVel = state.xVel;
    initial.yVel = state.yVel;
    initial.gameMode = state.gameMode;
    initial.gravity = state.gravity;
    initial.speed = state.speed;
    initial.size = state.size;
    initial.isDual = state.isDual;
    initial.isMirrored = state.isMirrored;
    initial.onGround = state.onGround;
    initial.onCeiling = state.onCeiling;
    initial.died = false;
    initial.input = TickInput{};  // No input at tick 0
    replay.frames.push_back(initial);

    // Simulate each input
    for (size_t tick = 0; tick < result.bestInputs.size(); ++tick) {
        const auto& input = result.bestInputs[tick];

        auto simResult = physicsSim->step(state, input, input.held, physicsSim->getPhysicsDt());

        ReplayFrame frame;
        frame.tick = static_cast<int>(tick) + 1;
        frame.x = state.x;
        frame.y = state.y;
        frame.rotation = state.rotation;
        frame.xVel = state.xVel;
        frame.yVel = state.yVel;
        frame.gameMode = state.gameMode;
        frame.gravity = state.gravity;
        frame.speed = state.speed;
        frame.size = state.size;
        frame.isDual = state.isDual;
        frame.isMirrored = state.isMirrored;
        frame.onGround = state.onGround;
        frame.onCeiling = state.onCeiling;
        frame.died = simResult.died;
        frame.input = input;

        replay.frames.push_back(frame);

        if (simResult.died) break;
    }

    return replay;
}

// Generate replay from state sequence (for learning mode)
ReplayData generateReplayFromStates(const std::vector<SearchState>& states,
                                    const LevelData& levelData) {
    ReplayData replay;
    replay.levelId = levelData.levelId;
    replay.levelName = levelData.levelName;
    replay.timestamp = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());

    replay.frames.reserve(states.size());

    for (size_t i = 0; i < states.size(); ++i) {
        const auto& state = states[i];
        ReplayFrame frame;
        frame.tick = static_cast<int>(i);
        frame.x = state.playerState.x;
        frame.y = state.playerState.y;
        frame.rotation = state.playerState.rotation;
        frame.xVel = state.playerState.xVel;
        frame.yVel = state.playerState.yVel;
        frame.gameMode = state.playerState.gameMode;
        frame.gravity = state.playerState.gravity;
        frame.speed = state.playerState.speed;
        frame.size = state.playerState.size;
        frame.isDual = state.playerState.isDual;
        frame.isMirrored = state.playerState.isMirrored;
        frame.onGround = state.playerState.onGround;
        frame.onCeiling = state.playerState.onCeiling;
        frame.died = false;

        if (i > 0 && i < state.inputs.size()) {
            frame.input = state.inputs[i];
        } else {
            frame.input = TickInput{};
        }

        replay.frames.push_back(frame);
    }

    return replay;
}

// Export replay to binary format
bool exportReplayBinary(const ReplayData& replay, const std::string& path) {
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;

    // Write header
    file.write(reinterpret_cast<const char*>(&replay.version), sizeof(float));
    file.write(reinterpret_cast<const char*>(&replay.levelId), sizeof(int));
    int nameLen = static_cast<int>(replay.levelName.size());
    file.write(reinterpret_cast<const char*>(&nameLen), sizeof(int));
    file.write(replay.levelName.c_str(), nameLen);
    file.write(reinterpret_cast<const char*>(&replay.attempt), sizeof(int));
    file.write(reinterpret_cast<const char*>(&replay.timestamp), sizeof(uint64_t));

    // Write frame count
    int frameCount = static_cast<int>(replay.frames.size());
    file.write(reinterpret_cast<const char*>(&frameCount), sizeof(int));

    // Write frames
    for (const auto& frame : replay.frames) {
        file.write(reinterpret_cast<const char*>(&frame.tick), sizeof(int));
        file.write(reinterpret_cast<const char*>(&frame.x), sizeof(float));
        file.write(reinterpret_cast<const char*>(&frame.y), sizeof(float));
        file.write(reinterpret_cast<const char*>(&frame.rotation), sizeof(float));
        file.write(reinterpret_cast<const char*>(&frame.xVel), sizeof(float));
        file.write(reinterpret_cast<const char*>(&frame.yVel), sizeof(float));
        file.write(reinterpret_cast<const char*>(&frame.gameMode), sizeof(int8_t));
        file.write(reinterpret_cast<const char*>(&frame.gravity), sizeof(bool));
        file.write(reinterpret_cast<const char*>(&frame.speed), sizeof(int8_t));
        file.write(reinterpret_cast<const char*>(&frame.size), sizeof(int8_t));
        file.write(reinterpret_cast<const char*>(&frame.isDual), sizeof(bool));
        file.write(reinterpret_cast<const char*>(&frame.isMirrored), sizeof(bool));
        file.write(reinterpret_cast<const char*>(&frame.onGround), sizeof(bool));
        file.write(reinterpret_cast<const char*>(&frame.onCeiling), sizeof(bool));
        file.write(reinterpret_cast<const char*>(&frame.died), sizeof(bool));
        // Write TickInput (presses, held)
        file.write(reinterpret_cast<const char*>(&frame.input.presses), sizeof(uint8_t));
        file.write(reinterpret_cast<const char*>(&frame.input.held), sizeof(bool));
    }

    return file.good();
}

// Export replay to JSON format (human readable)
bool exportReplayJson(const ReplayData& replay, const std::string& path) {
    std::ofstream file(path);
    if (!file) return false;

    file << "{\n";
    file << "  \"version\": " << replay.version << ",\n";
    file << "  \"levelId\": " << replay.levelId << ",\n";
    file << "  \"levelName\": \"" << replay.levelName << "\",\n";
    file << "  \"attempt\": " << replay.attempt << ",\n";
    file << "  \"timestamp\": " << replay.timestamp << ",\n";
    file << "  \"frameCount\": " << replay.frames.size() << ",\n";
    file << "  \"frames\": [\n";

    for (size_t i = 0; i < replay.frames.size(); ++i) {
        const auto& f = replay.frames[i];
        file << "    {\n";
        file << "      \"tick\": " << f.tick << ",\n";
        file << "      \"x\": " << std::fixed << std::setprecision(6) << f.x << ",\n";
        file << "      \"y\": " << std::fixed << std::setprecision(6) << f.y << ",\n";
        file << "      \"rotation\": " << std::fixed << std::setprecision(6) << f.rotation << ",\n";
        file << "      \"xVel\": " << std::fixed << std::setprecision(6) << f.xVel << ",\n";
        file << "      \"yVel\": " << std::fixed << std::setprecision(6) << f.yVel << ",\n";
        file << "      \"gameMode\": " << static_cast<int>(f.gameMode) << ",\n";
        file << "      \"gravity\": " << (f.gravity ? "true" : "false") << ",\n";
        file << "      \"speed\": " << static_cast<int>(f.speed) << ",\n";
        file << "      \"size\": " << static_cast<int>(f.size) << ",\n";
        file << "      \"isDual\": " << (f.isDual ? "true" : "false") << ",\n";
        file << "      \"isMirrored\": " << (f.isMirrored ? "true" : "false") << ",\n";
        file << "      \"onGround\": " << (f.onGround ? "true" : "false") << ",\n";
        file << "      \"onCeiling\": " << (f.onCeiling ? "true" : "false") << ",\n";
        file << "      \"died\": " << (f.died ? "true" : "false") << ",\n";
        file << "      \"presses\": " << static_cast<int>(f.input.presses) << ",\n";
        file << "      \"held\": " << (f.input.held ? "true" : "false") << "\n";
        file << "    }";
        if (i < replay.frames.size() - 1) file << ",";
        file << "\n";
    }

    file << "  ]\n";
    file << "}\n";

    return file.good();
}

// Import replay from binary
bool importReplayBinary(const std::string& path, ReplayData& replay) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    file.read(reinterpret_cast<char*>(&replay.version), sizeof(float));
    file.read(reinterpret_cast<char*>(&replay.levelId), sizeof(int));

    int nameLen;
    file.read(reinterpret_cast<char*>(&nameLen), sizeof(int));
    replay.levelName.resize(nameLen);
    file.read(&replay.levelName[0], nameLen);

    file.read(reinterpret_cast<char*>(&replay.attempt), sizeof(int));
    file.read(reinterpret_cast<char*>(&replay.timestamp), sizeof(uint64_t));

    int frameCount;
    file.read(reinterpret_cast<char*>(&frameCount), sizeof(int));

    replay.frames.resize(frameCount);
    for (int i = 0; i < frameCount; ++i) {
        ReplayFrame& f = replay.frames[i];
        file.read(reinterpret_cast<char*>(&f.tick), sizeof(int));
        file.read(reinterpret_cast<char*>(&f.x), sizeof(float));
        file.read(reinterpret_cast<char*>(&f.y), sizeof(float));
        file.read(reinterpret_cast<char*>(&f.rotation), sizeof(float));
        file.read(reinterpret_cast<char*>(&f.xVel), sizeof(float));
        file.read(reinterpret_cast<char*>(&f.yVel), sizeof(float));
        file.read(reinterpret_cast<char*>(&f.gameMode), sizeof(int8_t));
        file.read(reinterpret_cast<char*>(&f.gravity), sizeof(bool));
        file.read(reinterpret_cast<char*>(&f.speed), sizeof(int8_t));
        file.read(reinterpret_cast<char*>(&f.size), sizeof(int8_t));
        file.read(reinterpret_cast<char*>(&f.isDual), sizeof(bool));
        file.read(reinterpret_cast<char*>(&f.isMirrored), sizeof(bool));
        file.read(reinterpret_cast<char*>(&f.onGround), sizeof(bool));
        file.read(reinterpret_cast<char*>(&f.onCeiling), sizeof(bool));
        file.read(reinterpret_cast<char*>(&f.died), sizeof(bool));
        // Read TickInput (presses, held)
        file.read(reinterpret_cast<char*>(&f.input.presses), sizeof(uint8_t));
        file.read(reinterpret_cast<char*>(&f.input.held), sizeof(bool));
    }

    return file.good();
}

// Convert replay to input schedule for playback
std::vector<TickInput> replayToInputSchedule(const ReplayData& replay) {
    std::vector<TickInput> schedule;
    schedule.reserve(replay.frames.size());

    for (const auto& frame : replay.frames) {
        schedule.push_back(frame.input);
    }

    return schedule;
}

// Validate replay by re-simulating
bool validateReplay(const ReplayData& replay,
                    const LevelData& levelData,
                    PhysicsSimulator* physicsSim,
                    float tolerance) {
    PlayerState state = levelData.getStartPosition();
    state.reset();

    // Skip initial frame (tick 0)
    for (size_t i = 1; i < replay.frames.size(); ++i) {
        const auto& frame = replay.frames[i];

        auto result = physicsSim->step(state, frame.input, frame.input.held, physicsSim->getPhysicsDt());

        if (result.died) return false;

        // Check position matches
        float dx = std::abs(state.x - frame.x);
        float dy = std::abs(state.y - frame.y);
        if (dx > tolerance || dy > tolerance) {
            return false;
        }
    }

    return true;
}

} // namespace replay_gen

} // namespace gdautobot
