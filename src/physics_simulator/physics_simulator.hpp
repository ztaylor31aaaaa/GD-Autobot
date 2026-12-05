#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <vector>
#include <array>
#include <cstdint>
#include <cmath>
#include <limits>

#include <Geode/Geode.hpp>

#include "game_modes.hpp"
#include "collision.hpp"
#include "player_state.hpp"
#include "level_analyzer/level_analyzer.hpp"

namespace gdautobot {

// Input for a single tick
struct TickInput {
    uint8_t presses = 0;  // Bits: 0=jump, 1=left, 2=right (for platformer)
    bool held = false;    // Jump held at end of tick
};

// Result of a simulation run
struct SimResult {
    int survived = 0;           // Ticks survived
    bool died = false;
    bool complete = false;      // Reached end of level
    float x = 0.0f;
    float y = 0.0f;
    float minY = 0.0f;
    float maxY = 0.0f;
    bool goingLeft = false;
    int simulated = 0;          // Ticks simulated
    int branches = 0;           // Branch points tried
    bool dualDeath = false;     // Player 2 death (dual mode)
    bool otherDied = false;     // Other player died
    int otherSurvived = 0;      // Other player survival

    // Activation tracking
    bool orbActivated = false;
    OrbType orbType = OrbType::Unknown;
    bool padActivated = false;
    PadType padType = PadType::Unknown;
    bool dashActivated = false;

    // Portal tracking
    bool portalActivated = false;
    int portalType = 0;         // PortalType as int
    int newMode = -1;
    int newSize = -1;
    float newSpeed = -1.0f;
    int newGravity = 0;
    bool newDual = false;
    bool newMirror = false;

    // Collision tracking
    collision::CollisionResult collision;
};

// Trace sample for visualization/debugging
struct TraceSample {
    int tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    float yVel = 0.0f;
    float xVel = 0.0f;
    float rotation = 0.0f;
    bool onGround = false;
    bool held = false;
    bool dead = false;
    bool ring = false;
    bool upsideDown = false;
    bool dual = false;
    float x2 = 0.0f;
    float y2 = 0.0f;
    int8_t mode = 0;
    bool mini = false;
    float speed = 0.0f;
    int fired = 0;
    bool onRing = false;
};

// Killer info for debugging
struct Killer {
    bool valid = false;
    int id = 0;
    int uid = 0;
    int type = 0;
    float x = 0.0f, y = 0.0f;
    float rot = 0.0f;
    bool outerOb = false;
    cocos2d::CCRect rect;
    cocos2d::CCRect playerRect;
    cocos2d::CCRect playerInner;
    float playerRot = 0.0f;
    int tick = 0;
    enum class Certainty { Certain, Modeled, Uncertain } certainty = Certainty::Uncertain;
    bool movable = false;
    bool voidDeath = false;
};

// Physics constants are in game_modes.hpp (physics_const namespace)

// PhysicsSimulator - Pure C++ GD physics simulation
class PhysicsSimulator {
public:
    PhysicsSimulator();
    ~PhysicsSimulator();

    // Initialize with level data
    void initialize(const LevelData& levelData);

    // Run simulation with given inputs
    SimResult run(const PlayerState& initialState,
                  std::span<const TickInput> inputs,
                  int ticks,
                  bool buttonDown,
                  std::vector<TraceSample>* trace = nullptr,
                  const PlayerState* otherState = nullptr,
                  std::span<const TickInput> otherInputs = {},
                  bool otherDown = false,
                  bool eitherDeath = false);

    // Steering simulation (for pathfinding)
    SimResult steer(const PlayerState& initialState,
                    int ticks,
                    bool buttonDown,
                    int lookahead,
                    std::vector<TickInput>& script,
                    const PlayerState* otherState = nullptr,
                    std::span<const TickInput> otherInputs = {},
                    bool otherDown = false,
                    std::span<const TickInput> prefix = {});

    // Search for surviving inputs
    SimResult search(const PlayerState& initialState,
                     int ticks,
                     bool buttonDown,
                     int budget,
                     std::vector<TickInput>& script,
                     const PlayerState* otherState = nullptr,
                     std::span<const TickInput> otherInputs = {},
                     bool otherDown = false);

    // Single step simulation
    SimResult step(PlayerState& state, const TickInput& input, bool buttonDown, float dt);

    // Get last killer
    const Killer& getLastKiller() const;

    // Check if in dual mode
    bool isDualMode() const;
    void setDualMode(bool dual);

    // Time warp handling
    void setTimeWarp(float warp);
    float getTimeWarp() const;
    void setTPS(float tps);
    float getPhysicsDt() const;

    // Player state capture/restore
    PlayerState captureState() const;
    void restoreState(const PlayerState& state);

    // Check collision at position
    bool checkCollision(const PlayerState& state, const cocos2d::CCPoint& pos) const;

    // Get trajectory prediction for visualization
    void predictTrajectory(const PlayerState& state, bool holding, int ticks, std::vector<cocos2d::CCPoint>& outPoints) const;

private:
    LevelData m_levelData;
    PlayerState m_player1;
    PlayerState m_player2;
    bool m_dualMode = false;
    float m_timeWarp = 1.0f;
    float m_tps = 240.0f;
    float m_physicsDt = physics_const::PHYSICS_DT;
    Killer m_killer;

    // Internal simulation
    bool simulateTick(PlayerState& state, const TickInput& input, bool buttonDown);
    void applyInput(PlayerState& state, const TickInput& input, bool buttonDown);
    void updatePhysics(PlayerState& state, float dt);
    void checkCollisions(PlayerState& state, float dt);
    void handlePortals(PlayerState& state);
    void handleOrbsPads(PlayerState& state);
    void updateRotation(PlayerState& state, float dt);
    void clampVelocity(PlayerState& state);

    // Game mode specific physics
    void updateCubePhysics(PlayerState& state, float dt);
    void updateShipPhysics(PlayerState& state, float dt);
    void updateBallPhysics(PlayerState& state, float dt);
    void updateBirdPhysics(PlayerState& state, float dt);
    void updateDartPhysics(PlayerState& state, float dt);
    void updateRobotPhysics(PlayerState& state, float dt);
    void updateSpiderPhysics(PlayerState& state, float dt);
    void updateSwingPhysics(PlayerState& state, float dt);
    void updatePlatformerPhysics(PlayerState& state, float dt);

    // Orb/pad activation
    bool activateOrb(PlayerState& state, const LevelObject* orb);
    bool activatePad(PlayerState& state, const LevelObject* pad);

    // Portal transition
    bool activatePortal(PlayerState& state, const LevelObject* portal);
    void switchMode(PlayerState& state, GameMode newMode);

    // Gravity flip
    void flipGravity(PlayerState& state);

    // Dash ring
    void startDash(PlayerState& state, const LevelObject* ring);
    void updateDash(PlayerState& state, float dt);

    // Collision detection (ported from GDSolver)
    int checkPlayerCollisions(PlayerState& state, float dt);
    int collidedWithObject(PlayerState& state, float dt, const LevelObject* obj);
    int collidedWithSlope(PlayerState& state, float dt, const LevelObject* slope);
    bool checkGroundCollision(PlayerState& state, float dt);

    // Death handling
    void killPlayer(PlayerState& state, const LevelObject* obj);
    bool isDead(const PlayerState& state) const;

    // Helpers
    float getJumpHeight(const PlayerState& state, OrbType orbType) const;
    float getPadHeight(const PlayerState& state, PadType padType) const;
    cocos2d::CCRect getPlayerHitbox(const PlayerState& state) const;
    cocos2d::CCRect getPlayerInnerHitbox(const PlayerState& state) const;
};

} // namespace gdautobot