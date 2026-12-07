#include "remap/RemapEngine.hpp"

namespace fc27 {

void RemapEngine::apply(const Profile& profile, uint32_t physical, uint32_t suppress, uint32_t added, float& l2,
                        float& r2, uint32_t& virtualButtons) noexcept {
  virtualButtons = 0;
  bool foreignL2 = buttonDown(added, Button::L2);
  bool foreignR2 = buttonDown(added, Button::R2);

  for (uint8_t index = 0; index < kButtonCount; ++index) {
    if (!buttonDown(physical, index) || buttonDown(suppress, index)) {
      continue;
    }
    const uint8_t destination = profile.remap[index];
    if (destination >= kButtonCount) {
      continue;
    }
    setButton(virtualButtons, destination);
    if (destination == static_cast<uint8_t>(Button::L2) && index != static_cast<uint8_t>(Button::L2)) {
      foreignL2 = true;
    }
    if (destination == static_cast<uint8_t>(Button::R2) && index != static_cast<uint8_t>(Button::R2)) {
      foreignR2 = true;
    }
  }

  virtualButtons |= added;

  if (buttonDown(suppress, Button::L2) && !buttonDown(added, Button::L2)) {
    l2 = 0.0f;
  }
  if (buttonDown(suppress, Button::R2) && !buttonDown(added, Button::R2)) {
    r2 = 0.0f;
  }
  if (foreignL2) {
    l2 = 1.0f;
  }
  if (foreignR2) {
    r2 = 1.0f;
  }
  if (l2 >= 0.5f) {
    setButton(virtualButtons, Button::L2);
  }
  if (r2 >= 0.5f) {
    setButton(virtualButtons, Button::R2);
  }
}

}  // namespace fc27
