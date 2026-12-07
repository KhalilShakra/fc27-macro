#include "skills/SkillCatalog.hpp"

#include <cstring>

namespace fc27 {
namespace {

constexpr uint32_t hold(Button button) noexcept {
  return 1u << static_cast<uint32_t>(button);
}

constexpr SkillKeyframe stick(int x, int y, int ms, uint32_t buttons = 0, uint8_t which = 0) noexcept {
  return SkillKeyframe{static_cast<int8_t>(x), static_cast<int8_t>(y), static_cast<uint16_t>(ms), buttons, which};
}

// Stick space is +Y forward and +X to the player's right. The player rotates
// these into the direction the left stick is running.
constexpr SkillDef kSkills[] = {
    {"Ball roll right", 2, 1, {stick(100, 0, 170)}},
    {"Ball roll left", 2, 1, {stick(-100, 0, 170)}},
    {"Body feint right", 2, 2, {stick(100, 0, 70), stick(0, 0, 40)}},
    {"Body feint left", 2, 2, {stick(-100, 0, 70), stick(0, 0, 40)}},
    {"Stepover right", 2, 3, {stick(0, 100, 40), stick(70, 70, 40), stick(100, 0, 50)}},
    {"Stepover left", 2, 3, {stick(0, 100, 40), stick(-70, 70, 40), stick(-100, 0, 50)}},
    {"Reverse stepover right", 2, 3, {stick(100, 0, 40), stick(70, 70, 40), stick(0, 100, 50)}},
    {"Reverse stepover left", 2, 3, {stick(-100, 0, 40), stick(-70, 70, 40), stick(0, 100, 50)}},
    {"Heel to heel", 3, 2, {stick(0, 100, 55), stick(0, -100, 70)}},
    {"Roulette right", 3, 5, {stick(0, -100, 30), stick(70, -70, 30), stick(100, 0, 30), stick(70, 70, 30), stick(0, 100, 40)}},
    {"Roulette left", 3, 5, {stick(0, -100, 30), stick(-70, -70, 30), stick(-100, 0, 30), stick(-70, 70, 30), stick(0, 100, 40)}},
    {"Fake left, go right", 3, 5, {stick(-100, 0, 35), stick(-70, -70, 30), stick(0, -100, 30), stick(70, -70, 30), stick(100, 0, 40)}},
    {"Fake right, go left", 3, 5, {stick(100, 0, 35), stick(70, -70, 30), stick(0, -100, 30), stick(-70, -70, 30), stick(-100, 0, 40)}},
    {"Elastico", 5, 5, {stick(100, 0, 40), stick(70, -70, 40), stick(0, -100, 40), stick(-70, -70, 40), stick(-100, 0, 45)}},
    {"Reverse elastico", 5, 5, {stick(-100, 0, 40), stick(-70, -70, 40), stick(0, -100, 40), stick(70, -70, 40), stick(100, 0, 45)}},
    {"Drag back", 2, 1, {stick(0, -100, 180, hold(Button::L1) | hold(Button::R1), 1)}},
    {"Lane change right", 4, 1, {stick(100, 0, 160, hold(Button::L1))}},
    {"Lane change left", 4, 1, {stick(-100, 0, 160, hold(Button::L1))}},
    {"Heel to ball roll", 4, 2, {stick(0, 100, 60, hold(Button::L1)), stick(0, -100, 70, hold(Button::L1))}},
    {"Ball hop", 4, 1, {stick(0, 0, 90, hold(Button::L1) | hold(Button::R3))}},
    {"Stop and turn right", 4, 2, {stick(0, 100, 50), stick(100, 0, 70)}},
    {"Stop and turn left", 4, 2, {stick(0, 100, 50), stick(-100, 0, 70)}},
    {"Simple rainbow", 3, 3, {stick(0, -100, 50), stick(0, 100, 50), stick(0, 100, 50)}},
    {"Advanced rainbow", 5, 3, {stick(0, -100, 50), stick(0, 100, 90), stick(0, 100, 45)}},
    {"Sombrero", 5, 3, {stick(0, 100, 45), stick(0, 100, 45), stick(0, -100, 60)}},
    {"Ball roll flick right", 5, 2, {stick(-100, 0, 140), stick(0, 100, 55)}},
    {"Ball roll flick left", 5, 2, {stick(100, 0, 140), stick(0, 100, 55)}},
    {"Drag to heel right", 4, 2, {stick(0, -100, 60, hold(Button::L1)), stick(100, 0, 70, hold(Button::L1))}},
    {"Drag to heel left", 4, 2, {stick(0, -100, 60, hold(Button::L1)), stick(-100, 0, 70, hold(Button::L1))}},
    {"Spin right", 4, 8, {stick(0, 100, 35, hold(Button::L2) | hold(Button::R1)), stick(70, 70, 35, hold(Button::L2) | hold(Button::R1)), stick(100, 0, 35, hold(Button::L2) | hold(Button::R1)), stick(70, -70, 35, hold(Button::L2) | hold(Button::R1)), stick(0, -100, 35, hold(Button::L2) | hold(Button::R1)), stick(-70, -70, 35, hold(Button::L2) | hold(Button::R1)), stick(-100, 0, 35, hold(Button::L2) | hold(Button::R1)), stick(-70, 70, 35, hold(Button::L2) | hold(Button::R1))}},
    {"Spin left", 4, 8, {stick(0, 100, 35, hold(Button::L2) | hold(Button::R1)), stick(-70, 70, 35, hold(Button::L2) | hold(Button::R1)), stick(-100, 0, 35, hold(Button::L2) | hold(Button::R1)), stick(-70, -70, 35, hold(Button::L2) | hold(Button::R1)), stick(0, -100, 35, hold(Button::L2) | hold(Button::R1)), stick(70, -70, 35, hold(Button::L2) | hold(Button::R1)), stick(100, 0, 35, hold(Button::L2) | hold(Button::R1)), stick(70, 70, 35, hold(Button::L2) | hold(Button::R1))}},
    {"Turn and spin right", 5, 2, {stick(0, 100, 50), stick(100, 0, 65)}},
    {"Turn and spin left", 5, 2, {stick(0, 100, 50), stick(-100, 0, 65)}},
    {"Fake shot", 2, 2, {stick(0, 40, 50, hold(Button::Circle)), stick(0, 40, 50, hold(Button::Cross))}},
    {"Ball roll fake right", 5, 2, {stick(100, 0, 120), stick(-100, 0, 50)}},
    {"Ball roll fake left", 5, 2, {stick(-100, 0, 120), stick(100, 0, 50)}},
};

constexpr int kCatalogCount = static_cast<int>(sizeof(kSkills) / sizeof(kSkills[0]));
static_assert(kCatalogCount == 36);

const char* kDirectionNames[kSkillDirectionCount] = {"Up", "Right", "Down", "Left"};
const char* kSetNames[kSkillSetCount] = {"Dribble", "Spins", "5-star", "Lane"};

}  // namespace

const SkillDef& skillDefinition(uint8_t id) noexcept {
  if (id >= kCatalogCount) {
    return kSkills[0];
  }
  return kSkills[id];
}

const char* skillName(uint8_t id) noexcept {
  return skillDefinition(id).name;
}

uint8_t skillCount() noexcept {
  return static_cast<uint8_t>(kCatalogCount);
}

uint8_t skillIdFromName(const char* name, uint8_t fallback) noexcept {
  if (name == nullptr) {
    return fallback;
  }
  for (uint8_t index = 0; index < kCatalogCount; ++index) {
    if (std::strcmp(kSkills[index].name, name) == 0) {
      return index;
    }
  }
  return fallback;
}

const char* skillDirectionName(int direction) noexcept {
  if (direction < 0 || direction >= kSkillDirectionCount) {
    return "Up";
  }
  return kDirectionNames[direction];
}

const char* skillSetName(int set) noexcept {
  if (set < 0 || set >= kSkillSetCount) {
    return kSetNames[0];
  }
  return kSetNames[set];
}

}  // namespace fc27
