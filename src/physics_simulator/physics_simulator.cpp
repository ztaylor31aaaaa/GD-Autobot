// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <numbers>
#include <algorithm>
#include <limits>
#include <vector>
#include <array>
#include <cstdint>
#include <memory>

#include "physics_simulator.hpp"
#include "orb_pad_physics.hpp"
#include "portal_physics.hpp"
#include "collision.hpp"
#include "game_modes.hpp"
#include "easing.hpp"

namespace gdautobot {

// PhysicsSimulator implementation
PhysicsSimulator::PhysicsSimulator()
    : m_dualMode(false)
    , m_timeWarp(1.0f)
    , m_tps(240.0f)
    , m_physicsDt(physics_const::PHYSICS_DT)
    , m_killer{} {}

PhysicsSimulator::~PhysicsSimulator() = default;

void PhysicsSimulator::initialize(const LevelData& levelData) {
    m_levelData = levelData;
    m_player1.reset();
    m_player2.reset();
    m_killer = Killer{};
}

gdautobot::SimResult PhysicsSimulator::run(const PlayerState& initialState,
                  std::span<const TickInput> inputs,
                  int ticks,
                  bool buttonDown,
                  std::vector<TraceSample>* trace,
                  const PlayerState* otherState,
                  std::span<const TickInput> otherInputs,
                  bool otherDown,
                  bool eitherDeath) {
    SimResult result;
    PlayerState state = initialState;
    PlayerState other = otherState ? *otherState : PlayerState{};

    for (int i = 0; i < ticks && i < static_cast<int>(inputs.size()); ++i) {
        SimResult stepResult = step(state, inputs[i], buttonDown, m_physicsDt);

        if (trace) {
            TraceSample sample;
            sample.tick = i;
            sample.x = state.x;
            sample.y = state.y;
            sample.yVel = state.yVel;
            sample.xVel = state.xVel;
            sample.rotation = state.rotation;
            sample.onGround = state.onGround;
            sample.held = state.holding;
            sample.dead = state.dead;
            sample.upsideDown = state.upsideDown;
            sample.dual = m_dualMode;
            sample.mode = state.mode;
            sample.mini = state.mini;
            sample.speed = state.speed;
            sample.ring = state.onRing;
            trace->push_back(sample);
        }

        if (stepResult.died) {
            result.died = true;
            result.survived = i;
            break;
        }

        result.survived = i + 1;
    }

    result.x = state.x;
    result.y = state.y;
    result.simulated = result.survived;
    result.complete = state.completed;

    if (trace && !trace->empty()) {
        result.minY = trace->front().y;
        result.maxY = trace->front().y;
        for (const auto& s : *trace) {
            result.minY = std::min(result.minY, s.y);
            result.maxY = std::max(result.maxY, s.y);
        }
    }

    return result;
}

gdautobot::SimResult PhysicsSimulator::steer(const PlayerState& initialState,
                    int ticks,
                    bool buttonDown,
                    int lookahead,
                    std::vector<TickInput>& script,
                    const PlayerState* otherState,
                    std::span<const TickInput> otherInputs,
                    bool otherDown,
                    std::span<const TickInput> prefix) {
    // Steering simulation - simplified for pathfinding
    SimResult result;
    PlayerState state = initialState;

    // Apply prefix inputs
    for (size_t i = 0; i < prefix.size(); ++i) {
        step(state, prefix[i], buttonDown, m_physicsDt);
    }

    // Simple steering: try to find a path
    script.clear();
    script.resize(ticks);

    for (int i = 0; i < ticks; ++i) {
        // Try holding jump
        TickInput input;
        input.held = true;
        input.presses = 1;

        SimResult stepResult = step(state, input, buttonDown, m_physicsDt);

        if (stepResult.died) {
            // Try without jump
            input.held = false;
            input.presses = 0;
            stepResult = step(state, input, buttonDown, m_physicsDt);

            if (stepResult.died) {
                result.died = true;
                result.survived = i;
                break;
            }
        }

        script[i] = input;
        result.survived = i + 1;
    }

    result.x = state.x;
    result.y = state.y;
    result.simulated = result.survived;

    return result;
}

gdautobot::SimResult PhysicsSimulator::search(const PlayerState& initialState,
                     int ticks,
                     bool buttonDown,
                     int budget,
                     std::vector<TickInput>& script,
                     const PlayerState* otherState,
                     std::span<const TickInput> otherInputs,
                     bool otherDown) {
    // Search for surviving inputs - simplified
    return steer(initialState, ticks, buttonDown, 0, script, otherState, otherInputs, otherDown);
}

gdautobot::SimResult PhysicsSimulator::step(PlayerState& state, const TickInput& input, bool buttonDown, float dt) {
    SimResult result;
    result.simulated = 1;

    // Apply input
    applyInput(state, input, buttonDown);

    // Update physics
    updatePhysics(state, dt);

    // Check collisions
    checkCollisions(state, dt);

    // Handle portals
    handlePortals(state);

    // Handle orbs/pads
    handleOrbsPads(state);

    // Update rotation
    updateRotation(state, dt);

    // Clamp velocity
    clampVelocity(state);

    // Check death
    if (state.dead) {
        result.died = true;
        result.survived = 0;
    }

    result.x = state.x;
    result.y = state.y;

    return result;
}

const gdautobot::Killer& PhysicsSimulator::getLastKiller() const {
    return m_killer;
}

bool PhysicsSimulator::isDualMode() const {
    return m_dualMode;
}

void PhysicsSimulator::setDualMode(bool dual) {
    m_dualMode = dual;
}

void PhysicsSimulator::setTimeWarp(float warp) {
    m_timeWarp = std::clamp(warp, 0.1f, 10.0f);
}

float PhysicsSimulator::getTimeWarp() const {
    return m_timeWarp;
}

void PhysicsSimulator::setTPS(float tps) {
    m_tps = tps;
    m_physicsDt = 1.0f / tps * 60.0f;
}

float PhysicsSimulator::getPhysicsDt() const {
    return m_physicsDt;
}

gdautobot::PlayerState PhysicsSimulator::captureState() const {
    return m_player1;
}

void PhysicsSimulator::restoreState(const PlayerState& state) {
    m_player1 = state;
}

bool PhysicsSimulator::checkCollision(const PlayerState& state, const cocos2d::CCPoint& pos) const {
    PlayerState temp = state;
    temp.x = pos.x;
    temp.y = pos.y;

    for (const auto& obj : m_levelData.solids) {
        auto result = gdautobot::collision::checkSolidCollision(temp, &obj, m_physicsDt);
        if (result.collided && result.died) {
            return true;
        }
    }
    return false;
}

void PhysicsSimulator::predictTrajectory(const PlayerState& state, bool holding, int ticks, std::vector<cocos2d::CCPoint>& outPoints) const {
    PlayerState sim = state;
    TickInput input;
    input.held = holding;
    input.presses = holding ? 1 : 0;

    for (int i = 0; i < ticks; ++i) {
        // Simplified prediction
        sim.x += sim.xVel * m_physicsDt;
        sim.y += sim.yVel * m_physicsDt;
        outPoints.push_back({sim.x, sim.y});
    }
}

// Private methods

bool PhysicsSimulator::simulateTick(PlayerState& state, const TickInput& input, bool buttonDown) {
    return step(state, input, buttonDown, m_physicsDt).survived > 0;
}

void PhysicsSimulator::applyInput(PlayerState& state, const TickInput& input, bool buttonDown) {
    state.pressed = (input.presses & 1) != 0;
    state.released = !state.pressed && state.holding;
    state.holding = buttonDown && (input.presses & 1);

    if (state.mode == 8) {  // Platformer
        state.platformerLeft = (input.presses & 2) != 0;
        state.platformerRight = (input.presses & 4) != 0;
    }
}

void PhysicsSimulator::updatePhysics(PlayerState& state, float dt) {
    // Accumulate time
    state.time += dt;
    state.tick++;

    // Apply gravity
    float gravity = physics_const::BASE_GRAVITY * state.gravityMult * (state.upsideDown ? -1.0f : 1.0f);
    state.yVel += gravity * dt * state.speed;

    // Game mode specific physics
    switch (state.mode) {
        case 0: updateCubePhysics(state, dt); break;   // Cube
        case 1: updateShipPhysics(state, dt); break;   // Ship
        case 2: updateBallPhysics(state, dt); break;   // Ball
        case 3: updateBirdPhysics(state, dt); break;   // Bird
        case 4: updateDartPhysics(state, dt); break;   // Dart
        case 5: updateRobotPhysics(state, dt); break;  // Robot
        case 6: updateSpiderPhysics(state, dt); break; // Spider
        case 7: updateSwingPhysics(state, dt); break;  // Swing
        case 8: updatePlatformerPhysics(state, dt); break; // Platformer
    }

    // Apply velocity
    state.x += state.xVel * state.speed * dt;
    state.y += state.yVel * dt;
}

void PhysicsSimulator::checkCollisions(PlayerState& state, float dt) {
    // Check against solids
    for (const auto& obj : m_levelData.solids) {
        auto result = gdautobot::collision::checkSolidCollision(state, &obj, dt);
        if (result.collided) {
            if (result.died) {
                killPlayer(state, &obj);
                return;
            }
            gdautobot::collision::resolveCollision(state, result);
        }
    }

    // Check hazards - use level-wide check since no individual hazard check exists yet
    auto hazardResult = gdautobot::collision::checkPlayerCollision(state, m_levelData);
    if (hazardResult.collided && hazardResult.collisionType == gdautobot::collision::CollisionType::Hazard) {
        killPlayer(state, hazardResult.collidedObject);
        return;
    }

    // Check slopes - use level-wide check since no individual slope check exists yet
    float slopeAngle = 0.0f;
    cocos2d::CCPoint slopeNormal = {0, 0};
    bool onSlope = gdautobot::collision::checkSlopeCollision(state, m_levelData, slopeAngle, slopeNormal);
    if (onSlope) {
        // Handle slope collision
        gdautobot::collision::CollisionResult slopeResult;
        slopeResult.collided = true;
        slopeResult.collisionType = gdautobot::collision::CollisionType::Slope;
        slopeResult.normal = slopeNormal;
        gdautobot::collision::resolveCollision(state, slopeResult);
    }
}

void PhysicsSimulator::handlePortals(PlayerState& state) {
    for (const auto& portal : m_levelData.portals) {
        if (gdautobot::portal_physics::isEnteringPortal(state, &portal)) {
            gdautobot::portal_physics::applyPortal(state, portal.portalType);
            state.lastPortalId = portal.uniqueId;
        }
    }
}

void PhysicsSimulator::handleOrbsPads(PlayerState& state) {
    // Check orbs
    for (const auto& orb : m_levelData.orbs) {
        if (gdautobot::orb_physics::canActivateOrb(state, &orb)) {
            if (orb.orbType == OrbType::Dash || orb.orbType == OrbType::GravityDash) {
                gdautobot::dash_physics::startDash(state, &orb);
            } else {
                gdautobot::orb_physics::applyOrb(state, orb.orbType, state.holding);
            }
            state.onRing = true;
            state.ringType = static_cast<int>(orb.orbType) + 1;
            state.lastOrbId = orb.uniqueId;
        }
    }

    // Check pads
    for (const auto& pad : m_levelData.pads) {
        if (gdautobot::pad_physics::canActivatePad(state, &pad)) {
            gdautobot::pad_physics::applyPad(state, pad.padType);
            state.onPad = true;
            state.padType = static_cast<int>(pad.padType) + 1;
            state.lastPadId = pad.uniqueId;
        }
    }
}

void PhysicsSimulator::updateRotation(PlayerState& state, float dt) {
    if (state.mode == 1 || state.mode == 3 || state.mode == 4) {  // Vehicle modes
        float targetRot = 0.0f;
        if (state.holding) targetRot = 12.0f;
        else targetRot = -12.0f;

        if (state.upsideDown) targetRot = -targetRot;

        state.rotation = easing::lerpAngle(state.rotation, targetRot, 0.1f);
    }
}

void PhysicsSimulator::clampVelocity(PlayerState& state) {
    state.xVel = std::clamp(state.xVel, -physics_const::VELOCITY_CLAMP, physics_const::VELOCITY_CLAMP);
    state.yVel = std::clamp(state.yVel, -physics_const::VELOCITY_CLAMP, physics_const::VELOCITY_CLAMP);
}

// Game mode specific physics

void PhysicsSimulator::updateCubePhysics(PlayerState& state, float dt) {
    if (state.isOnGround()) {
        state.onGround = true;
        state.wasOnGround = true;
        state.yVel = 0.0f;
    } else {
        state.onGround = false;
    }

    if (state.pressed && state.isOnGround()) {
        float jumpHeight = game_mode::CubeParams::JUMP_HEIGHT * state.getEffectiveSize();
        float gravity = physics_const::BASE_GRAVITY * state.gravityMult;
        float vel = std::sqrt(2.0f * gravity * jumpHeight);
        if (state.upsideDown) vel = -vel;
        state.yVel = vel;
        state.onGround = false;
        state.wasOnGround = false;
    }
}

void PhysicsSimulator::updateShipPhysics(PlayerState& state, float dt) {
    float liftAccel = game_mode::ShipParams::LIFT_ACCEL * state.speed;
    float fallAccel = game_mode::ShipParams::FALL_ACCEL * state.speed;

    if (state.holding) {
        state.yVel += liftAccel * dt;
    } else {
        state.yVel -= fallAccel * dt;
    }

    state.yVel = std::clamp(state.yVel, -game_mode::ShipParams::MAX_FALL_VEL, game_mode::ShipParams::MAX_LIFT_VEL);
}

void PhysicsSimulator::updateBallPhysics(PlayerState& state, float dt) {
    if (state.isOnGround()) {
        state.onGround = true;
        state.wasOnGround = true;
        state.yVel = 0.0f;
    } else {
        state.onGround = false;
    }

    if (state.pressed && state.isOnGround()) {
        float jumpHeight = game_mode::BallParams::JUMP_HEIGHT * state.getEffectiveSize();
        float gravity = physics_const::BASE_GRAVITY * state.gravityMult;
        float vel = std::sqrt(2.0f * gravity * jumpHeight);
        if (state.upsideDown) vel = -vel;
        state.yVel = vel;
        state.onGround = false;
        state.wasOnGround = false;
    }
}

void PhysicsSimulator::updateBirdPhysics(PlayerState& state, float dt) {
    float boostAccel = game_mode::BirdParams::BOOST_ACCEL * state.speed;
    float fallAccel = game_mode::BirdParams::FALL_ACCEL * state.speed;

    if (state.holding) {
        state.yVel += boostAccel * dt;
        state.birdBoost += dt;
    } else {
        state.yVel -= fallAccel * dt;
        state.birdBoost = 0.0f;
    }

    state.yVel = std::clamp(state.yVel, -game_mode::BirdParams::MAX_FALL_VEL, game_mode::BirdParams::MAX_BOOST_VEL);
}

void PhysicsSimulator::updateDartPhysics(PlayerState& state, float dt) {
    float holdAccel = game_mode::DartParams::HOLD_ACCEL * state.speed;
    float releaseAccel = game_mode::DartParams::RELEASE_ACCEL * state.speed;

    if (state.holding) {
        state.yVel += holdAccel * dt;
    } else {
        state.yVel += releaseAccel * dt;
    }

    state.yVel = std::clamp(state.yVel, -game_mode::DartParams::MAX_Y_VEL, game_mode::DartParams::MAX_Y_VEL);
}

void PhysicsSimulator::updateRobotPhysics(PlayerState& state, float dt) {
    if (state.isOnGround()) {
        state.onGround = true;
        state.robotGrounded = true;
        state.yVel = 0.0f;
        state.robotJumpPhase = 0;
    } else {
        state.robotGrounded = false;
    }

    if (state.pressed && state.robotGrounded) {
        state.robotJumpPhase = 1;
        state.robotJumpTime = 0.0f;
        float jumpHeight = game_mode::RobotParams::JUMP_HEIGHT * state.getEffectiveSize();
        float gravity = physics_const::BASE_GRAVITY * state.gravityMult;
        float vel = std::sqrt(2.0f * gravity * jumpHeight);
        if (state.upsideDown) vel = -vel;
        state.yVel = vel;
        state.onGround = false;
    }

    if (state.robotJumpPhase > 0) {
        state.robotJumpTime += dt;
        if (state.robotJumpTime > game_mode::RobotParams::MAX_HOLD_TIME * dt) {
            state.robotJumpPhase = 0;
        }
    }
}

void PhysicsSimulator::updateSpiderPhysics(PlayerState& state, float dt) {
    if (state.spiderSwitchCooldown > 0) {
        state.spiderSwitchCooldown -= dt;
    }

    if (state.pressed && state.spiderSwitchCooldown <= 0) {
        // Switch gravity
        state.upsideDown = !state.upsideDown;
        state.gravityMult = state.upsideDown ? -1.0f : 1.0f;
        state.yVel = -state.yVel * 0.8f;
        state.spiderSwitchCooldown = game_mode::SpiderParams::SWITCH_COOLDOWN * dt;
        state.spiderOnWall = !state.spiderOnWall;
        state.spiderOnCeiling = !state.spiderOnCeiling;
    }
}

void PhysicsSimulator::updateSwingPhysics(PlayerState& state, float dt) {
    if (state.swingAttached) {
        // Pendulum physics
        float gravity = physics_const::BASE_GRAVITY * state.gravityMult;
        float angleAccel = -gravity / state.swingLength * std::sin(state.swingAngle * std::numbers::pi_v<float> / 180.0f);
        state.swingAngle += state.swingXVel * dt;
        state.swingXVel += angleAccel * dt;
        state.swingXVel *= game_mode::SwingParams::ANGLE_DAMPING;

        state.x = state.swingAnchor.x + state.swingLength * std::sin(state.swingAngle * std::numbers::pi_v<float> / 180.0f);
        state.y = state.swingAnchor.y - state.swingLength * std::cos(state.swingAngle * std::numbers::pi_v<float> / 180.0f);
    }
}

void PhysicsSimulator::updatePlatformerPhysics(PlayerState& state, float dt) {
    if (state.isOnGround()) {
        state.onGround = true;
        state.platformerCanJump = true;
        state.platformerJumps = 0;
        state.platformerCoyoteTime = game_mode::PlatformerParams::COYOTE_TIME * dt;
        state.yVel = 0.0f;
    } else {
        if (state.platformerCoyoteTime > 0) {
            state.platformerCoyoteTime -= dt;
        } else {
            state.platformerCanJump = false;
        }
    }

    // Horizontal movement
    float moveSpeed = state.isOnGround() ? game_mode::PlatformerParams::MOVE_SPEED : game_mode::PlatformerParams::AIR_MOVE_SPEED;
    moveSpeed *= state.speed;

    if (state.platformerLeft) state.xVel = -moveSpeed;
    else if (state.platformerRight) state.xVel = moveSpeed;
    else state.xVel *= 0.9f;  // Friction

    // Jump
    if (state.pressed && (state.platformerCanJump || state.platformerJumps < game_mode::PlatformerParams::MAX_AIR_JUMPS)) {
        float jumpHeight = game_mode::PlatformerParams::JUMP_HEIGHT * state.getEffectiveSize();
        float gravity = physics_const::BASE_GRAVITY * state.gravityMult;
        float vel = std::sqrt(2.0f * gravity * jumpHeight);
        if (state.upsideDown) vel = -vel;
        state.yVel = vel;
        state.platformerCanJump = false;
        state.platformerJumps++;
    }
}

// Orb/pad activation

bool PhysicsSimulator::activateOrb(PlayerState& state, const LevelObject* orb) {
    if (!orb || orb->type != ObjectType::Orb) return false;

    return gdautobot::orb_physics::applyOrb(state, orb->orbType, state.holding);
}

bool PhysicsSimulator::activatePad(PlayerState& state, const LevelObject* pad) {
    if (!pad || pad->type != ObjectType::Pad) return false;

    return gdautobot::pad_physics::applyPad(state, pad->padType);
}

// Portal transition

bool PhysicsSimulator::activatePortal(PlayerState& state, const LevelObject* portal) {
    if (!portal || portal->type != ObjectType::Portal) return false;

    return gdautobot::portal_physics::applyPortal(state, portal->portalType);
}

void PhysicsSimulator::switchMode(PlayerState& state, GameMode newMode) {
    gdautobot::portal_physics::switchMode(state, newMode);
}

// Gravity flip

void PhysicsSimulator::flipGravity(PlayerState& state) {
    gdautobot::flipGravity(state);
}

// Dash ring

void PhysicsSimulator::startDash(PlayerState& state, const LevelObject* ring) {
    gdautobot::dash_physics::startDash(state, ring);
}

void PhysicsSimulator::updateDash(PlayerState& state, float dt) {
    gdautobot::dash_physics::updateDash(state, dt);
}

// Collision detection

int PhysicsSimulator::checkPlayerCollisions(PlayerState& state, float dt) {
    int collisions = 0;

    for (const auto& obj : m_levelData.solids) {
        auto result = gdautobot::collision::checkSolidCollision(state, &obj, dt);
        if (result.collided) {
            collisions++;
            if (result.died) {
                killPlayer(state, &obj);
            } else {
                gdautobot::collision::resolveCollision(state, result);
            }
        }
    }

    return collisions;
}

int PhysicsSimulator::collidedWithObject(PlayerState& state, float dt, const LevelObject* obj) {
    auto result = gdautobot::collision::checkSolidCollision(state, obj, dt);
    if (result.collided) {
        if (result.died) {
            killPlayer(state, obj);
        } else {
            gdautobot::collision::resolveCollision(state, result);
        }
        return 1;
    }
    return 0;
}

int PhysicsSimulator::collidedWithSlope(PlayerState& state, float dt, const LevelObject* slope) {
    // Use level-wide slope check since no individual slope check exists
    float slopeAngle = 0.0f;
    cocos2d::CCPoint slopeNormal = {0, 0};
    bool onSlope = gdautobot::collision::checkSlopeCollision(state, m_levelData, slopeAngle, slopeNormal);
    if (onSlope) {
        gdautobot::collision::CollisionResult slopeResult;
        slopeResult.collided = true;
        slopeResult.collisionType = gdautobot::collision::CollisionType::Slope;
        slopeResult.normal = slopeNormal;
        slopeResult.collidedObject = slope;
        gdautobot::collision::resolveCollision(state, slopeResult);
        return 1;
    }
    return 0;
}

bool PhysicsSimulator::checkGroundCollision(PlayerState& state, float dt) {
    float groundY = gdautobot::collision::getGroundHeight(state, m_levelData);
    if (groundY > -std::numeric_limits<float>::infinity()) {
        if (state.y - groundY < 5.0f * state.getEffectiveSize()) {
            state.y = groundY + state.getEffectiveSize() * 7.5f;
            state.yVel = 0;
            state.onGround = true;
            return true;
        }
    }
    return false;
}

// Death handling

void PhysicsSimulator::killPlayer(PlayerState& state, const LevelObject* obj) {
    state.dead = true;
    state.deathTick = state.tick;
    state.killerId = obj ? obj->uniqueId : 0;

    m_killer.valid = true;
    m_killer.id = obj ? obj->objectId : 0;
    m_killer.uid = obj ? obj->uniqueId : 0;
    m_killer.type = obj ? static_cast<int>(obj->type) : 0;
    m_killer.x = obj ? obj->position.x : state.x;
    m_killer.y = obj ? obj->position.y : state.y;
    m_killer.tick = state.tick;
    m_killer.certainty = Killer::Certainty::Certain;
}

bool PhysicsSimulator::isDead(const PlayerState& state) const {
    return state.dead;
}

// Helpers

float PhysicsSimulator::getJumpHeight(const PlayerState& state, OrbType orbType) const {
    float baseHeight = 9.5f;
    if (static_cast<int>(orbType) >= 0 && static_cast<int>(orbType) < 9) {
        baseHeight = physics_const::BASE_JUMP_HEIGHT[static_cast<int>(orbType)];
    }
    return baseHeight * state.getJumpMultiplier(orbType) * state.getEffectiveSize();
}

float PhysicsSimulator::getPadHeight(const PlayerState& state, PadType padType) const {
    float baseHeight = 9.5f;
    if (static_cast<int>(padType) >= 0 && static_cast<int>(padType) < 3) {
        baseHeight = physics_const::BASE_PAD_HEIGHT[static_cast<int>(padType)];
    }
    return baseHeight * state.getPadMultiplier(padType) * state.getEffectiveSize();
}

cocos2d::CCRect PhysicsSimulator::getPlayerHitbox(const PlayerState& state) const {
    return state.getHitbox();
}

cocos2d::CCRect PhysicsSimulator::getPlayerInnerHitbox(const PlayerState& state) const {
    return state.getInnerHitbox();
}

} // namespace gdautobot
