// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <numbers>
#include <algorithm>

#include "portal_physics.hpp"
#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "game_modes.hpp"

namespace gdautobot {

namespace portal_physics {

// Portal transition physics

void applyPortal(PlayerState& state, const LevelObject* portal, gdautobot::SimResult& result) {
    if (!portal || portal->type != ObjectType::Portal) return;

    bool changed = false;

    switch (portal->portalType) {
        case PortalType::Cube:
            if (state.gameMode != 0) {
                state.gameMode = 0;
                result.newMode = 0;
                changed = true;
            }
            break;
        case PortalType::Ship:
            if (state.gameMode != 1) {
                state.gameMode = 1;
                result.newMode = 1;
                changed = true;
            }
            break;
        case PortalType::Ball:
            if (state.gameMode != 2) {
                state.gameMode = 2;
                result.newMode = 2;
                changed = true;
            }
            break;
        case PortalType::Ufo:
            if (state.gameMode != 3) {
                state.gameMode = 3;
                result.newMode = 3;
                changed = true;
            }
            break;
        case PortalType::Wave:
            if (state.gameMode != 4) {
                state.gameMode = 4;
                result.newMode = 4;
                changed = true;
            }
            break;
        case PortalType::Robot:
            if (state.gameMode != 5) {
                state.gameMode = 5;
                result.newMode = 5;
                changed = true;
            }
            break;
        case PortalType::Spider:
            if (state.gameMode != 6) {
                state.gameMode = 6;
                result.newMode = 6;
                changed = true;
            }
            break;
        case PortalType::Swing:
            if (state.gameMode != 7) {
                state.gameMode = 7;
                result.newMode = 7;
                changed = true;
            }
            break;
        case PortalType::Platformer:
            if (state.gameMode != 8) {
                state.gameMode = 8;
                result.newMode = 8;
                changed = true;
            }
            break;
        case PortalType::Mini:
            if (state.size != 1) {
                state.size = 1;
                result.newSize = 1;
                changed = true;
            }
            break;
        case PortalType::Normal:
            if (state.size != 0) {
                state.size = 0;
                result.newSize = 0;
                changed = true;
            }
            break;
        case PortalType::Speed1:
            if (state.speed != 1) {
                state.speed = 1;
                result.newSpeed = 1;
                changed = true;
            }
            break;
        case PortalType::Speed2:
            if (state.speed != 2) {
                state.speed = 2;
                result.newSpeed = 2;
                changed = true;
            }
            break;
        case PortalType::Speed3:
            if (state.speed != 3) {
                state.speed = 3;
                result.newSpeed = 3;
                changed = true;
            }
            break;
        case PortalType::Speed4:
            if (state.speed != 4) {
                state.speed = 4;
                result.newSpeed = 4;
                changed = true;
            }
            break;
        case PortalType::GravityNormal:
            if (state.gravity != 1) {
                state.gravity = 1;
                result.newGravity = 1;
                changed = true;
            }
            break;
        case PortalType::GravityFlip:
            if (state.gravity != -1) {
                state.gravity = -1;
                result.newGravity = -1;
                changed = true;
            }
            break;
        case PortalType::GravityToggle:
            state.gravity *= -1;
            result.newGravity = state.gravity;
            changed = true;
            break;
        case PortalType::MirrorOn:
            if (!state.isMirrored) {
                state.isMirrored = true;
                changed = true;
            }
            break;
        case PortalType::MirrorOff:
            if (state.isMirrored) {
                state.isMirrored = false;
                changed = true;
            }
            break;
        case PortalType::DualOn:
            if (!state.isDual) {
                state.isDual = true;
                result.newDual = true;
                changed = true;
            }
            break;
        case PortalType::DualOff:
            if (state.isDual) {
                state.isDual = false;
                result.newDual = false;
                changed = true;
            }
            break;
        case PortalType::SoloOn:
            // Exit dual mode
            if (state.isDual) {
                state.isDual = false;
                result.newDual = false;
                changed = true;
            }
            break;
        case PortalType::SoloOff:
            break;
        default:
            break;
    }

    if (changed) {
        result.portalActivated = true;
        result.portalType = portal->portalType;

        // Apply immediate physics changes for mode portals
        if (isModePortal(portal->portalType)) {
            applyModeTransition(state, portal->portalType);
        }
    }
}

bool isModePortal(PortalType type) {
    return type >= PortalType::Cube && type <= PortalType::Platformer;
}

bool isSizePortal(PortalType type) {
    return type == PortalType::Mini || type == PortalType::Normal;
}

bool isSpeedPortal(PortalType type) {
    return type >= PortalType::Speed1 && type <= PortalType::Speed4;
}

bool isGravityPortal(PortalType type) {
    return type >= PortalType::GravityNormal && type <= PortalType::GravityToggle;
}

bool isMirrorPortal(PortalType type) {
    return type == PortalType::MirrorOn || type == PortalType::MirrorOff;
}

bool isDualPortal(PortalType type) {
    return type >= PortalType::DualOn && type <= PortalType::SoloOff;
}

void applyModeTransition(PlayerState& state, PortalType newMode) {
    // Reset velocity components that don't make sense in new mode
    switch (newMode) {
        case PortalType::Cube:
        case PortalType::Robot:
        case PortalType::Platformer:
            // Ground-based modes - reset Y velocity if coming from flight
            if (state.yVel != 0 && (state.gameMode == 1 || state.gameMode == 3)) {
                state.yVel = 0;
                state.onGround = true;
            }
            break;
        case PortalType::Ship:
        case PortalType::Ufo:
            // Flight modes - maintain Y velocity but adjust for gravity
            break;
        case PortalType::Ball:
        case PortalType::Spider:
            // Gravity flip modes - may need velocity adjustment
            break;
        case PortalType::Wave:
            // Wave - set initial rotation
            state.rotation = (state.gravity > 0) ? -0.6f : 0.6f;
            break;
        case PortalType::Swing:
            // Swing - set initial rotation
            state.rotation = (state.gravity > 0) ? 0 : std::numbers::pi_v<float>;
            break;
    }

    // Update rotation for new mode
    if (newMode == PortalType::Cube || newMode == PortalType::Robot ||
        newMode == PortalType::Platformer || newMode == PortalType::Ball ||
        newMode == PortalType::Spider) {
        state.rotation = (state.gravity > 0) ? 0 : std::numbers::pi_v<float>;
    }
}

PortalChain findPortalChain(const LevelData& levelData, float startX, float endX) {
    PortalChain chain;
    chain.portals.clear();

    for (auto* portal : levelData.m_portals) {
        if (portal->position.x >= startX && portal->position.x <= endX) {
            PortalInfo info;
            info.portal = portal;
            info.type = portal->portalType;
            info.position = portal->position.x;
            info.priority = getPortalPriority(portal->portalType);
            chain.portals.push_back(info);
        }
    }

    // Sort by position
    std::sort(chain.portals.begin(), chain.portals.end(),
              [](const PortalInfo& a, const PortalInfo& b) {
                  return a.position < b.position;
              });

    return chain;
}

int getPortalPriority(PortalType type) {
    // Higher priority = applied last (overrides earlier)
    if (isModePortal(type)) return 100;
    if (isGravityPortal(type)) return 50;
    if (isSpeedPortal(type)) return 40;
    if (isSizePortal(type)) return 30;
    if (isMirrorPortal(type)) return 20;
    if (isDualPortal(type)) return 10;
    return 0;
}

PlayerState simulatePortalChain(const PlayerState& startState, const PortalChain& chain) {
    PlayerState state = startState;

    for (const auto& info : chain.portals) {
        // Create a dummy result to capture changes
        gdautobot::SimResult result;
        applyPortal(state, info.portal, result);
    }

    return state;
}

bool validatePortalChain(const PortalChain& chain) {
    // Check for conflicting portals at same position
    for (size_t i = 0; i < chain.portals.size(); ++i) {
        for (size_t j = i + 1; j < chain.portals.size(); ++j) {
            if (std::abs(chain.portals[i].position - chain.portals[j].position) < 5.0f) {
                // Same position - check for conflicts
                if (conflictingPortals(chain.portals[i].type, chain.portals[j].type)) {
                    return false;
                }
            }
        }
    }
    return true;
}

bool conflictingPortals(PortalType a, PortalType b) {
    // Two mode portals at same position
    if (isModePortal(a) && isModePortal(b)) return true;
    // Two size portals
    if (isSizePortal(a) && isSizePortal(b)) return true;
    // Two speed portals
    if (isSpeedPortal(a) && isSpeedPortal(b)) return true;
    // Gravity normal and flip
    if ((a == PortalType::GravityNormal && b == PortalType::GravityFlip) ||
        (a == PortalType::GravityFlip && b == PortalType::GravityNormal)) return true;
    // Mirror on and off
    if ((a == PortalType::MirrorOn && b == PortalType::MirrorOff) ||
        (a == PortalType::MirrorOff && b == PortalType::MirrorOn)) return true;
    // Dual on and off
    if ((a == PortalType::DualOn && b == PortalType::DualOff) ||
        (a == PortalType::DualOff && b == PortalType::DualOn)) return true;

    return false;
}

} // namespace portal_physics

} // namespace gdautobot

