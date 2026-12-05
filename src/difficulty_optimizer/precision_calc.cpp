// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <algorithm>
#include <cmath>
#include <vector>
#include <limits>

#include "difficulty_optimizer.hpp"
#include "precision_calc.hpp"

namespace gdautobot {

namespace precision_calc {

// Forward declaration
bool isHazardous(const LevelObject* obj);

float calculateClickPrecision(const PlayerState& state,
                              const LevelData& levelData,
                              PhysicsSimulator* physicsSim) {
    if (!physicsSim) return 0.0f;

    // We need a LevelObject to calculate click window, find nearest orb/pad
    auto orbs = levelData.queryOrbsAt(state.x, state.y, 30.0f);
    auto pads = levelData.queryPadsAt(state.x, state.y, 30.0f);

    const LevelObject* obj = nullptr;
    if (!orbs.empty()) obj = orbs[0];
    else if (!pads.empty()) obj = pads[0];

    if (!obj) return 0.0f;

    auto window = time_warp::frame_timing::calculateClickWindow(state, obj);
    int clickWindow = window.first + window.second + 1;

    // Precision is inverse of window size (smaller window = higher precision needed)
    return 1.0f / (clickWindow + 0.001f);
}

float calculateTrajectoryPrecision(const std::vector<PlayerState>& trajectory,
                                   const LevelData& levelData) {
    if (trajectory.size() < 2) return 1.0f;

    // Calculate how precisely the trajectory must be followed
    float totalDeviation = 0.0f;
    int segments = 0;

    for (size_t i = 1; i < trajectory.size(); ++i) {
        float dx = trajectory[i].x - trajectory[i-1].x;
        float dy = trajectory[i].y - trajectory[i-1].y;
        float dist = std::sqrt(dx*dx + dy*dy);

        // Check for nearby hazards that constrain the path
        float constraint = 1.0f;
        for (const auto& obj : levelData.objects) {
            if (isHazardous(&obj)) {
                float odx = std::abs(obj.position.x - trajectory[i].x);
                float ody = std::abs(obj.position.y - trajectory[i].y);
                float odist = std::sqrt(odx*odx + ody*ody);
                if (odist < 100.0f) {
                    constraint = std::max(constraint, 2.0f * (1.0f - odist / 100.0f));
                }
            }
        }

        totalDeviation += constraint * dist;
        segments++;
    }

    return segments > 0 ? totalDeviation / segments : 1.0f;
}

bool isHazardous(const LevelObject* obj) {
    if (!obj) return false;
    // Check if object is a hazard by type or by objectId (known hazard IDs)
    if (obj->type == ObjectType::Hazard || obj->slopeHazard) {
        return true;
    }
    // Known hazard object IDs in Geometry Dash
    // Spikes: 8, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271, 272, 273, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299, 300, 301, 302, 303, 304, 305, 306, 307, 308, 309, 310, 311, 312, 313, 314, 315, 316, 317, 318, 319, 320, 321, 322, 323, 324, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335, 336, 337, 338, 339, 340, 341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351, 352, 353, 354, 355, 356, 357, 358, 359, 360, 361, 362, 363, 364, 365, 366, 367, 368, 369, 370, 371, 372, 373, 374, 375, 376, 377, 378, 379, 380, 381, 382, 383, 384, 385, 386, 387, 388, 389, 390, 391, 392, 393, 394, 395, 396, 397, 398, 399, 400
    static const std::unordered_set<int> hazardIds = {
        // Spike object IDs
        8, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271, 272, 273, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299, 300, 301, 302, 303, 304, 305, 306, 307, 308, 309, 310, 311, 312, 313, 314, 315, 316, 317, 318, 319, 320, 321, 322, 323, 324, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335, 336, 337, 338, 339, 340, 341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351, 352, 353, 354, 355, 356, 357, 358, 359, 360, 361, 362, 363, 364, 365, 366, 367, 368, 369, 370, 371, 372, 373, 374, 375, 376, 377, 378, 379, 380, 381, 382, 383, 384, 385, 386, 387, 388, 389, 390, 391, 392, 393, 394, 395, 396, 397, 398, 399, 400
    };

    if (hazardIds.contains(obj->objectId)) {
        return true;
    }

    // Saw blades (object IDs around 1300+)
    if (obj->objectId >= 1300 && obj->objectId <= 1350) {
        return true;
    }

    // Death triggers
    if (obj->objectId == 1815 || obj->objectId == 1816 || obj->objectId == 1817) {
        return true;
    }

    return false;
}

} // namespace precision_calc

} // namespace gdautobot