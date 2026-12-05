// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <algorithm>
#include <optional>
#include <string>
#include <memory>
#include <chrono>

#include "input_scheduler.hpp"
#include "physics_simulator/physics_simulator.hpp"
#include "pathfinder/replay_gen.hpp"

namespace gdautobot {

namespace gameplay_executor {

InputScheduler::InputScheduler() = default;

InputSchedule InputScheduler::createSchedule(const SearchResult& result) {
    InputSchedule schedule;
    schedule.totalTicks = static_cast<int>(result.bestInputs.size());
    schedule.duration = schedule.totalTicks * (1.0f / 240.0f);
    schedule.inputs.reserve(result.bestInputs.size());

    for (size_t i = 0; i < result.bestInputs.size(); ++i) {
        ScheduledInput sInput;
        sInput.tick = static_cast<int>(i);
        sInput.input = result.bestInputs[i];
        sInput.isCritical = (sInput.input.presses & 1) != 0;  // Press is critical
        sInput.earliestTime = sInput.tick * (1.0f / 240.0f);
        sInput.latestTime = sInput.earliestTime + (1.0f / 240.0f);
        sInput.priority = sInput.isCritical ? 10 : 1;
        schedule.inputs.push_back(sInput);
    }

    m_schedule = schedule;
    m_currentIndex = 0;
    m_currentTime = 0.0f;

    calculateClickWindows(result);

    return schedule;
}

InputSchedule InputScheduler::createScheduleFromReplay(const ReplayData& replay) {
    auto scheduleInputs = replay_gen::replayToInputSchedule(replay);
    SearchResult result;
    result.bestInputs = scheduleInputs;
    return createSchedule(result);
}

std::optional<TickInput> InputScheduler::getNextInput(float currentTime) {
    if (isComplete()) return std::nullopt;

    // Find the next input based on current time
    while (m_currentIndex < static_cast<int>(m_schedule.inputs.size())) {
        const auto& sInput = m_schedule.inputs[m_currentIndex];
        if (currentTime >= sInput.earliestTime) {
            m_currentIndex++;
            return sInput.input;
        }
        break;
    }

    return std::nullopt;
}

std::vector<ScheduledInput> InputScheduler::peekInputs(int count, float currentTime) const {
    std::vector<ScheduledInput> result;
    int index = m_currentIndex;

    while (index < static_cast<int>(m_schedule.inputs.size()) && count > 0) {
        const auto& sInput = m_schedule.inputs[index];
        if (currentTime >= sInput.earliestTime || result.empty()) {
            result.push_back(sInput);
            count--;
        }
        index++;
    }

    return result;
}

void InputScheduler::advanceTime(float deltaTime) {
    m_currentTime += deltaTime;
}

void InputScheduler::reset() {
    m_currentIndex = 0;
    m_currentTime = 0.0f;
}

float InputScheduler::getProgress() const {
    if (m_schedule.inputs.empty()) return 1.0f;
    return static_cast<float>(m_currentIndex) / static_cast<float>(m_schedule.inputs.size());
}

int InputScheduler::getRemainingTicks() const {
    if (m_currentIndex >= static_cast<int>(m_schedule.inputs.size())) return 0;
    return m_schedule.totalTicks - m_schedule.inputs[m_currentIndex].tick;
}

bool InputScheduler::insertInput(int tick, const TickInput& input, bool critical) {
    if (tick < 0 || tick > m_schedule.totalTicks) return false;

    ScheduledInput sInput;
    sInput.tick = tick;
    sInput.input = input;
    sInput.isCritical = critical;
    sInput.earliestTime = tick * (1.0f / 240.0f);
    sInput.latestTime = sInput.earliestTime + (1.0f / 240.0f);
    sInput.priority = critical ? 10 : 1;

    // Find insertion point
    auto it = std::find_if(m_schedule.inputs.begin(), m_schedule.inputs.end(),
                          [tick](const ScheduledInput& si) { return si.tick >= tick; });
    m_schedule.inputs.insert(it, sInput);
    m_schedule.totalTicks = std::max(m_schedule.totalTicks, tick + 1);

    return true;
}

bool InputScheduler::removeInput(int tick) {
    auto it = std::find_if(m_schedule.inputs.begin(), m_schedule.inputs.end(),
                          [tick](const ScheduledInput& si) { return si.tick == tick; });
    if (it != m_schedule.inputs.end()) {
        m_schedule.inputs.erase(it);
        return true;
    }
    return false;
}

bool InputScheduler::modifyInput(int tick, const TickInput& input) {
    auto it = std::find_if(m_schedule.inputs.begin(), m_schedule.inputs.end(),
                          [tick](const ScheduledInput& si) { return si.tick == tick; });
    if (it != m_schedule.inputs.end()) {
        it->input = input;
        it->isCritical = (input.presses & 1) != 0;
        it->priority = it->isCritical ? 10 : 1;
        return true;
    }
    return false;
}

bool InputScheduler::validateSchedule(const InputSchedule& schedule) const {
    // Check for duplicate ticks
    std::vector<int> ticks;
    ticks.reserve(schedule.inputs.size());
    for (const auto& si : schedule.inputs) {
        ticks.push_back(si.tick);
    }
    std::sort(ticks.begin(), ticks.end());
    for (size_t i = 1; i < ticks.size(); ++i) {
        if (ticks[i] == ticks[i-1]) return false;
    }
    return true;
}

std::optional<ScheduledInput> InputScheduler::getInputAtTick(int tick) const {
    auto it = std::find_if(m_schedule.inputs.begin(), m_schedule.inputs.end(),
                          [tick](const ScheduledInput& si) { return si.tick == tick; });
    if (it != m_schedule.inputs.end()) return *it;
    return std::nullopt;
}

std::optional<ScheduledInput> InputScheduler::findNextCriticalInput(int fromTick) const {
    for (const auto& si : m_schedule.inputs) {
        if (si.tick >= fromTick && si.isCritical) {
            return si;
        }
    }
    return std::nullopt;
}

void InputScheduler::calculateClickWindows(const SearchResult& result) {
    m_clickWindows.clear();
    for (size_t i = 0; i < result.bestInputs.size(); ++i) {
        const auto& input = result.bestInputs[i];
        if ((input.presses & 1) != 0) {
            ClickWindow cw;
            cw.tick = static_cast<int>(i);
            cw.earlyWindow = 2;   // 2 ticks early
            cw.lateWindow = 1;    // 1 tick late
            cw.executed = false;
            m_clickWindows.push_back(cw);
        }
    }
}

void InputScheduler::calculateClickWindowsFromReplay(const ReplayData& replay) {
    auto scheduleInputs = replay_gen::replayToInputSchedule(replay);
    SearchResult result;
    result.bestInputs = scheduleInputs;
    calculateClickWindows(result);
}

// PrecisionInputScheduler implementation
PrecisionInputScheduler::PrecisionInputScheduler() = default;

std::vector<PrecisionInputScheduler::PrecisionInput> PrecisionInputScheduler::createPrecisionSchedule(const SearchResult& result) {
    std::vector<PrecisionInput> precisionSchedule;
    precisionSchedule.reserve(result.bestInputs.size());

    for (size_t i = 0; i < result.bestInputs.size(); ++i) {
        const auto& input = result.bestInputs[i];
        PrecisionInput pInput;
        pInput.tick = static_cast<int>(i);
        pInput.input = input;
        pInput.isOrbPadActivation = (input.presses & 1) != 0;  // Approximate

        // Calculate sub-tick offset based on click window
        // For orbs/pads, the optimal time is usually slightly before the tick boundary
        pInput.subTickOffset = pInput.isOrbPadActivation ? -0.1f : 0.0f;

        precisionSchedule.push_back(pInput);
    }

    m_precisionSchedule = precisionSchedule;
    m_precisionIndex = 0;
    return precisionSchedule;
}

std::optional<PrecisionInputScheduler::PrecisionInput> PrecisionInputScheduler::getNextPrecisionInput(float currentTime, float& outSubTickRemainder) {
    if (m_precisionIndex >= static_cast<int>(m_precisionSchedule.size())) {
        return std::nullopt;
    }

    const auto& pInput = m_precisionSchedule[m_precisionIndex];
    float targetTime = pInput.tick * (1.0f / 240.0f) + pInput.subTickOffset * (1.0f / 240.0f);

    if (currentTime >= targetTime) {
        outSubTickRemainder = currentTime - targetTime;
        m_precisionIndex++;
        return pInput;
    }

    outSubTickRemainder = targetTime - currentTime;
    return std::nullopt;
}

// InputQueue implementation
void InputQueue::enqueue(const TickInput& input, int targetTick) {
    QueuedInput qi;
    qi.targetTick = targetTick;
    qi.input = input;
    m_queue.push(qi);
}

std::optional<TickInput> InputQueue::dequeue(int currentTick) {
    if (m_queue.empty()) return std::nullopt;

    const auto& top = m_queue.top();
    if (top.targetTick <= currentTick) {
        TickInput input = top.input;
        m_queue.pop();
        return input;
    }

    return std::nullopt;
}

std::optional<TickInput> InputQueue::peek(int currentTick) const {
    if (m_queue.empty()) return std::nullopt;

    const auto& top = m_queue.top();
    if (top.targetTick <= currentTick) {
        return top.input;
    }

    return std::nullopt;
}

void InputQueue::clear() {
    while (!m_queue.empty()) m_queue.pop();
}

} // namespace gameplay_executor

} // namespace gdautobot
