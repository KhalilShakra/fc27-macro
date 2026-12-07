#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace fc27 {

inline constexpr int kMaxMacros = 8;
inline constexpr int kMaxMacroSteps = 24;
inline constexpr uint8_t kButtonNone = 255;

enum class Button : uint8_t {
  Square = 0,
  Cross,
  Circle,
  Triangle,
  L1,
  R1,
  L2,
  R2,
  L3,
  R3,
  Up,
  Down,
  Left,
  Right,
  Create,
  Options,
  Touchpad,
  Ps,
  Mute,
  Count
};

inline constexpr int kButtonCount = static_cast<int>(Button::Count);

inline constexpr const char* kButtonNames[kButtonCount] = {
    "Square",    "Cross",     "Circle",   "Triangle", "L1",       "R1",    "L2",
    "R2",        "L3",        "R3",       "D-Pad Up", "D-Pad Down", "D-Pad Left",
    "D-Pad Right", "Create",  "Options",  "Touchpad", "PS",       "Mute"};

enum class CurveType : uint8_t { Power = 0, Dynamic = 1 };

enum class MacroOp : uint8_t { Wait = 0, Down = 1, Up = 2, Pulse = 3, Stick = 4 };

enum class MacroMode : uint8_t { WhileHeld = 0, Toggle = 1, OnPress = 2 };

inline constexpr const char* kMacroOpNames[] = {"Pause", "Hold", "Release", "Tap", "Stick"};
inline constexpr const char* kMacroModeNames[] = {"While held", "Toggle", "On press"};

struct StickSettings {
  float innerDeadzone = 0.05f;
  float outerDeadzone = 1.0f;
  float axialDeadzone = 0.0f;
  float antiDeadzone = 0.0f;
  float sensitivity = 1.0f;
  float curve = 1.0f;
  CurveType curveType = CurveType::Power;
  bool invertX = false;
  bool invertY = false;
};

struct TriggerSettings {
  float deadzone = 0.0f;
  float antiDeadzone = 0.0f;
  float curve = 1.0f;
  float range = 1.0f;
};

struct MacroStep {
  MacroOp op = MacroOp::Pulse;
  uint8_t button = static_cast<uint8_t>(Button::Cross);
  uint16_t durationMs = 40;
  // Stick steps are player-facing: +X is the player's right, +Y is forward.
  int8_t stickX = 0;
  int8_t stickY = 0;
  uint8_t stick = 0;
};

struct MacroSlot {
  char name[32] = "Macro";
  uint8_t trigger = static_cast<uint8_t>(Button::R1);
  MacroMode mode = MacroMode::WhileHeld;
  uint8_t stepCount = 0;
  bool enabled = false;
  bool suppressTrigger = true;
  MacroStep steps[kMaxMacroSteps]{};
};

inline constexpr int kSkillDirectionCount = 4;
inline constexpr int kSkillSetCount = 4;

// Directions are up, right, down, left. Values match SkillId in the catalog.
struct SkillLoadout {
  bool enabled = true;
  uint8_t activeSet = 0;
  uint8_t sets[kSkillSetCount][kSkillDirectionCount]{};
};

struct Profile {
  uint32_t version = 1;
  char name[48] = "Default";
  bool outputEnabled = true;
  bool swapSticks = false;
  StickSettings left{};
  StickSettings right{};
  TriggerSettings l2{};
  TriggerSettings r2{};
  uint8_t remap[kButtonCount]{};
  MacroSlot macros[kMaxMacros]{};
  SkillLoadout skills{};
};

struct PhysicalInput {
  bool connected = false;
  uint8_t reportId = 0;
  uint8_t sequence = 0;
  uint8_t rawLx = 128;
  uint8_t rawLy = 128;
  uint8_t rawRx = 128;
  uint8_t rawRy = 128;
  uint8_t rawL2 = 0;
  uint8_t rawR2 = 0;
  float lx = 0.0f;
  float ly = 0.0f;
  float rx = 0.0f;
  float ry = 0.0f;
  float l2 = 0.0f;
  float r2 = 0.0f;
  uint32_t buttons = 0;
};

struct ControllerState {
  bool physicalConnected = false;
  bool virtualConnected = false;
  bool outputEnabled = true;
  uint8_t reportId = 0;
  uint8_t sequence = 0;
  uint32_t packetSequence = 0;
  uint64_t ticks = 0;
  uint64_t overruns = 0;
  double loopHz = 0.0;
  double inputHz = 0.0;
  double tickMicros = 0.0;
  double reportAgeMicros = 0.0;

  uint8_t rawLx = 128;
  uint8_t rawLy = 128;
  uint8_t rawRx = 128;
  uint8_t rawRy = 128;
  uint8_t rawL2 = 0;
  uint8_t rawR2 = 0;

  float physLx = 0.0f;
  float physLy = 0.0f;
  float physRx = 0.0f;
  float physRy = 0.0f;
  float physL2 = 0.0f;
  float physR2 = 0.0f;
  uint32_t physButtons = 0;

  float outLx = 0.0f;
  float outLy = 0.0f;
  float outRx = 0.0f;
  float outRy = 0.0f;
  float outL2 = 0.0f;
  float outR2 = 0.0f;
  uint32_t outButtons = 0;
  uint8_t outLxByte = 128;
  uint8_t outLyByte = 128;
  uint8_t outRxByte = 128;
  uint8_t outRyByte = 128;
  uint8_t outL2Byte = 0;
  uint8_t outR2Byte = 0;

  char physicalStatus[96] = "DualSense not found";
  char virtualStatus[96] = "Virtual DS4 idle";
  char skillStatus[64] = "Skills off";
  char macroStatus[64] = "Macros idle";
};

static_assert(std::is_trivially_copyable_v<Profile>);
static_assert(std::is_trivially_copyable_v<ControllerState>);
static_assert(kButtonCount <= 32);

inline bool buttonDown(uint32_t mask, Button button) noexcept {
  return (mask & (1u << static_cast<uint32_t>(button))) != 0u;
}

inline bool buttonDown(uint32_t mask, uint8_t button) noexcept {
  if (button >= kButtonCount) {
    return false;
  }
  return (mask & (1u << button)) != 0u;
}

inline void setButton(uint32_t& mask, Button button) noexcept {
  mask |= 1u << static_cast<uint32_t>(button);
}

inline void setButton(uint32_t& mask, uint8_t button) noexcept {
  if (button < kButtonCount) {
    mask |= 1u << button;
  }
}

inline Profile makeDefaultProfile() noexcept {
  Profile profile{};
  std::snprintf(profile.name, sizeof(profile.name), "Match");

  // Left stick follows the thumb. Full speed arrives just before the shell.
  profile.left.curveType = CurveType::Power;
  profile.left.curve = 0.90f;
  profile.left.innerDeadzone = 0.05f;
  profile.left.outerDeadzone = 0.96f;
  profile.left.axialDeadzone = 0.0f;
  profile.left.antiDeadzone = 0.0f;
  profile.left.sensitivity = 1.0f;

  // Right stick is linear, so aim and flicks point where the thumb points.
  profile.right.curveType = CurveType::Power;
  profile.right.curve = 1.0f;
  profile.right.innerDeadzone = 0.06f;
  profile.right.outerDeadzone = 1.0f;
  profile.right.axialDeadzone = 0.0f;
  profile.right.antiDeadzone = 0.0f;
  profile.right.sensitivity = 1.0f;

  // R2 sprint comes on from a light squeeze and still has a jog band. L2 stays a soft jockey.
  profile.r2.deadzone = 0.02f;
  profile.r2.antiDeadzone = 0.10f;
  profile.r2.curve = 0.75f;
  profile.r2.range = 1.0f;
  profile.l2.deadzone = 0.04f;
  profile.l2.antiDeadzone = 0.0f;
  profile.l2.curve = 1.20f;
  profile.l2.range = 1.0f;

  for (int i = 0; i < kButtonCount; ++i) {
    profile.remap[i] = static_cast<uint8_t>(i);
  }
  profile.remap[static_cast<int>(Button::Mute)] = kButtonNone;
  for (int i = 0; i < kMaxMacros; ++i) {
    std::snprintf(profile.macros[i].name, sizeof(profile.macros[i].name), "Macro %d", i + 1);
    profile.macros[i].trigger = static_cast<uint8_t>(Button::R1);
    profile.macros[i].mode = MacroMode::WhileHeld;
    profile.macros[i].suppressTrigger = true;
    profile.macros[i].enabled = false;
    profile.macros[i].stepCount = 0;
  }

  // Up, right, down, left. Ids match the skill catalog.
  const uint8_t defaults[kSkillSetCount][kSkillDirectionCount] = {
      {8, 0, 15, 1},
      {9, 4, 10, 5},
      {13, 25, 14, 26},
      {16, 20, 17, 21},
  };
  for (int set = 0; set < kSkillSetCount; ++set) {
    for (int direction = 0; direction < kSkillDirectionCount; ++direction) {
      profile.skills.sets[set][direction] = defaults[set][direction];
    }
  }
  return profile;
}

inline PhysicalInput neutralInput() noexcept {
  return PhysicalInput{};
}

inline void copyText(char* destination, std::size_t size, const char* text) noexcept {
  if (destination == nullptr || size == 0) {
    return;
  }
  if (text == nullptr) {
    destination[0] = '\0';
    return;
  }
  std::snprintf(destination, size, "%s", text);
}

}  // namespace fc27
