#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace fc27 {

inline uint8_t toDs4Axis(float value) noexcept {
  const float clamped = std::clamp(value, -1.0f, 1.0f);
  const int byte = static_cast<int>(std::lround((clamped + 1.0f) * 127.5f));
  return static_cast<uint8_t>(std::clamp(byte, 0, 255));
}

// Stick Y is +1 up in the processor and 0 up in a DualShock report.
inline uint8_t toDs4AxisY(float valueUpPositive) noexcept {
  return toDs4Axis(-valueUpPositive);
}

inline uint8_t toDs4Trigger(float value) noexcept {
  const int byte = static_cast<int>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
  return static_cast<uint8_t>(std::clamp(byte, 0, 255));
}

inline float fromRawAxisX(uint8_t raw) noexcept {
  return std::clamp((static_cast<float>(raw) - 128.0f) / 127.5f, -1.0f, 1.0f);
}

inline float fromRawAxisY(uint8_t raw) noexcept {
  return std::clamp((128.0f - static_cast<float>(raw)) / 127.5f, -1.0f, 1.0f);
}

inline float fromRawTrigger(uint8_t raw) noexcept {
  return static_cast<float>(raw) / 255.0f;
}

}  // namespace fc27
