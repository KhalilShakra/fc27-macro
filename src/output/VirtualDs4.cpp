#include "output/VirtualDs4.hpp"

#include "core/Types.hpp"
#include "math/AxisMap.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#pragma warning(push)
#pragma warning(disable : 4828)
#include <ViGEm/Client.h>
#pragma warning(pop)

namespace fc27 {
namespace {

const char* describe(VIGEM_ERROR error) noexcept {
  switch (error) {
    case VIGEM_ERROR_BUS_NOT_FOUND:
      return "ViGEmBus is not installed";
    case VIGEM_ERROR_BUS_ACCESS_FAILED:
      return "ViGEmBus access was denied";
    case VIGEM_ERROR_BUS_VERSION_MISMATCH:
      return "ViGEmBus version mismatch";
    case VIGEM_ERROR_NO_FREE_SLOT:
      return "ViGEm has no free device slot";
    case VIGEM_ERROR_ALREADY_CONNECTED:
      return "Virtual DualShock 4 ready";
    default:
      return "ViGEm could not create a DS4";
  }
}

void writeButtons(DS4_REPORT& report, uint32_t buttons) noexcept {
  USHORT bits = 0;
  const auto add = [&](Button button, DS4_BUTTONS flag) {
    if (buttonDown(buttons, button)) {
      bits = static_cast<USHORT>(bits | static_cast<USHORT>(flag));
    }
  };
  add(Button::Square, DS4_BUTTON_SQUARE);
  add(Button::Cross, DS4_BUTTON_CROSS);
  add(Button::Circle, DS4_BUTTON_CIRCLE);
  add(Button::Triangle, DS4_BUTTON_TRIANGLE);
  add(Button::L1, DS4_BUTTON_SHOULDER_LEFT);
  add(Button::R1, DS4_BUTTON_SHOULDER_RIGHT);
  add(Button::L2, DS4_BUTTON_TRIGGER_LEFT);
  add(Button::R2, DS4_BUTTON_TRIGGER_RIGHT);
  add(Button::L3, DS4_BUTTON_THUMB_LEFT);
  add(Button::R3, DS4_BUTTON_THUMB_RIGHT);
  add(Button::Create, DS4_BUTTON_SHARE);
  add(Button::Options, DS4_BUTTON_OPTIONS);
  report.wButtons = bits;
  report.bSpecial = 0;
  if (buttonDown(buttons, Button::Ps)) {
    report.bSpecial = static_cast<BYTE>(report.bSpecial | DS4_SPECIAL_BUTTON_PS);
  }
  if (buttonDown(buttons, Button::Touchpad)) {
    report.bSpecial = static_cast<BYTE>(report.bSpecial | DS4_SPECIAL_BUTTON_TOUCHPAD);
  }

  const bool up = buttonDown(buttons, Button::Up);
  const bool down = buttonDown(buttons, Button::Down);
  const bool left = buttonDown(buttons, Button::Left);
  const bool right = buttonDown(buttons, Button::Right);
  DS4_DPAD_DIRECTIONS direction = DS4_BUTTON_DPAD_NONE;
  if (up && !down && right && !left) {
    direction = DS4_BUTTON_DPAD_NORTHEAST;
  } else if (up && !down && left && !right) {
    direction = DS4_BUTTON_DPAD_NORTHWEST;
  } else if (down && !up && right && !left) {
    direction = DS4_BUTTON_DPAD_SOUTHEAST;
  } else if (down && !up && left && !right) {
    direction = DS4_BUTTON_DPAD_SOUTHWEST;
  } else if (up && !down) {
    direction = DS4_BUTTON_DPAD_NORTH;
  } else if (down && !up) {
    direction = DS4_BUTTON_DPAD_SOUTH;
  } else if (left && !right) {
    direction = DS4_BUTTON_DPAD_WEST;
  } else if (right && !left) {
    direction = DS4_BUTTON_DPAD_EAST;
  }
  DS4_SET_DPAD(&report, direction);
}

}  // namespace

VirtualDs4::VirtualDs4() = default;

VirtualDs4::~VirtualDs4() {
  auto* client = static_cast<PVIGEM_CLIENT>(client_);
  auto* target = static_cast<PVIGEM_TARGET>(target_);
  if (client != nullptr && target != nullptr && connected_) {
    DS4_REPORT report;
    DS4_REPORT_INIT(&report);
    vigem_target_ds4_update(client, target, report);
    vigem_target_remove(client, target);
  }
  releaseTarget();
  if (client != nullptr) {
    vigem_disconnect(client);
    vigem_free(client);
    client_ = nullptr;
  }
}

void VirtualDs4::releaseTarget() noexcept {
  if (target_ != nullptr) {
    vigem_target_free(static_cast<PVIGEM_TARGET>(target_));
    target_ = nullptr;
  }
  connected_ = false;
}

bool VirtualDs4::tryConnect() noexcept {
  if (client_ == nullptr) {
    client_ = vigem_alloc();
    if (client_ == nullptr) {
      copyText(status_, sizeof(status_), "ViGEm client allocation failed");
      return false;
    }
    const VIGEM_ERROR connected = vigem_connect(static_cast<PVIGEM_CLIENT>(client_));
    if (!VIGEM_SUCCESS(connected)) {
      copyText(status_, sizeof(status_), describe(connected));
      vigem_free(static_cast<PVIGEM_CLIENT>(client_));
      client_ = nullptr;
      return false;
    }
  }

  if (target_ == nullptr) {
    target_ = vigem_target_ds4_alloc();
    if (target_ == nullptr) {
      copyText(status_, sizeof(status_), "Virtual DS4 allocation failed");
      return false;
    }
  }

  const VIGEM_ERROR added = vigem_target_add(static_cast<PVIGEM_CLIENT>(client_), static_cast<PVIGEM_TARGET>(target_));
  if (!VIGEM_SUCCESS(added) && added != VIGEM_ERROR_ALREADY_CONNECTED) {
    copyText(status_, sizeof(status_), describe(added));
    releaseTarget();
    return false;
  }

  connected_ = true;
  copyText(status_, sizeof(status_), "Virtual DualShock 4 ready");
  return true;
}

void VirtualDs4::submit(float lx, float ly, float rx, float ry, float l2, float r2, uint32_t buttons) noexcept {
  if (!connected_) {
    if (cooldownMs_ > 0) {
      --cooldownMs_;
      return;
    }
    if (!tryConnect()) {
      cooldownMs_ = 1000;
      return;
    }
  }

  DS4_REPORT report;
  DS4_REPORT_INIT(&report);
  report.bThumbLX = toDs4Axis(lx);
  report.bThumbLY = toDs4AxisY(ly);
  report.bThumbRX = toDs4Axis(rx);
  report.bThumbRY = toDs4AxisY(ry);
  report.bTriggerL = toDs4Trigger(l2);
  report.bTriggerR = toDs4Trigger(r2);
  writeButtons(report, buttons);

  const VIGEM_ERROR updated =
      vigem_target_ds4_update(static_cast<PVIGEM_CLIENT>(client_), static_cast<PVIGEM_TARGET>(target_), report);
  if (!VIGEM_SUCCESS(updated)) {
    copyText(status_, sizeof(status_), describe(updated));
    auto* client = static_cast<PVIGEM_CLIENT>(client_);
    auto* target = static_cast<PVIGEM_TARGET>(target_);
    if (client != nullptr && target != nullptr) {
      vigem_target_remove(client, target);
    }
    releaseTarget();
    cooldownMs_ = 1000;
  }
}

}  // namespace fc27
