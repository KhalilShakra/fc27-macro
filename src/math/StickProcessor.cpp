#include "math/StickProcessor.hpp"

#include <algorithm>
#include <cmath>

namespace fc27 {

float StickProcessor::shape(float magnitude, const StickSettings& settings) noexcept {
  const float input = std::clamp(magnitude, 0.0f, 1.0f);
  const float exponent = std::clamp(settings.curve, 0.05f, 8.0f);
  float curved = input;
  if (settings.curveType == CurveType::Dynamic) {
    const float smooth = input * input * (3.0f - 2.0f * input);
    curved = std::pow(smooth, exponent);
  } else {
    curved = std::pow(input, exponent);
  }

  const float anti = std::clamp(settings.antiDeadzone, 0.0f, 0.95f);
  float output = anti + (1.0f - anti) * curved;
  output *= std::max(settings.sensitivity, 0.0f);
  return std::clamp(output, 0.0f, 1.0f);
}

Vec2 StickProcessor::process(float x, float y, const StickSettings& settings) noexcept {
  x = std::clamp(x, -1.0f, 1.0f);
  y = std::clamp(y, -1.0f, 1.0f);
  if (settings.invertX) {
    x = -x;
  }
  if (settings.invertY) {
    y = -y;
  }

  // Keep the thumb's angle. An axial band only quiets a tiny stray axis while the
  // other axis is actually pushed, and it fades out instead of snapping to a cross.
  const float axial = std::clamp(settings.axialDeadzone, 0.0f, 0.9f);
  if (axial > 0.0f) {
    const float ax = std::fabs(x);
    const float ay = std::fabs(y);
    if (ax < axial && ay > axial * 2.0f) {
      x *= ax / axial;
    }
    if (ay < axial && ax > axial * 2.0f) {
      y *= ay / axial;
    }
  }

  const float magnitude = std::sqrt(x * x + y * y);
  const float inner = std::clamp(settings.innerDeadzone, 0.0f, 0.95f);
  float outer = std::clamp(settings.outerDeadzone, 0.05f, 1.0f);
  if (outer < inner + 0.001f) {
    outer = std::min(1.0f, inner + 0.001f);
  }
  if (magnitude <= inner || magnitude < 1.0e-5f) {
    return {};
  }

  const float remapped = magnitude >= outer ? 1.0f : (magnitude - inner) / (outer - inner);
  const float shaped = shape(remapped, settings);
  const float scale = shaped / magnitude;
  return {x * scale, y * scale};
}

}  // namespace fc27
