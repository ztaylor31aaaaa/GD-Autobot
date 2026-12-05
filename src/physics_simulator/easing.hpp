#pragma once

// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cmath>
#include <string>

namespace gdautobot {

namespace easing {

// Easing functions used in Geometry Dash
// Based on GDSolver's easing implementation (MIT licensed)

// Linear
float linear(float t);

// Quadratic
float easeInQuad(float t);
float easeOutQuad(float t);
float easeInOutQuad(float t);

// Cubic
float easeInCubic(float t);
float easeOutCubic(float t);
float easeInOutCubic(float t);

// Quartic
float easeInQuart(float t);
float easeOutQuart(float t);
float easeInOutQuart(float t);

// Quintic
float easeInQuint(float t);
float easeOutQuint(float t);
float easeInOutQuint(float t);

// Sine
float easeInSine(float t);
float easeOutSine(float t);
float easeInOutSine(float t);

// Exponential
float easeInExpo(float t);
float easeOutExpo(float t);
float easeInOutExpo(float t);

// Circular
float easeInCirc(float t);
float easeOutCirc(float t);
float easeInOutCirc(float t);

// Back
float easeInBack(float t);
float easeOutBack(float t);
float easeInOutBack(float t);

// Elastic
float easeInElastic(float t);
float easeOutElastic(float t);
float easeInOutElastic(float t);

// Bounce
float easeInBounce(float t);
float easeOutBounce(float t);
float easeInOutBounce(float t);

// GD-specific easing functions

// Robot jump easing (custom curve)
float robotJumpEasing(float t);

// Spider switch easing
float spiderSwitchEasing(float t);

// Orb activation easing
float orbActivationEasing(float t);

// Portal transition easing
float portalTransitionEasing(float t);

// Ship rotation easing
float shipRotationEasing(float t);

// Wave angle easing
float waveAngleEasing(float t);

// Get easing function by name (for triggers)
float (*getEasingFunction(const std::string& name))(float);

// Apply easing to value
float applyEasing(float start, float end, float t, float (*ease)(float));

// Interpolate with easing
float lerpEased(float a, float b, float t, float (*ease)(float));

// Linear interpolation
float lerp(float a, float b, float t);

// Linear interpolation for angles (shortest path)
float lerpAngle(float a, float b, float t);

// GD's default easing (used for most movements)
float gdEase(float t);

// GD's orb easing (for orb trajectory)
float gdOrbEase(float t);

// GD's ship easing (for ship hold/release)
float gdShipEase(float t);

// GD's wave easing
float gdWaveEase(float t);

// GD's robot easing (for robot hold)
float gdRobotEase(float t);

// GD's spider easing (instant)
float gdSpiderEase(float t);

// GD's swing easing
float gdSwingEase(float t);

// Step function (for discrete ticks)
float step(float t, int steps);

// Smoothstep (cubic)
float smoothstep(float t);

// Smootherstep (quintic)
float smootherstep(float t);

} // namespace easing

} // namespace gdautobot