#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <limits>
#include <cmath>

#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"
#include "game_modes.hpp"

namespace gdautobot {

namespace collision {

// Collision type enum
enum class CollisionType {
    None,
    Solid,
    Hazard,
    Slope,
    Platform,
    Orb,
    Pad,
    Portal
};

// Collision result
struct CollisionResult {
    bool collided = false;
    bool died = false;
    bool hitGround = false;
    bool hitCeiling = false;
    bool hitWall = false;
    cocos2d::CCPoint normal = {0, 0};
    float penetration = 0.0f;
    CollisionType collisionType = CollisionType::None;
    const LevelObject* collidedObject = nullptr;
    cocos2d::CCPoint deathPosition = {0, 0};
    cocos2d::CCPoint deathVelocity = {0, 0};
};

// Check collision between player and level
CollisionResult checkPlayerCollision(const PlayerState& state, const LevelData& levelData);

// Check collision at a specific test position
CollisionResult checkPlayerCollisionAt(const PlayerState& state, const LevelData& levelData,
                                        float testX, float testY);

// Ground/ceiling/wall checks
bool isOnGround(const PlayerState& state, const LevelData& levelData, float tolerance = 1.0f);
bool isOnCeiling(const PlayerState& state, const LevelData& levelData, float tolerance = 1.0f);
bool isTouchingWall(const PlayerState& state, const LevelData& levelData, float tolerance = 1.0f, bool right = true);

// Get ground/ceiling heights
float getGroundHeight(const PlayerState& state, const LevelData& levelData, float maxDistance = 100.0f);
float getCeilingHeight(const PlayerState& state, const LevelData& levelData, float maxDistance = 100.0f);

// Get collision points for debugging
std::vector<cocos2d::CCPoint> getCollisionPoints(const PlayerState& state, const LevelData& levelData);

// Slope collision
bool checkSlopeCollision(const PlayerState& state, const LevelData& levelData,
                         float& outAngle, cocos2d::CCPoint& outNormal);

// Resolve collision by applying push
void resolveCollision(PlayerState& state, const CollisionResult& collision);

// Line of sight check
bool checkLineOfSight(const LevelData& levelData, const cocos2d::CCPoint& from,
                      const cocos2d::CCPoint& to, float thickness = 5.0f);

// Check collision with a specific solid object (for checkCollision method)
CollisionResult checkSolidCollision(const PlayerState& state, const LevelObject* obj, float dt);

} // namespace collision

} // namespace gdautobot