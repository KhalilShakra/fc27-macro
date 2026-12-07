#include "macro/MacroEngine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace fc27 {

void MacroEngine::reset() noexcept {
  for (Runtime& runtime : runtime_) {
    stop(runtime);
    runtime.prevTrigger = 0;
    runtime.latched = 0;
  }
  lastFaceX_ = 0.0f;
  lastFaceY_ = 1.0f;
  hasFacing_ = 0;
}

void MacroEngine::stop(Runtime& runtime) noexcept {
  runtime.running = 0;
  runtime.step = 0;
  runtime.phase = 0;
  runtime.waitedUs = 0;
  std::memset(runtime.held, 0, sizeof(runtime.held));
}

void MacroEngine::arm(Runtime& runtime) noexcept {
  runtime.running = 1;
  runtime.step = 0;
  runtime.phase = 0;
  runtime.waitedUs = 0;
  std::memset(runtime.held, 0, sizeof(runtime.held));
  if (hasFacing_ != 0) {
    runtime.faceX = lastFaceX_;
    runtime.faceY = lastFaceY_;
  } else {
    runtime.faceX = 0.0f;
    runtime.faceY = 1.0f;
  }
  runtime.rightX = runtime.faceY;
  runtime.rightY = -runtime.faceX;
}

bool MacroEngine::advance(const MacroSlot& slot, Runtime& runtime, int& hops) noexcept {
  ++runtime.step;
  runtime.phase = 0;
  runtime.waitedUs = 0;
  if (runtime.step >= slot.stepCount) {
    if (slot.mode == MacroMode::OnPress) {
      stop(runtime);
      return false;
    }
    runtime.step = 0;
    runtime.running = 1;
  }
  ++hops;
  return runtime.running != 0 && hops < 32;
}

void MacroEngine::update(const Profile& profile, uint32_t physicalButtons, float faceX, float faceY, uint32_t dtUs,
                         uint32_t& added, uint32_t& suppress, float& outLx, float& outLy, float& outRx, float& outRy,
                         char* status, std::size_t statusSize) noexcept {
  added = 0;
  suppress = 0;
  if (dtUs > 5000) {
    dtUs = 5000;
  }

  const float faceMag = std::sqrt(faceX * faceX + faceY * faceY);
  if (faceMag > 0.40f) {
    lastFaceX_ = faceX / faceMag;
    lastFaceY_ = faceY / faceMag;
    hasFacing_ = 1;
  }

  int playing = -1;
  for (int index = 0; index < kMaxMacros; ++index) {
    const MacroSlot& slot = profile.macros[index];
    Runtime& runtime = runtime_[index];
    const bool triggerDown = buttonDown(physicalButtons, slot.trigger);
    const bool pressed = triggerDown && runtime.prevTrigger == 0;
    runtime.prevTrigger = triggerDown ? 1 : 0;

    if (!slot.enabled || slot.trigger >= kButtonCount || slot.stepCount == 0) {
      if (runtime.running != 0 || runtime.latched != 0) {
        stop(runtime);
        runtime.latched = 0;
      }
      continue;
    }

    if (slot.mode == MacroMode::WhileHeld) {
      if (!triggerDown) {
        if (runtime.running != 0) {
          stop(runtime);
        }
      } else if (runtime.running == 0) {
        arm(runtime);
      }
    } else if (slot.mode == MacroMode::Toggle) {
      if (pressed) {
        runtime.latched = runtime.latched == 0 ? 1 : 0;
        if (runtime.latched == 0) {
          stop(runtime);
        } else if (runtime.running == 0) {
          arm(runtime);
        }
      }
    } else if (pressed && runtime.running == 0) {
      arm(runtime);
    }

    uint32_t budget = dtUs;
    int hops = 0;
    while (runtime.running != 0 && hops < 32) {
      if (runtime.step >= slot.stepCount) {
        if (!advance(slot, runtime, hops)) {
          break;
        }
        continue;
      }

      const MacroStep& step = slot.steps[runtime.step];
      if (runtime.phase == 0) {
        if (step.button < kButtonCount) {
          if (step.op == MacroOp::Down || step.op == MacroOp::Pulse || step.op == MacroOp::Stick) {
            runtime.held[step.button] = 1;
          } else if (step.op == MacroOp::Up) {
            runtime.held[step.button] = 0;
          }
        }
        if (step.op == MacroOp::Down || step.op == MacroOp::Up) {
          if (!advance(slot, runtime, hops)) {
            break;
          }
          continue;
        }
        runtime.phase = 1;
        runtime.waitedUs = 0;
      }

      const uint32_t durationUs = static_cast<uint32_t>(step.durationMs) * 1000u;
      const uint32_t remaining = durationUs > runtime.waitedUs ? durationUs - runtime.waitedUs : 0u;
      if (budget < remaining) {
        runtime.waitedUs += budget;
        break;
      }
      budget -= remaining;
      runtime.waitedUs = durationUs;
      if ((step.op == MacroOp::Pulse || step.op == MacroOp::Stick) && step.button < kButtonCount) {
        runtime.held[step.button] = 0;
      }
      if (!advance(slot, runtime, hops)) {
        break;
      }
    }

    for (uint8_t button = 0; button < kButtonCount; ++button) {
      if (runtime.held[button] != 0) {
        setButton(added, button);
      }
    }
    if (slot.suppressTrigger && runtime.running != 0) {
      setButton(suppress, slot.trigger);
    }

    if (runtime.running != 0 && runtime.phase == 1 && runtime.step < slot.stepCount) {
      const MacroStep& step = slot.steps[runtime.step];
      if (step.op == MacroOp::Stick) {
        const float sampleX = static_cast<float>(step.stickX) / 100.0f;
        const float sampleY = static_cast<float>(step.stickY) / 100.0f;
        const float x = std::clamp(sampleX * runtime.rightX + sampleY * runtime.faceX, -1.0f, 1.0f);
        const float y = std::clamp(sampleX * runtime.rightY + sampleY * runtime.faceY, -1.0f, 1.0f);
        if (step.stick == 0) {
          outRx = x;
          outRy = y;
        } else {
          outLx = x;
          outLy = y;
        }
      }
      if (playing < 0) {
        playing = index;
      }
    } else if (runtime.running != 0 && playing < 0) {
      playing = index;
    }
  }

  if (playing >= 0) {
    char text[64];
    std::snprintf(text, sizeof(text), "Playing %s", profile.macros[playing].name);
    copyText(status, statusSize, text);
  } else {
    copyText(status, statusSize, "Macros idle");
  }
}

}  // namespace fc27
