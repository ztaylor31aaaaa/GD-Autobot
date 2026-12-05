#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <queue>

#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/pathfinder.hpp"
#include "pathfinder/replay_gen.hpp"

namespace gdautobot {

namespace gameplay_executor {

using replay_gen::ReplayData;

// Input scheduling for frame-accurate execution

struct ScheduledInput {
    int tick = 0;
    TickInput input;
    bool isCritical = false;       // Must execute exactly at this tick
    float earliestTime = 0.0f;     // Earliest execution time (seconds)
    float latestTime = 0.0f;       // Latest execution time (seconds)
    int priority = 0;              // Higher = more important
};

struct InputSchedule {
    std::vector<ScheduledInput> inputs;
    int totalTicks = 0;
    float duration = 0.0f;  // seconds
};

class InputScheduler {
public:
    InputScheduler();
    ~InputScheduler() = default;

    // Create schedule from search result
    InputSchedule createSchedule(const SearchResult& result);

    // Create schedule from replay data
    InputSchedule createScheduleFromReplay(const ReplayData& replay);

    // Get next input to execute
    std::optional<TickInput> getNextInput(float currentTime);

    // Peek at upcoming inputs
    std::vector<ScheduledInput> peekInputs(int count, float currentTime) const;

    // Advance time
    void advanceTime(float deltaTime);

    // Reset scheduler
    void reset();

    // Check if schedule is complete
    bool isComplete() const { return m_currentIndex >= static_cast<int>(m_schedule.inputs.size()); }

    // Get progress 0-1
    float getProgress() const;

    // Get remaining ticks
    int getRemainingTicks() const;

    // Modify schedule at runtime (for recovery)
    bool insertInput(int tick, const TickInput& input, bool critical = false);
    bool removeInput(int tick);
    bool modifyInput(int tick, const TickInput& input);

    // Schedule validation
    bool validateSchedule(const InputSchedule& schedule) const;

    // Get scheduled input at specific tick
    std::optional<ScheduledInput> getInputAtTick(int tick) const;

    // Find next critical input
    std::optional<ScheduledInput> findNextCriticalInput(int fromTick) const;

private:
    InputSchedule m_schedule;
    int m_currentIndex = 0;
    float m_currentTime = 0.0f;

    // Click window tracking for orbs/pads
public:
    struct ClickWindow {
        int tick = 0;
        int earlyWindow = 0;
        int lateWindow = 0;
        bool executed = false;
    };

    // Get click windows for visualization
    const std::vector<ClickWindow>& getClickWindows() const { return m_clickWindows; }

private:
    std::vector<ClickWindow> m_clickWindows;

    void calculateClickWindows(const SearchResult& result);
    void calculateClickWindowsFromReplay(const ReplayData& replay);
    float tickToTime(int tick) const { return tick * (1.0f / 240.0f); }
    int timeToTick(float time) const { return static_cast<int>(time * 240.0f); }
};

// Sub-tick precision input scheduler
class PrecisionInputScheduler : public InputScheduler {
public:
    PrecisionInputScheduler();

    // Schedule with sub-tick offsets
    struct PrecisionInput {
        int tick = 0;
        float subTickOffset = 0.0f;  // -0.5 to 0.5 (relative to tick boundary)
        TickInput input;
        bool isOrbPadActivation = false;
    };

    std::vector<PrecisionInput> createPrecisionSchedule(const SearchResult& result);

    // Get input with sub-tick precision
    std::optional<PrecisionInput> getNextPrecisionInput(float currentTime, float& outSubTickRemainder);

private:
    std::vector<PrecisionInput> m_precisionSchedule;
    int m_precisionIndex = 0;
};

// Input queue for buffering
class InputQueue {
public:
    void enqueue(const TickInput& input, int targetTick);
    std::optional<TickInput> dequeue(int currentTick);
    std::optional<TickInput> peek(int currentTick) const;
    void clear();
    bool empty() const { return m_queue.empty(); }
    size_t size() const { return m_queue.size(); }

private:
    struct QueuedInput {
        int targetTick;
        TickInput input;
        bool operator>(const QueuedInput& other) const {
            return targetTick > other.targetTick;
        }
    };
    std::priority_queue<QueuedInput, std::vector<QueuedInput>, std::greater<QueuedInput>> m_queue;
};

} // namespace gameplay_executor

} // namespace gdautobot