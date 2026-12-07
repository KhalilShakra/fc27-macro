#pragma once

#include "core/Types.hpp"

namespace fc27 {

inline constexpr int kMaxSkillFrames = 8;

struct SkillKeyframe {
  int8_t x = 0;
  int8_t y = 0;
  uint16_t ms = 0;
  uint32_t buttons = 0;
  // 0 drives the right stick. 1 drives the left stick, which FC 27 uses for drag back.
  uint8_t stick = 0;
};

struct SkillDef {
  const char* name;
  uint8_t stars;
  uint8_t frameCount;
  SkillKeyframe frames[kMaxSkillFrames];
};

const SkillDef& skillDefinition(uint8_t id) noexcept;
const char* skillName(uint8_t id) noexcept;
uint8_t skillCount() noexcept;
uint8_t skillIdFromName(const char* name, uint8_t fallback) noexcept;
const char* skillDirectionName(int direction) noexcept;
const char* skillSetName(int set) noexcept;

}  // namespace fc27
