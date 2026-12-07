#include "math/TriggerProcessor.hpp"

#include <algorithm>
#include <cmath>

namespace fc27 {

float TriggerProcessor::process(float value, const TriggerSettings& settings) noexcept {
  value = std::clamp(value, 0.0f, 1.0f);
  const float deadzone = std::clamp(settings.deadzone, 0.0f, 0.95f);
  if (value <= deadzone) {
    return 0.0f;
  }

  float shaped = (value - deadzone) / (1.0f - deadzone);
  shaped = std::pow(shaped, std::clamp(settings.curve, 0.05f, 8.0f));
  const float anti = std::clamp(settings.antiDeadzone, 0.0f, 0.95f);
  shaped = anti + (1.0f - anti) * shaped;
  shaped *= std::clamp(settings.range, 0.0f, 1.0f);
  return std::clamp(shaped, 0.0f, 1.0f);
}

}  // namespace fc27
