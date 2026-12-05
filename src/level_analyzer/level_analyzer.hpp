#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <vector>
#include <string>
#include <unordered_map>

#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/GJBaseGameLayer.hpp>

#include "physics_simulator/object_types.hpp"
#include "physics_simulator/player_state.hpp"

namespace gdautobot {

// Object types from Geometry Dash
enum class ObjectType : int {
    Solid = 0,
    Hazard = 1,
    Slope = 2,
    Portal = 3,
    Orb = 4,
    Pad = 5,
    Trigger = 6,
    Decoration = 7,
    Unknown = -1
};

// Game modes
enum class GameMode : int {
    Cube = 0,
    Ship = 1,
    Ball = 2,
    Bird = 3,  // UFO
    Dart = 4,  // Wave
    Robot = 5,
    Spider = 6,
    Swing = 7,
    Platformer = 8
};

// Portal types
enum class PortalType : int {
    Cube = 0,
    Ship = 1,
    Ball = 2,
    Bird = 3,
    Dart = 4,
    Robot = 5,
    Spider = 6,
    Swing = 7,
    Platformer = 8,
    Speed1 = 9,
    Speed2 = 10,
    Speed3 = 11,
    Speed4 = 12,
    GravityNormal = 13,
    GravityFlip = 14,
    GravityToggle = 15,
    MirrorOn = 16,
    MirrorOff = 17,
    DualOn = 18,
    DualOff = 19,
    SoloOn = 20,
    SoloOff = 21,
    Mini = 22,
    Normal = 23,
    Unknown = -1
};

// Legacy aliases (as constexpr variables, not enum members)
inline constexpr PortalType PortalType_Speed = PortalType::Speed1;
inline constexpr PortalType PortalType_Gravity = PortalType::GravityNormal;
inline constexpr PortalType PortalType_Mirror = PortalType::MirrorOn;
inline constexpr PortalType PortalType_Dual = PortalType::DualOn;

// OrbType and PadType are defined in physics_simulator/object_types.hpp

// Level object representation
struct LevelObject {
    int uniqueId = 0;
    int objectId = 0;
    ObjectType type = ObjectType::Unknown;
    cocos2d::CCPoint position{0, 0};
    cocos2d::CCSize size{0, 0};
    float rotation = 0.0f;
    float scale = 1.0f;
    bool flippedX = false;
    bool flippedY = false;
    int zOrder = 0;
    int zLayer = 0;
    bool isTrigger = false;
    int triggerId = 0;
    std::unordered_map<int, std::string> customKeys;  // For triggers

    // Portal specific
    PortalType portalType = PortalType::Unknown;
    float speedMultiplier = 1.0f;

    // Orb/Pad specific
    OrbType orbType = OrbType::Unknown;
    PadType padType = PadType::Unknown;
    bool multiActivate = false;
    bool isReverse = false;

    // Slope specific
    bool slopeUp = true;
    bool slopeHazard = false;

    // Trigger specific
    int triggerType = 0;
    std::vector<int> targetGroupIds;

    // Collision bounds (in level coordinates)
    cocos2d::CCRect getHitbox() const;
    cocos2d::CCRect getInnerHitbox() const;
};

// Complete level data for analysis
struct LevelData {
    std::string levelName;
    int levelId = 0;
    float length = 0.0f;  // In level units (x coordinate of end)
    std::vector<LevelObject> objects;
    std::vector<LevelObject> portals;
    std::vector<LevelObject> orbs;
    std::vector<LevelObject> pads;
    std::vector<LevelObject> triggers;
    std::vector<LevelObject> slopes;
    std::vector<LevelObject> hazards;
    std::vector<LevelObject> solids;
    std::vector<LevelObject> movingObjects;

    // Portal chains for speed/gravity calculation
    struct PortalChain {
        float x = 0;
        PortalType type = PortalType::Unknown;
        float speedMult = 1.0f;
    };
    std::vector<PortalChain> portalChains;

    // Level metadata
    bool isPlatformer = false;
    bool isDual = false;
    bool hasCoins = false;
    int coinIds[3] = {0, 0, 0};

    // Spatial indexing for fast queries
    std::unordered_map<int, std::vector<size_t>> objectsByX;  // Bucketed by x coordinate

    // Start position
    cocos2d::CCPoint startPosition{0, 0};

    void clear();
    void buildSpatialIndex(float bucketSize = 100.0f);
    const std::vector<LevelObject*> queryObjectsAt(float x, float radius) const;
    const std::vector<LevelObject*> queryPortalsAhead(float x, float maxDist) const;
    const std::vector<LevelObject*> queryOrbsAt(float x, float y, float radius) const;
    const std::vector<LevelObject*> queryPadsAt(float x, float y, float radius) const;
    const LevelObject* queryPortalAt(float x, float y) const;

    // Get player start position
    PlayerState getStartPosition() const;
};

// LevelAnalyzer - Reads and analyzes GD levels
class LevelAnalyzer {
public:
    LevelAnalyzer();
    ~LevelAnalyzer();

    // Analyze a level from PlayLayer
    bool analyzeLevel(GJBaseGameLayer* gameLayer);

    // Get analyzed level data
    const LevelData& getLevelData() const { return m_levelData; }
    bool hasLevelData() const { return m_hasLevelData; }

    // Clear current level data
    void clear();

    // Helper: get object type from GameObject
    static ObjectType getObjectType(GameObject* obj);
    static PortalType getPortalType(GameObject* obj);
    static OrbType getOrbType(GameObject* obj);
    static PadType getPadType(GameObject* obj);
    static GameMode getGameModeFromPortal(PortalType portal);

    // Helper: get hitbox from GameObject
    static cocos2d::CCRect getObjectHitbox(GameObject* obj);
    static cocos2d::CCRect getObjectInnerHitbox(GameObject* obj);

private:
    LevelData m_levelData;
    bool m_hasLevelData = false;

    void extractObjects(GJBaseGameLayer* gameLayer);
    void categorizeObjects();
    void buildPortalChains();
    void detectLevelProperties(GJBaseGameLayer* gameLayer);
    void buildSpatialIndex();
};

} // namespace gdautobot