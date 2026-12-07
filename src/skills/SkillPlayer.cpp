#include "skills/SkillPlayer.hpp"

#include "skills/SkillCatalog.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fc27 {
namespace {

constexpr float kRearm = 0.32f;
constexpr float kFlick = 0.74f;
// A slow push must pass through. Only a flick that reaches the gate this fast plays a skill.
constexpr uint32_t kFlickWindowUs = 90000;

int cardinalDirection(float x, float y) noexcept {
  const float ax = std::fabs(x);
  const float ay = std::fabs(y);
  if (ay > ax * 1.55f) {
    return y >= 0.0f ? 0 : 2;
  }
  if (ax > ay * 1.55f) {
    return x >= 0.0f ? 1 : 3;
  }
  return -1;
}

}  // namespace

void SkillPlayer::begin(uint8_t skill, float faceX, float faceY) noexcept {
  const float faceMag = std::sqrt(faceX * faceX + faceY * faceY);
  if (faceMag > 0.40f) {
    facingX_ = faceX / faceMag;
    facingY_ = faceY / faceMag;
    lastFaceX_ = facingX_;
    lastFaceY_ = facingY_;
    hasFacing_ = true;
  } else if (hasFacing_) {
    facingX_ = lastFaceX_;
    facingY_ = lastFaceY_;
  } else {
    // No run yet. Keep the flick in stick space so right stays right.
    facingX_ = 0.0f;
    facingY_ = 1.0f;
  }
  rightX_ = facingY_;
  rightY_ = -facingX_;
  skill_ = skill;
  frame_ = 0;
  frameUs_ = 0;
  playing_ = true;
  armed_ = false;
}

void applyFrame(const SkillKeyframe& frame, float rightX, float rightY, float facingX, float facingY, float& outRx,
                float& outRy, float& outLx, float& outLy, uint32_t& buttons) noexcept {
  const float sampleX = static_cast<float>(frame.x) / 100.0f;
  const float sampleY = static_cast<float>(frame.y) / 100.0f;
  const float x = std::clamp(sampleX * rightX + sampleY * facingX, -1.0f, 1.0f);
  const float y = std::clamp(sampleX * rightY + sampleY * facingY, -1.0f, 1.0f);
  if (frame.stick == 0) {
    outRx = x;
    outRy = y;
  } else {
    outLx = x;
    outLy = y;
    outRx = 0.0f;
    outRy = 0.0f;
  }
  buttons |= frame.buttons;
}

void SkillPlayer::update(const SkillLoadout& loadout, float faceX, float faceY, float stickX, float stickY,
                         uint32_t dtUs, float& outRx, float& outRy, float& outLx, float& outLy, uint32_t& buttons,
                         char* status, std::size_t statusSize) noexcept {
  if (!loadout.enabled) {
    playing_ = false;
    armed_ = true;
    charging_ = false;
    chargeUs_ = 0;
    copyText(status, statusSize, "Skills off");
    return;
  }

  const float faceMag = std::sqrt(faceX * faceX + faceY * faceY);
  if (faceMag > 0.45f) {
    lastFaceX_ = faceX / faceMag;
    lastFaceY_ = faceY / faceMag;
    hasFacing_ = true;
  }

  const int set = std::clamp<int>(loadout.activeSet, 0, kSkillSetCount - 1);
  if (playing_) {
    const SkillDef& definition = skillDefinition(skill_);
    if (frame_ >= definition.frameCount) {
      playing_ = false;
    } else {
      const SkillKeyframe& frame = definition.frames[frame_];
      applyFrame(frame, rightX_, rightY_, facingX_, facingY_, outRx, outRy, outLx, outLy, buttons);
      frameUs_ += dtUs;
      if (frameUs_ >= static_cast<uint32_t>(frame.ms) * 1000u) {
        frameUs_ = 0;
        ++frame_;
        if (frame_ >= definition.frameCount) {
          playing_ = false;
        }
      }
      char text[64];
      std::snprintf(text, sizeof(text), "Playing %s", definition.name);
      copyText(status, statusSize, text);
      return;
    }
  }

  const float mag = std::sqrt(stickX * stickX + stickY * stickY);
  if (mag < kRearm) {
    armed_ = true;
    charging_ = false;
    chargeUs_ = 0;
  } else if (armed_) {
    if (!charging_) {
      charging_ = true;
      chargeUs_ = 0;
    } else {
      chargeUs_ += dtUs;
    }
  }
  if (armed_ && charging_ && chargeUs_ <= kFlickWindowUs && mag >= kFlick) {
    const int direction = cardinalDirection(stickX, stickY);
    if (direction >= 0) {
      const uint8_t skill = loadout.sets[set][direction];
      begin(skill, faceX, faceY);
      const SkillDef& definition = skillDefinition(skill_);
      if (definition.frameCount > 0) {
        applyFrame(definition.frames[0], rightX_, rightY_, facingX_, facingY_, outRx, outRy, outLx, outLy, buttons);
      }
      char text[64];
      std::snprintf(text, sizeof(text), "Playing %s", definition.name);
      copyText(status, statusSize, text);
      return;
    }
  }

  char text[64];
  std::snprintf(text, sizeof(text), "%s set ready", skillSetName(set));
  copyText(status, statusSize, text);
}

}  // namespace fc27
