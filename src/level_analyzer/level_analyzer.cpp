// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <vector>

#include "level_analyzer.hpp"

namespace gdautobot {

// LevelObject implementation
LevelObject::LevelObject() = default;

LevelObject::LevelObject(int uid, ObjectType objType, const cocos2d::CCPoint& pos, const cocos2d::CCSize& sz)
    : uniqueId(uid), objectId(objType), type(objType), position(pos), size(sz) {}

cocos2d::CCRect LevelObject::getHitbox() const {
    return cocos2d::CCRect(
        position.x - size.width / 2,
        position.y - size.height / 2,
        size.width,
        size.height
    );
}

cocos2d::CCRect LevelObject::getInnerHitbox() const {
    // Inner hitbox is slightly smaller for collision precision
    float innerW = size.width * 0.8f;
    float innerH = size.height * 0.8f;
    return cocos2d::CCRect(
        position.x - innerW / 2,
        position.y - innerH / 2,
        innerW,
        innerH
    );
}

// LevelData implementation
LevelData::LevelData() = default;

LevelData::~LevelData() = default;

void LevelData::clear() {
    objects.clear();
    portals.clear();
    orbs.clear();
    pads.clear();
    triggers.clear();
    slopes.clear();
    hazards.clear();
    solids.clear();
    movingObjects.clear();
    portalChains.clear();
    objectsByX.clear();
    length = 0.0f;
    startPosition = {0, 0};
    isPlatformer = false;
    isDual = false;
    hasCoins = false;
    coinIds[0] = coinIds[1] = coinIds[2] = 0;
}

void LevelData::buildSpatialIndex(float bucketSize) {
    objectsByX.clear();
    for (size_t i = 0; i < objects.size(); ++i) {
        int bucket = static_cast<int>(objects[i].position.x / bucketSize);
        objectsByX[bucket].push_back(i);
    }
}

const std::vector<LevelObject*> LevelData::queryObjectsAt(float x, float radius) const {
    std::vector<LevelObject*> results;
    float radiusSq = radius * radius;
    for (const auto& obj : objects) {
        float dx = obj.position.x - x;
        if (dx * dx <= radiusSq) {
            results.push_back(const_cast<LevelObject*>(&obj));
        }
    }
    return results;
}

const std::vector<LevelObject*> LevelData::queryPortalsAhead(float x, float maxDist) const {
    std::vector<LevelObject*> results;
    for (const auto& portal : portals) {
        if (portal.position.x > x && portal.position.x - x <= maxDist) {
            results.push_back(const_cast<LevelObject*>(&portal));
        }
    }
    return results;
}

const std::vector<LevelObject*> LevelData::queryOrbsAt(float x, float y, float radius) const {
    std::vector<LevelObject*> results;
    float radiusSq = radius * radius;
    for (const auto& orb : orbs) {
        float dx = orb.position.x - x;
        float dy = orb.position.y - y;
        if (dx * dx + dy * dy <= radiusSq) {
            results.push_back(const_cast<LevelObject*>(&orb));
        }
    }
    return results;
}

const std::vector<LevelObject*> LevelData::queryPadsAt(float x, float y, float radius) const {
    std::vector<LevelObject*> results;
    float radiusSq = radius * radius;
    for (const auto& pad : pads) {
        float dx = pad.position.x - x;
        float dy = pad.position.y - y;
        if (dx * dx + dy * dy <= radiusSq) {
            results.push_back(const_cast<LevelObject*>(&pad));
        }
    }
    return results;
}

const LevelObject* LevelData::queryPortalAt(float x, float y) const {
    for (const auto& portal : portals) {
        float dx = portal.position.x - x;
        float dy = portal.position.y - y;
        if (std::abs(dx) < 20 && std::abs(dy) < 20) {
            return &portal;
        }
    }
    return nullptr;
}

PlayerState LevelData::getStartPosition() const {
    PlayerState state;
    state.x = startPosition.x;
    state.y = startPosition.y;
    state.mode = isPlatformer ? static_cast<int8_t>(GameMode::Platformer) : static_cast<int8_t>(GameMode::Cube);
    state.speed = 1.0f;
    state.sizeMult = physics_const::NORMAL_SIZE;
    state.gravityMult = 1.0f;
    state.upsideDown = false;
    state.mini = false;
    state.isDual = isDual;
    return state;
}

// LevelAnalyzer implementation
LevelAnalyzer::LevelAnalyzer() = default;

LevelAnalyzer::~LevelAnalyzer() = default;

bool LevelAnalyzer::analyzeLevel(GJBaseGameLayer* gameLayer) {
    if (!gameLayer) return false;

    m_levelData.clear();
    m_hasLevelData = false;

    extractObjects(gameLayer);
    categorizeObjects();
    buildPortalChains();
    detectLevelProperties(gameLayer);
    buildSpatialIndex();

    m_hasLevelData = true;
    return true;
}

void LevelAnalyzer::clear() {
    m_levelData.clear();
    m_hasLevelData = false;
}

ObjectType LevelAnalyzer::getObjectType(GameObject* obj) {
    if (!obj) return ObjectType::Unknown;

    int objId = obj->m_objectID;

    // Portal IDs
    if (objId >= 1330 && objId <= 1337) return ObjectType::Portal;

    // Orb IDs
    if (objId == 901 || objId == 912 || objId == 1335 || objId == 1336 || objId == 1337 || objId == 2330 || objId == 2331 || objId == 2332 || objId == 2333 || objId == 2334 || objId == 2335 || objId == 2336 || objId == 2337 || objId == 2338 || objId == 2339 || objId == 2340 || objId == 2341 || objId == 2342) {
        return ObjectType::Orb;
    }

    // Pad IDs
    if (objId == 904 || objId == 1268 || objId == 1334) return ObjectType::Pad;

    // Hazard IDs (spikes, etc.)
    if (objId == 1742 || objId == 1743 || objId == 1744 || objId == 1745 || objId == 1746 || objId == 1747 || objId == 1748 || objId == 1749 || objId == 1750) return ObjectType::Hazard;

    // Slope IDs
    if (objId >= 1770 && objId <= 1780) return ObjectType::Slope;

    // Trigger IDs
    if (objId >= 1000 && objId <= 1200) return ObjectType::Trigger;

    // Default to solid for most block-like objects
    return ObjectType::Solid;
}

PortalType LevelAnalyzer::getPortalType(GameObject* obj) {
    if (!obj) return PortalType::Unknown;

    int objId = obj->m_objectID;

    switch (objId) {
        case 1330: return PortalType::Cube;
        case 1331: return PortalType::Ship;
        case 1332: return PortalType::Ball;
        case 1333: return PortalType::Bird;
        case 1334: return PortalType::Dart;
        case 1335: return PortalType::Robot;
        case 1336: return PortalType::Spider;
        case 1337: return PortalType::Swing;
        case 1338: return PortalType::Speed;
        case 1339: return PortalType::Gravity;
        case 1340: return PortalType::Mirror;
        case 1341: return PortalType::Dual;
        case 1342: return PortalType::Mini;
        default: return PortalType::Unknown;
    }
}

OrbType LevelAnalyzer::getOrbType(GameObject* obj) {
    if (!obj) return OrbType::Unknown;

    int objId = obj->m_objectID;

    switch (objId) {
        case 901: return OrbType::Yellow;
        case 912: return OrbType::Pink;
        case 1335: return OrbType::Red;
        case 1336: return OrbType::Blue;
        case 1337: return OrbType::Green;
        case 2330: return OrbType::Drop;
        case 2331: return OrbType::Dash;
        case 2332: return OrbType::GravityDash;
        case 2333: return OrbType::Spider;
        case 2334: return OrbType::Custom;
        case 2335: return OrbType::Teleport;
        default: return OrbType::Unknown;
    }
}

PadType LevelAnalyzer::getPadType(GameObject* obj) {
    if (!obj) return PadType::Unknown;

    int objId = obj->m_objectID;

    switch (objId) {
        case 904: return PadType::Yellow;
        case 1268: return PadType::Pink;
        case 1334: return PadType::Red;
        default: return PadType::Unknown;
    }
}

GameMode LevelAnalyzer::getGameModeFromPortal(PortalType portal) {
    switch (portal) {
        case PortalType::Cube: return GameMode::Cube;
        case PortalType::Ship: return GameMode::Ship;
        case PortalType::Ball: return GameMode::Ball;
        case PortalType::Bird: return GameMode::Bird;
        case PortalType::Dart: return GameMode::Dart;
        case PortalType::Robot: return GameMode::Robot;
        case PortalType::Spider: return GameMode::Spider;
        case PortalType::Swing: return GameMode::Swing;
        default: return GameMode::Cube;
    }
}

cocos2d::CCRect LevelAnalyzer::getObjectHitbox(GameObject* obj) {
    if (!obj) return cocos2d::CCRect(0, 0, 0, 0);

    // Get object size from texture or default
    float width = obj->getContentSize().width * obj->getScaleX();
    float height = obj->getContentSize().height * obj->getScaleY();

    return cocos2d::CCRect(
        obj->getPositionX() - width / 2,
        obj->getPositionY() - height / 2,
        width,
        height
    );
}

cocos2d::CCRect LevelAnalyzer::getObjectInnerHitbox(GameObject* obj) {
    auto hitbox = getObjectHitbox(obj);
    hitbox.size.width *= 0.8f;
    hitbox.size.height *= 0.8f;
    hitbox.origin.x += hitbox.size.width * 0.1f;
    hitbox.origin.y += hitbox.size.height * 0.1f;
    return hitbox;
}

void LevelAnalyzer::extractObjects(GJBaseGameLayer* gameLayer) {
    if (!gameLayer) return;

    // GD 2.2091: use m_objects member directly
    auto objects = gameLayer->m_objects;
    if (!objects) return;

    int uid = 0;
    for (GameObject* gameObj : CCArrayExt<GameObject*>(objects)) {
        if (!gameObj) continue;

        LevelObject levelObj;
        levelObj.uniqueId = ++uid;
        levelObj.objectId = gameObj->m_objectID;
        levelObj.type = getObjectType(gameObj);
        levelObj.position = gameObj->getPosition();
        levelObj.size = gameObj->getContentSize() * gameObj->getScale();
        levelObj.rotation = gameObj->getRotation();
        levelObj.scale = gameObj->getScale();
        // GameObject in GD 2.2091 uses member variables for flipped state
        levelObj.flippedX = gameObj->m_isFlippedX;
        levelObj.flippedY = gameObj->m_isFlippedY;
        levelObj.zOrder = gameObj->getZOrder();
        levelObj.zLayer = gameObj->getZOrder();  // Use zOrder as zLayer fallback

        // Check if trigger
        levelObj.isTrigger = (levelObj.type == ObjectType::Trigger);
        if (levelObj.isTrigger) {
            levelObj.triggerId = gameObj->m_targetGroupID;
            levelObj.triggerType = gameObj->m_triggerType;
        }

        // Portal specific
        if (levelObj.type == ObjectType::Portal) {
            levelObj.portalType = getPortalType(gameObj);
        }

        // Orb specific
        if (levelObj.type == ObjectType::Orb) {
            levelObj.orbType = getOrbType(gameObj);
        }

        // Pad specific
        if (levelObj.type == ObjectType::Pad) {
            levelObj.padType = getPadType(gameObj);
        }

        m_levelData.objects.push_back(levelObj);
    }
}

void LevelAnalyzer::categorizeObjects() {
    for (const auto& obj : m_levelData.objects) {
        switch (obj.type) {
            case ObjectType::Portal:
                m_levelData.portals.push_back(obj);
                break;
            case ObjectType::Orb:
                m_levelData.orbs.push_back(obj);
                break;
            case ObjectType::Pad:
                m_levelData.pads.push_back(obj);
                break;
            case ObjectType::Trigger:
                m_levelData.triggers.push_back(obj);
                break;
            case ObjectType::Slope:
                m_levelData.slopes.push_back(obj);
                m_levelData.solids.push_back(obj);  // Slopes are also solid
                break;
            case ObjectType::Hazard:
                m_levelData.hazards.push_back(obj);
                break;
            case ObjectType::Solid:
                m_levelData.solids.push_back(obj);
                break;
            case ObjectType::Decoration:
            default:
                // Decorations and unknown are not added to special lists
                break;
        }

        // Track moving objects
        if (obj.isTrigger) {
            m_levelData.movingObjects.push_back(obj);
        }
    }

    // Sort by X position for spatial queries
    auto sortByX = [](const LevelObject& a, const LevelObject& b) {
        return a.position.x < b.position.x;
    };

    std::sort(m_levelData.portals.begin(), m_levelData.portals.end(), sortByX);
    std::sort(m_levelData.orbs.begin(), m_levelData.orbs.end(), sortByX);
    std::sort(m_levelData.pads.begin(), m_levelData.pads.end(), sortByX);
    std::sort(m_levelData.solids.begin(), m_levelData.solids.end(), sortByX);
    std::sort(m_levelData.hazards.begin(), m_levelData.hazards.end(), sortByX);
}

void LevelAnalyzer::buildPortalChains() {
    m_levelData.portalChains.clear();

    for (const auto& portal : m_levelData.portals) {
        LevelData::PortalChain chain;
        chain.x = portal.position.x;
        chain.type = portal.portalType;
        chain.speedMult = 1.0f;

        if (portal.portalType == PortalType::Speed) {
            // Speed portal - determine multiplier from object ID
            switch (portal.objectId) {
                case 1338: chain.speedMult = 0.5f; break;  // 0.5x
                case 1339: chain.speedMult = 0.75f; break; // 0.75x
                case 1340: chain.speedMult = 1.25f; break; // 1.25x
                case 1341: chain.speedMult = 1.5f; break;  // 1.5x
                case 1342: chain.speedMult = 2.0f; break;  // 2.0x
                default: chain.speedMult = 1.0f; break;
            }
        }

        m_levelData.portalChains.push_back(chain);
    }

    // Sort by X
    std::sort(m_levelData.portalChains.begin(), m_levelData.portalChains.end(),
              [](const PortalChain& a, const PortalChain& b) { return a.x < b.x; });
}

void LevelAnalyzer::detectLevelProperties(GJBaseGameLayer* gameLayer) {
    if (!gameLayer) return;

    // Check if platformer - use getLevelType or similar
    m_levelData.isPlatformer = (gameLayer->getLevelType() == GJGameLevel::LevelType::Platformer);

    // Check if dual mode
    m_levelData.isDual = gameLayer->m_isDualMode;

    // Find start position - use length member
    float maxX = 0.0f;
    float maxY = 0.0f;

    for (const auto& obj : m_levelData.objects) {
        if (obj.position.x > maxX) maxX = obj.position.x;
        if (obj.position.y > maxY) maxY = obj.position.y;

        // Check for start position (player 1)
        if (obj.objectId == 1 || obj.objectId == 2) {  // Player start objects
            // m_startPosition doesn't exist in header, skip
        }
    }

    m_levelData.length = maxX;
    // m_levelLength and m_levelHeight don't exist in header
}

void LevelAnalyzer::buildSpatialIndex() {
    m_levelData.buildSpatialIndex(100.0f);  // 100 unit buckets
}

} // namespace gdautobot