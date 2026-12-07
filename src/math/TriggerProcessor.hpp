#pragma once

#include "core/Types.hpp"

namespace fc27 {

class TriggerProcessor {
 public:
  static float process(float value, const TriggerSettings& settings) noexcept;
};

}  // namespace fc27
