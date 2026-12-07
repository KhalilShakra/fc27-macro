#pragma once

#include "core/Types.hpp"

#include <cstddef>

namespace fc27 {

// Steps advance from the 1 ms worker clock. The engine never sleeps and never
// allocates; a running macro only adds virtual buttons on top of the remap.
class MacroEngine {
 public:
  void update(const Profile& profile, uint32_t physicalButtons, float faceX, float faceY, uint32_t dtUs,
              uint32_t& added, uint32_t& suppress, float& outLx, float& outLy, float& outRx, float& outRy,
              char* status, std::size_t statusSize) noexcept;
  void reset() noexcept;

 private:
  struct Runtime {
    uint8_t step = 0;
    uint8_t phase = 0;
    uint8_t running = 0;
    uint8_t latched = 0;
    uint8_t prevTrigger = 0;
    uint32_t waitedUs = 0;
    float faceX = 0.0f;
    float faceY = 1.0f;
    float rightX = 1.0f;
    float rightY = 0.0f;
    uint8_t held[kButtonCount]{};
  };

  void stop(Runtime& runtime) noexcept;
  void arm(Runtime& runtime) noexcept;
  bool advance(const MacroSlot& slot, Runtime& runtime, int& hops) noexcept;

  Runtime runtime_[kMaxMacros]{};
  float lastFaceX_ = 0.0f;
  float lastFaceY_ = 1.0f;
  uint8_t hasFacing_ = 0;
};

}  // namespace fc27
