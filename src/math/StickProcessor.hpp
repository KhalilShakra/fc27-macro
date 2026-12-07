#pragma once

#include "core/Types.hpp"

namespace fc27 {

struct Vec2 {
  float x = 0.0f;
  float y = 0.0f;
};

// Radial deadzone, axial deadzone, outer clamp, anti-deadzone, and a
// magnitude curve. Angle is preserved so diagonal movement stays diagonal.
class StickProcessor {
 public:
  static Vec2 process(float x, float y, const StickSettings& settings) noexcept;
  static float shape(float magnitude, const StickSettings& settings) noexcept;
};

}  // namespace fc27
