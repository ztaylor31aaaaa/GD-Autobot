// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <numbers>

#include "easing.hpp"

namespace gdautobot {

namespace easing {

// Linear interpolation
float lerp(float a, float b, float t) {
    return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
}

constexpr float PI = std::numbers::pi_v<float>;
constexpr float PI_2 = std::numbers::pi_v<float> / 2.0f;

// Linear interpolation for angles (shortest path)
float lerpAngle(float a, float b, float t) {
    float diff = b - a;
    // Normalize to [-PI, PI]
    while (diff > PI) diff -= 2 * PI;
    while (diff < -PI) diff += 2 * PI;
    return a + diff * std::clamp(t, 0.0f, 1.0f);
}

// Quadratic easing
float easeInQuad(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t;
}

float easeOutQuad(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t);
}

float easeInOutQuad(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
}

// Cubic easing
float easeInCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t;
}

float easeOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float f = 1.0f - t;
    return 1.0f - f * f * f;
}

float easeInOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - 4.0f * (1.0f - t) * (1.0f - t) * (1.0f - t);
}

// Quartic easing
float easeInQuart(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t * t;
}

float easeOutQuart(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float f = 1.0f - t;
    return 1.0f - f * f * f * f;
}

float easeInOutQuart(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 8.0f * t * t * t * t : 1.0f - 8.0f * (1.0f - t) * (1.0f - t) * (1.0f - t) * (1.0f - t);
}

// Quintic easing
float easeInQuint(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t * t * t;
}

float easeOutQuint(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    float f = 1.0f - t;
    return 1.0f - f * f * f * f * f;
}

float easeInOutQuint(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 16.0f * t * t * t * t * t : 1.0f - 16.0f * (1.0f - t) * (1.0f - t) * (1.0f - t) * (1.0f - t) * (1.0f - t);
}

// Sine easing
float easeInSine(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - std::cos(t * PI_2);
}

float easeOutSine(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return std::sin(t * PI_2);
}

float easeInOutSine(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 0.5f * (1.0f - std::cos(t * PI));
}

// Exponential easing
float easeInExpo(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t == 0.0f ? 0.0f : std::pow(2.0f, 10.0f * (t - 1.0f));
}

float easeOutExpo(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t == 1.0f ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * t);
}

float easeInOutExpo(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (t == 0.0f) return 0.0f;
    if (t == 1.0f) return 1.0f;
    return t < 0.5f
        ? 0.5f * std::pow(2.0f, 20.0f * t - 10.0f)
        : 1.0f - 0.5f * std::pow(2.0f, -20.0f * t + 10.0f);
}

// Circular easing
float easeInCirc(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - std::sqrt(1.0f - t * t);
}

float easeOutCirc(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return std::sqrt(1.0f - (1.0f - t) * (1.0f - t));
}

float easeInOutCirc(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f
        ? 0.5f * (1.0f - std::sqrt(1.0f - 4.0f * t * t))
        : 0.5f * (std::sqrt(1.0f - 4.0f * (1.0f - t) * (1.0f - t)) + 1.0f);
}

// Elastic easing
float easeInElastic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (t == 0.0f) return 0.0f;
    if (t == 1.0f) return 1.0f;
    return -std::pow(2.0f, 10.0f * (t - 1.0f)) * std::sin((t - 1.1f) * 5.0f * PI);
}

float easeOutElastic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (t == 0.0f) return 0.0f;
    if (t == 1.0f) return 1.0f;
    return std::pow(2.0f, -10.0f * t) * std::sin((t - 0.1f) * 5.0f * PI) + 1.0f;
}

float easeInOutElastic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (t == 0.0f) return 0.0f;
    if (t == 1.0f) return 1.0f;
    t *= 2.0f;
    if (t < 1.0f) {
        return -0.5f * std::pow(2.0f, 10.0f * (t - 1.0f)) * std::sin((t - 1.1f) * 5.0f * PI);
    }
    return 0.5f * std::pow(2.0f, -10.0f * (t - 1.0f)) * std::sin((t - 1.1f) * 5.0f * PI) + 1.0f;
}

// Back easing
float easeInBack(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float c1 = 1.70158f;
    const float c3 = c1 + 1.0f;
    return c3 * t * t * t - c1 * t * t;
}

float easeOutBack(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float c1 = 1.70158f;
    const float c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow(t - 1.0f, 3) + c1 * std::pow(t - 1.0f, 2);
}

float easeInOutBack(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float c1 = 1.70158f;
    const float c2 = c1 * 1.525f;
    return t < 0.5f
        ? 0.5f * std::pow(2.0f * t, 2) * ((c2 + 1.0f) * 2.0f * t - c2)
        : 0.5f * (std::pow(2.0f * t - 2.0f, 2) * ((c2 + 1.0f) * (2.0f * t - 2.0f) + c2) + 2.0f);
}

// Bounce easing
float easeInBounce(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - easeOutBounce(1.0f - t);
}

float easeOutBounce(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float n1 = 7.5625f;
    const float d1 = 2.75f;

    if (t < 1.0f / d1) {
        return n1 * t * t;
    } else if (t < 2.0f / d1) {
        return n1 * (t -= 1.5f / d1) * t + 0.75f;
    } else if (t < 2.5f / d1) {
        return n1 * (t -= 2.25f / d1) * t + 0.9375f;
    } else {
        return n1 * (t -= 2.625f / d1) * t + 0.984375f;
    }
}

float easeInOutBounce(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f
        ? 0.5f * easeInBounce(t * 2.0f)
        : 0.5f * easeOutBounce(t * 2.0f - 1.0f) + 0.5f;
}

// GD-specific easing functions

// GD's default easing (used for most movements)
float gdEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // GD uses a custom cubic-like curve
    return t * t * (3.0f - 2.0f * t); // Smoothstep
}

// GD's orb easing (for orb trajectory)
float gdOrbEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Orb motion uses quadratic ease-out
    return easeOutQuad(t);
}

// GD's ship easing (for ship hold/release)
float gdShipEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Ship uses exponential approach
    return 1.0f - std::exp(-5.0f * t);
}

// GD's wave easing
float gdWaveEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Wave uses linear for angular motion
    return t;
}

// GD's robot easing (for robot hold)
float gdRobotEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Robot hold uses quadratic
    return easeInOutQuad(t);
}

// GD's spider easing (instant)
float gdSpiderEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Spider is instant
    return t > 0 ? 1.0f : 0.0f;
}

// GD's swing easing
float gdSwingEase(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    // Swing uses sine
    return easeInOutSine(t);
}

// Step function (for discrete ticks)
float step(float t, int steps) {
    t = std::clamp(t, 0.0f, 1.0f);
    return std::floor(t * steps) / steps;
}

// Smoothstep (cubic)
float smoothstep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Smootherstep (quintic)
float smootherstep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t * (t * (6.0f * t - 15.0f) + 10.0f);
}

} // namespace easing

} // namespace gdautobot


