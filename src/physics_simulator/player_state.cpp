// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <numbers>
#include <algorithm>

#include "player_state.hpp"

namespace gdautobot {

PlayerState::PlayerState() {
    reset();
}

void PlayerState::reset() {
    x = 0.0f;
    y = 0.0f;
    xVel = 0.0f;
    yVel = 0.0f;
    rotation = 0.0f;
    rotationVel = 0.0f;
    gameMode = 0;
    gravity = 1;
    speed = 0;
    size = 0;
    isDual = false;
    isMirrored = false;
    onGround = false;
    onCeiling = false;
    onWall = false;
    holding = false;
    wasHolding = false;
    tick = 0;
    robotJumpTime = 0.0f;
    spiderTeleportCooldown = 0.0f;
    dashRingCooldown = 0.0f;
    lastOrbActivation = -1;
    lastPadActivation = -1;
    lastPortalActivation = -1;
}

cocos2d::CCPoint PlayerState::getPosition() const {
    return {x, y};
}

cocos2d::CCPoint PlayerState::getVelocity() const {
    return {xVel, yVel};
}

float PlayerState::getEffectiveSize() const {
    // Size 0 = normal (1.0), 1 = mini (0.6)
    return (size == 1) ? 0.6f : 1.0f;
}

float PlayerState::getEffectiveGravity() const {
    return gravity;
}

float PlayerState::getEffectiveSpeed() const {
    static const float speeds[5] = {1.0f, 1.2f, 1.4f, 1.7f, 2.0f};
    if (speed >= 0 && speed < 5) return speeds[speed];
    return 1.0f;
}

bool PlayerState::isUpsideDown() const {
    return gravity < 0;
}

bool PlayerState::isMini() const {
    return size == 1;
}

bool PlayerState::isDualMode() const {
    return isDual;
}

bool PlayerState::isMirrored() const {
    return isMirrored;
}

int8_t PlayerState::getGameMode() const {
    return gameMode;
}

void PlayerState::setGameMode(int8_t mode) {
    gameMode = mode;
}

void PlayerState::setGravity(int8_t g) {
    gravity = g;
}

void PlayerState::setSpeed(int8_t s) {
    speed = s;
}

void PlayerState::setSize(int8_t s) {
    size = s;
}

void PlayerState::setDual(bool dual) {
    isDual = dual;
}

void PlayerState::setMirrored(bool mirrored) {
    isMirrored = mirrored;
}

PlayerState PlayerState::copy() const {
    return *this;
}

void PlayerState::applyTo(GameObject* player) const {
    if (!player) return;
    player->setPosition({x, y});
    player->setRotation(rotation * 180.0f / std::numbers::pi_v<float>);
    // Apply other state...
}

void PlayerState::readFrom(const GameObject* player) {
    if (!player) return;
    x = player->getPositionX();
    y = player->getPositionY();
    rotation = player->getRotation() * std::numbers::pi_v<float> / 180.0f;
    // Read other state...
}

bool PlayerState::equals(const PlayerState& other, float tolerance) const {
    return std::abs(x - other.x) < tolerance &&
           std::abs(y - other.y) < tolerance &&
           std::abs(xVel - other.xVel) < tolerance &&
           std::abs(yVel - other.yVel) < tolerance &&
           std::abs(rotation - other.rotation) < tolerance &&
           gameMode == other.gameMode &&
           gravity == other.gravity &&
           speed == other.speed &&
           size == other.size &&
           isDual == other.isDual &&
           isMirrored == other.isMirrored;
}

std::string PlayerState::toString() const {
    char buffer[256];
    snprintf(buffer, sizeof(buffer),
             "PlayerState(tick=%d, pos=(%.1f,%.1f), vel=(%.1f,%.1f), rot=%.2f, mode=%d, grav=%d, speed=%d, size=%d, dual=%d, mirror=%d, ground=%d, ceil=%d)",
             tick, x, y, xVel, yVel, rotation, gameMode, gravity, speed, size,
             isDual, isMirrored, onGround, onCeiling);
    return buffer;
}

} // namespace gdautobot

