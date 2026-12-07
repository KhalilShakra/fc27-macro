#pragma once

#include "core/Types.hpp"

#include <cstddef>
#include <cstdint>

namespace fc27 {

// A hard cardinal flick on the right stick plays the skill in that slot.
// The sequence is rotated so its forward matches the way the left stick is running.
class SkillPlayer {
 public:
  void update(const SkillLoadout& loadout, float faceX, float faceY, float stickX, float stickY, uint32_t dtUs,
              float& outRx, float& outRy, float& outLx, float& outLy, uint32_t& buttons, char* status,
              std::size_t statusSize) noexcept;

 private:
  void begin(uint8_t skill, float faceX, float faceY) noexcept;

  bool armed_ = true;
  bool playing_ = false;
  bool charging_ = false;
  bool hasFacing_ = false;
  uint32_t chargeUs_ = 0;
  uint8_t skill_ = 0;
  uint8_t frame_ = 0;
  uint32_t frameUs_ = 0;
  float facingX_ = 0.0f;
  float facingY_ = 1.0f;
  float rightX_ = 1.0f;
  float rightY_ = 0.0f;
  float lastFaceX_ = 0.0f;
  float lastFaceY_ = 1.0f;
};

}  // namespace fc27
