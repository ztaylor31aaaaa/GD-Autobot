#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <cstdint>

namespace gdautobot {

// Orb types
enum class OrbType : int {
    Yellow = 0,      // Normal jump
    Pink = 1,        // Low jump
    Red = 2,         // High jump
    Blue = 3,        // Gravity flip
    Green = 4,       // Gravity flip + low jump
    Drop = 5,        // Downward boost
    Dash = 6,        // Dash ring
    GravityDash = 7,
    Spider = 8,
    Custom = 9,
    Teleport = 10,
    Unknown = -1
};

// Pad types
enum class PadType : int {
    Yellow = 0,      // Normal jump
    Pink = 1,        // Low jump
    Red = 2,         // High jump
    Unknown = -1
};

} // namespace gdautobot