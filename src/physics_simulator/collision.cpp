// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <limits>

#include "collision.hpp"
#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

namespace collision {

CollisionResult checkPlayerCollision(const PlayerState& state, const LevelData& levelData) {
    CollisionResult result;
    result.died = false;
    result.hitGround = false;
    result.hitCeiling = false;
    result.hitWall = false;
    result.normal = {0, 0};
    result.penetration = 0.0f;

    if (!levelData.hasObjects()) return result;

    float playerRadius = state.getEffectiveSize() * 7.5f;
    cocos2d::CCRect playerBox(state.x - playerRadius, state.y - playerRadius,
                              playerRadius * 2, playerRadius * 2);

    // Query nearby objects
    auto objects = levelData.queryObjectsAt(state.x, playerRadius + 50.0f);

    float minPenetration = std::numeric_limits<float>::infinity();
    cocos2d::CCPoint bestNormal = {0, 0};
    bool hitHazard = false;

    for (auto* obj : objects) {
        // Check if hazard based on type
        if (obj->type == ObjectType::Hazard || obj->slopeHazard) {
            // Hazard collision - instant death
            float dx = obj->position.x - state.x;
            float dy = obj->position.y - state.y;
            float dist = std::sqrt(dx*dx + dy*dy);
            float hazardRadius = std::max(obj->size.width, obj->size.height) / 2.0f;

            if (dist < playerRadius + hazardRadius - 0.5f) {
                hitHazard = true;
                result.died = true;
                result.deathPosition = cocos2d::CCPoint(state.x, state.y);
                result.deathVelocity = cocos2d::CCPoint(state.xVel, state.yVel);
                result.collisionType = CollisionType::Hazard;
                result.collidedObject = obj;
                return result;
            }
        }

        // Check if solid or platform based on type
        if (obj->type == ObjectType::Solid || obj->type == ObjectType::Platform) {
            // Solid collision
            cocos2d::CCRect objBox = obj->getHitbox();

            if (playerBox.intersectsRect(objBox)) {
                // Calculate overlap
                float overlapX = 0, overlapY = 0;

                if (state.x < objBox.getMidX()) {
                    overlapX = playerBox.getMaxX() - objBox.getMinX();
                } else {
                    overlapX = playerBox.getMinX() - objBox.getMaxX();
                }

                if (state.y < objBox.getMidY()) {
                    overlapY = playerBox.getMaxY() - objBox.getMinY();
                } else {
                    overlapY = playerBox.getMinY() - objBox.getMaxY();
                }

                float absOverlapX = std::abs(overlapX);
                float absOverlapY = std::abs(overlapY);

                if (absOverlapX < absOverlapY) {
                    // Horizontal collision (wall)
                    if (absOverlapX < minPenetration) {
                        minPenetration = absOverlapX;
                        bestNormal = {overlapX > 0 ? -1 : 1, 0};
                        result.hitWall = true;
                        result.hitGround = false;
                        result.hitCeiling = false;
                    }
                } else {
                    // Vertical collision (ground/ceiling)
                    if (absOverlapY < minPenetration) {
                        minPenetration = absOverlapY;
                        bestNormal = {0, overlapY > 0 ? -1 : 1};
                        if (overlapY > 0) {
                            result.hitGround = true;
                            result.hitCeiling = false;
                        } else {
                            result.hitCeiling = true;
                            result.hitGround = false;
                        }
                        result.hitWall = false;
                    }
                }

                result.collisionType = CollisionType::Solid;
                result.collidedObject = obj;
            }
        }
    }

    if (hitHazard) {
        return result;
    }

    if (minPenetration != std::numeric_limits<float>::infinity()) {
        result.normal = bestNormal;
        result.penetration = minPenetration;
        result.died = false;
    }

    return result;
}

CollisionResult checkPlayerCollisionAt(const PlayerState& state, const LevelData& levelData,
                                        float testX, float testY) {
    // Create temporary state at test position
    PlayerState testState = state;
    testState.x = testX;
    testState.y = testY;
    return checkPlayerCollision(testState, levelData);
}

bool isOnGround(const PlayerState& state, const LevelData& levelData, float tolerance) {
    // Check slightly below player
    PlayerState testState = state;
    testState.y -= tolerance;
    auto result = checkPlayerCollision(testState, levelData);
    return result.hitGround;
}

bool isOnCeiling(const PlayerState& state, const LevelData& levelData, float tolerance) {
    PlayerState testState = state;
    testState.y += tolerance;
    auto result = checkPlayerCollision(testState, levelData);
    return result.hitCeiling;
}

bool isTouchingWall(const PlayerState& state, const LevelData& levelData, float tolerance, bool right) {
    PlayerState testState = state;
    testState.x += right ? tolerance : -tolerance;
    auto result = checkPlayerCollision(testState, levelData);
    return result.hitWall;
}

float getGroundHeight(const PlayerState& state, const LevelData& levelData, float maxDistance) {
    float playerRadius = state.getEffectiveSize() * 7.5f;

    for (float y = state.y - playerRadius; y >= state.y - maxDistance; y -= 5.0f) {
        PlayerState testState = state;
        testState.y = y;
        auto result = checkPlayerCollision(testState, levelData);
        if (result.hitGround) {
            return y + playerRadius;
        }
    }

    return -std::numeric_limits<float>::infinity();
}

float getCeilingHeight(const PlayerState& state, const LevelData& levelData, float maxDistance) {
    float playerRadius = state.getEffectiveSize() * 7.5f;

    for (float y = state.y + playerRadius; y <= state.y + maxDistance; y += 5.0f) {
        PlayerState testState = state;
        testState.y = y;
        auto result = checkPlayerCollision(testState, levelData);
        if (result.hitCeiling) {
            return y - playerRadius;
        }
    }

    return std::numeric_limits<float>::infinity();
}

std::vector<cocos2d::CCPoint> getCollisionPoints(const PlayerState& state, const LevelData& levelData) {
    std::vector<cocos2d::CCPoint> points;

    float playerRadius = state.getEffectiveSize() * 7.5f;
    auto objects = levelData.queryObjectsAt(state.x, playerRadius + 50.0f);

    for (auto* obj : objects) {
        if (obj->type == ObjectType::Solid || obj->type == ObjectType::Hazard || obj->type == ObjectType::Platform || obj->slopeHazard) {
            cocos2d::CCRect objBox = obj->getHitbox();
            cocos2d::CCRect playerBox(state.x - playerRadius, state.y - playerRadius,
                                      playerRadius * 2, playerRadius * 2);

            if (playerBox.intersectsRect(objBox)) {
                // Add intersection points
                float left = std::max(playerBox.getMinX(), objBox.getMinX());
                float right = std::min(playerBox.getMaxX(), objBox.getMaxX());
                float bottom = std::max(playerBox.getMinY(), objBox.getMinY());
                float top = std::min(playerBox.getMaxY(), objBox.getMaxY());

                if (left <= right && bottom <= top) {
                    points.push_back({(left + right) / 2, (bottom + top) / 2});
                }
            }
        }
    }

    return points;
}

bool checkSlopeCollision(const PlayerState& state, const LevelData& levelData,
                         float& outAngle, cocos2d::CCPoint& outNormal) {
    // Check for slope objects
    float playerRadius = state.getEffectiveSize() * 7.5f;
    auto objects = levelData.queryObjectsAt(state.x, playerRadius + 30.0f);

    for (auto* obj : objects) {
        if (obj->slopeHazard || obj->type == ObjectType::Slope) {
            // Simplified slope collision - check if player is on slope
            float dx = obj->position.x - state.x;
            float dy = obj->position.y - state.y;
            float dist = std::sqrt(dx*dx + dy*dy);

            if (dist < playerRadius + 20.0f) {
                outAngle = obj->rotation;
                outNormal = {std::sin(obj->rotation), std::cos(obj->rotation)};
                return true;
            }
        }
    }

    return false;
}

void resolveCollision(PlayerState& state, const CollisionResult& collision) {
    if (collision.died) return;

    float playerRadius = state.getEffectiveSize() * 7.5f;

    if (collision.hitGround) {
        state.y += collision.penetration;
        state.yVel = 0;
        state.onGround = true;
    } else if (collision.hitCeiling) {
        state.y -= collision.penetration;
        state.yVel = 0;
        state.onCeiling = true;
    } else if (collision.hitWall) {
        state.x += collision.normal.x * collision.penetration;
        state.xVel = 0;
        state.spiderOnWall = true;  // Use spiderOnWall for wall contact
    }
}

bool checkLineOfSight(const LevelData& levelData, const cocos2d::CCPoint& from,
                      const cocos2d::CCPoint& to, float thickness) {
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float dist = std::sqrt(dx*dx + dy*dy);

    if (dist < 0.1f) return true;

    int steps = static_cast<int>(dist / 10.0f) + 1;
    for (int i = 1; i < steps; ++i) {
        float t = static_cast<float>(i) / steps;
        float x = from.x + dx * t;
        float y = from.y + dy * t;

        auto objects = levelData.queryObjectsAt(x, thickness);
        for (auto* obj : objects) {
            if (obj->type == ObjectType::Solid) {
                cocos2d::CCRect objBox = obj->getHitbox();
                cocos2d::CCRect checkBox(x - thickness, y - thickness, thickness * 2, thickness * 2);
                if (checkBox.intersectsRect(objBox)) {
                    return false;
                }
            }
        }
    }

    return true;
}

// Check collision with a specific solid object (for checkCollision method)
CollisionResult checkSolidCollision(const PlayerState& state, const LevelObject* obj, float dt) {
    CollisionResult result;
    result.collided = false;
    result.died = false;
    result.hitGround = false;
    result.hitCeiling = false;
    result.hitWall = false;
    result.normal = {0, 0};
    result.penetration = 0.0f;
    result.collisionType = CollisionType::None;
    result.collidedObject = obj;

    if (!obj || obj->type != ObjectType::Solid) return result;

    float playerRadius = state.getEffectiveSize() * 7.5f;
    cocos2d::CCRect playerBox(state.x - playerRadius, state.y - playerRadius,
                              playerRadius * 2, playerRadius * 2);
    cocos2d::CCRect objBox = obj->getHitbox();

    if (playerBox.intersectsRect(objBox)) {
        result.collided = true;
        result.collisionType = CollisionType::Solid;
        result.collidedObject = obj;

        // Calculate overlap
        float overlapX = 0, overlapY = 0;

        if (state.x < objBox.getMidX()) {
            overlapX = playerBox.getMaxX() - objBox.getMinX();
        } else {
            overlapX = playerBox.getMinX() - objBox.getMaxX();
        }

        if (state.y < objBox.getMidY()) {
            overlapY = playerBox.getMaxY() - objBox.getMinY();
        } else {
            overlapY = playerBox.getMinY() - objBox.getMaxY();
        }

        float absOverlapX = std::abs(overlapX);
        float absOverlapY = std::abs(overlapY);

        if (absOverlapX < absOverlapY) {
            // Horizontal collision
            result.normal = {overlapX > 0 ? -1.0f : 1.0f, 0};
            result.penetration = absOverlapX;
            if (overlapX > 0) result.hitWall = true; else result.hitWall = true;
        } else {
            // Vertical collision
            result.normal = {0, overlapY > 0 ? -1.0f : 1.0f};
            result.penetration = absOverlapY;
            if (overlapY > 0) result.hitGround = true; else result.hitCeiling = true;
        }

        // Check if fatal (player is inside solid)
        if (result.penetration > playerRadius * 0.5f) {
            result.died = true;
            result.deathPosition = cocos2d::CCPoint(state.x, state.y);
            result.deathVelocity = cocos2d::CCPoint(state.xVel, state.yVel);
        }
    }

    return result;
}

} // namespace collision

} // namespace gdautobot
