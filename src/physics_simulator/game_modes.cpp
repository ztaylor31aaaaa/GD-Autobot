// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <utility>
#include <cmath>
#include <algorithm>

#include "physics_simulator/game_modes.hpp"
#include "physics_simulator/player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace physics_const {

// Calculate click window for orb/pad activation
// Returns pair of (earlyWindow, lateWindow) in ticks
std::pair<int, int> calculateClickWindow(const PlayerState& state, const LevelObject* orb) {
    if (!orb) return {0, 0};

    // Base click window in ticks at 240 TPS
    int earlyWindow = 2;
    int lateWindow = 2;

    // Orb type affects click window
    // OrbType enum: 0=Yellow, 1=Pink, 2=Red, 3=Blue, 4=Green, 5=Black, 6=White, 7=Dash
    int orbTypeInt = static_cast<int>(orb->orbType);
    switch (orbTypeInt) {
        case 0: // Yellow orb - standard window
            earlyWindow = 2;
            lateWindow = 2;
            break;
        case 1: // Pink orb - tighter window
            earlyWindow = 1;
            lateWindow = 1;
            break;
        case 2: // Red orb - slightly wider
            earlyWindow = 3;
            lateWindow = 2;
            break;
        case 3: // Blue orb - gravity flip, standard
            earlyWindow = 2;
            lateWindow = 2;
            break;
        case 4: // Green orb - dash, very tight
            earlyWindow = 1;
            lateWindow = 1;
            break;
        case 5: case 6: // Black/White gravity flip orbs
            earlyWindow = 2;
            lateWindow = 2;
            break;
        case 7: // Dash orb - tight window
            earlyWindow = 1;
            lateWindow = 1;
            break;
        default:
            earlyWindow = 2;
            lateWindow = 2;
            break;
    }

    // Speed portal affects click window
    float speedMult = 1.0f;
    if (state.speedMode >= 0 && state.speedMode < 5) {
        speedMult = physics_const::SPEED_MULTIPLIER[state.speedMode];
    }

    // Faster speed = tighter window
    earlyWindow = static_cast<int>(std::ceil(earlyWindow / speedMult));
    lateWindow = static_cast<int>(std::ceil(lateWindow / speedMult));

    // Game mode affects window
    // Vehicle modes (ship, bird, dart) have different timing
    int8_t mode = state.mode;
    if (mode == 1 || mode == 3 || mode == 4) { // Ship, Bird, Dart
        // Vehicle modes use hold mechanics, different timing
        earlyWindow = std::max(1, earlyWindow - 1);
        lateWindow = std::max(1, lateWindow - 1);
    }

    // Size affects window (mini = tighter)
    if (state.isMini) {
        earlyWindow = std::max(1, earlyWindow - 1);
        lateWindow = std::max(1, lateWindow - 1);
    }

    // Ensure minimum window
    earlyWindow = std::max(1, earlyWindow);
    lateWindow = std::max(1, lateWindow);

    return {earlyWindow, lateWindow};
}

} // namespace physics_const

} // namespace gdautobot