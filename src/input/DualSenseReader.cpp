#include "input/DualSenseReader.hpp"

#include "math/AxisMap.hpp"

#include <cstddef>
#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

#include <hidsdi.h>
#include <hidpi.h>
#include <setupapi.h>

namespace fc27 {
namespace {

class DevInfoList {
 public:
  explicit DevInfoList(HDEVINFO handle) : handle_(handle) {}
  ~DevInfoList() {
    if (handle_ != INVALID_HANDLE_VALUE) {
      SetupDiDestroyDeviceInfoList(handle_);
    }
  }
  DevInfoList(const DevInfoList&) = delete;
  DevInfoList& operator=(const DevInfoList&) = delete;
  HDEVINFO get() const { return handle_; }

 private:
  HDEVINFO handle_;
};

bool pathHasDualSense(const wchar_t* path) {
  if (path == nullptr) {
    return false;
  }
  const wchar_t needle[] = L"vid_054c&pid_0ce6";
  constexpr size_t needleLength = sizeof(needle) / sizeof(wchar_t) - 1;
  for (const wchar_t* cursor = path; *cursor != L'\0'; ++cursor) {
    size_t index = 0;
    while (index < needleLength && cursor[index] != L'\0' &&
           std::towlower(cursor[index]) == needle[index]) {
      ++index;
    }
    if (index == needleLength) {
      return true;
    }
  }
  return false;
}

bool isGamepadInterface(HANDLE device, bool strict) {
  PHIDP_PREPARSED_DATA preparsed = nullptr;
  if (!HidD_GetPreparsedData(device, &preparsed)) {
    return false;
  }
  HIDP_CAPS caps{};
  const NTSTATUS status = HidP_GetCaps(preparsed, &caps);
  HidD_FreePreparsedData(preparsed);
  if (status != HIDP_STATUS_SUCCESS || caps.InputReportByteLength < 64) {
    return false;
  }
  if (!strict) {
    return true;
  }
  return caps.UsagePage == 0x01 && (caps.Usage == 0x05 || caps.Usage == 0x04);
}

HANDLE openHid(const wchar_t* path) {
  HANDLE handle = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
  if (handle == INVALID_HANDLE_VALUE) {
    handle = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                         FILE_FLAG_OVERLAPPED, nullptr);
  }
  return handle;
}

void setHat(uint32_t& buttons, uint8_t hat) noexcept {
  const bool up = hat == 0 || hat == 1 || hat == 7;
  const bool right = hat == 1 || hat == 2 || hat == 3;
  const bool down = hat == 3 || hat == 4 || hat == 5;
  const bool left = hat == 5 || hat == 6 || hat == 7;
  if (up) {
    setButton(buttons, Button::Up);
  }
  if (down) {
    setButton(buttons, Button::Down);
  }
  if (left) {
    setButton(buttons, Button::Left);
  }
  if (right) {
    setButton(buttons, Button::Right);
  }
}

}  // namespace

DualSenseReader::DualSenseReader() {
  event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
}

DualSenseReader::~DualSenseReader() {
  disconnect();
  if (event_ != nullptr) {
    CloseHandle(event_);
    event_ = nullptr;
  }
}

bool DualSenseReader::poll(PhysicalInput& input) {
  if (!connected_) {
    if (backoffMs_ > 0) {
      --backoffMs_;
      input.connected = false;
      return false;
    }
    if (!tryConnect()) {
      backoffMs_ = 500;
      input.connected = false;
      return false;
    }
  }

  if (syncReady_) {
    parse(syncBytes_, input);
    syncReady_ = false;
  } else {
    if (!pending_ && !startRead()) {
      disconnect();
      backoffMs_ = 500;
      input.connected = false;
      return false;
    }
    if (WaitForSingleObject(event_, 0) != WAIT_OBJECT_0) {
      input.connected = true;
      return false;
    }
    DWORD bytes = 0;
    if (!GetOverlappedResult(device_, &overlapped_, &bytes, FALSE)) {
      disconnect();
      backoffMs_ = 500;
      input.connected = false;
      return false;
    }
    pending_ = false;
    parse(bytes, input);
  }

  // Drain reports that are already queued so the virtual pad sees the newest sample.
  for (int extra = 0; extra < 16; ++extra) {
    if (!startRead()) {
      disconnect();
      backoffMs_ = 500;
      return true;
    }
    if (pending_) {
      break;
    }
    parse(syncBytes_, input);
    syncReady_ = false;
  }

  input.connected = connected_;
  return true;
}

bool DualSenseReader::tryConnect() {
  GUID guid{};
  HidD_GetHidGuid(&guid);
  DevInfoList devices(SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE));
  if (devices.get() == INVALID_HANDLE_VALUE) {
    copyText(status_, sizeof(status_), "HID enumeration failed");
    return false;
  }

  std::vector<std::wstring> paths;
  SP_DEVICE_INTERFACE_DATA interfaceData{};
  interfaceData.cbSize = sizeof(interfaceData);
  for (DWORD index = 0; SetupDiEnumDeviceInterfaces(devices.get(), nullptr, &guid, index, &interfaceData); ++index) {
    DWORD required = 0;
    SetupDiGetDeviceInterfaceDetailW(devices.get(), &interfaceData, nullptr, 0, &required, nullptr);
    if (required < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) {
      continue;
    }
    std::vector<std::byte> storage(required);
    auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.data());
    detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
    if (!SetupDiGetDeviceInterfaceDetailW(devices.get(), &interfaceData, detail, required, nullptr, nullptr)) {
      continue;
    }
    if (pathHasDualSense(detail->DevicePath)) {
      paths.emplace_back(detail->DevicePath);
    }
  }

  if (paths.empty()) {
    copyText(status_, sizeof(status_), "No DualSense (VID 054C PID 0CE6)");
    return false;
  }

  auto tryPaths = [&](bool strict) -> bool {
    for (const std::wstring& path : paths) {
      HANDLE handle = openHid(path.c_str());
      if (handle == INVALID_HANDLE_VALUE) {
        continue;
      }
      if (!isGamepadInterface(handle, strict)) {
        CloseHandle(handle);
        continue;
      }
      device_ = handle;
      HidD_FlushQueue(device_);
      HidD_SetNumInputBuffers(device_, 128);
      pending_ = false;
      syncReady_ = false;
      if (!startRead()) {
        CloseHandle(device_);
        device_ = INVALID_HANDLE_VALUE;
        continue;
      }
      connected_ = true;
      copyText(status_, sizeof(status_), "DualSense connected");
      return true;
    }
    return false;
  };

  if (tryPaths(true) || tryPaths(false)) {
    return true;
  }

  copyText(status_, sizeof(status_), "DualSense interface is busy or unsupported");
  return false;
}

void DualSenseReader::disconnect() noexcept {
  const bool wasConnected = connected_;
  if (device_ != INVALID_HANDLE_VALUE) {
    if (pending_) {
      CancelIoEx(device_, &overlapped_);
      DWORD ignored = 0;
      GetOverlappedResult(device_, &overlapped_, &ignored, TRUE);
      pending_ = false;
    }
    CloseHandle(device_);
    device_ = INVALID_HANDLE_VALUE;
  }
  connected_ = false;
  syncReady_ = false;
  if (wasConnected) {
    copyText(status_, sizeof(status_), "DualSense disconnected");
  }
}

bool DualSenseReader::startRead() noexcept {
  if (device_ == INVALID_HANDLE_VALUE || event_ == nullptr) {
    return false;
  }
  ResetEvent(event_);
  std::memset(&overlapped_, 0, sizeof(overlapped_));
  overlapped_.hEvent = event_;
  DWORD got = 0;
  if (ReadFile(device_, buffer_, sizeof(buffer_), &got, &overlapped_)) {
    pending_ = false;
    syncReady_ = true;
    syncBytes_ = got;
    return true;
  }
  if (GetLastError() == ERROR_IO_PENDING) {
    pending_ = true;
    syncReady_ = false;
    syncBytes_ = 0;
    return true;
  }
  return false;
}

void DualSenseReader::parse(DWORD size, PhysicalInput& input) const noexcept {
  if (size < 11) {
    return;
  }

  // USB report 0x01 stores axes at byte 1. Bluetooth report 0x31 stores them at byte 2.
  // Button bytes sit seven bytes after the first axis in both layouts.
  int axis = -1;
  if (buffer_[0] == 0x01) {
    axis = 1;
  } else if (buffer_[0] == 0x31 && size >= 12) {
    axis = 2;
  }
  if (axis < 0 || static_cast<DWORD>(axis + 9) >= size) {
    return;
  }

  const uint8_t* axes = buffer_ + axis;
  input.reportId = buffer_[0];
  input.sequence = axes[6];
  input.rawLx = axes[0];
  input.rawLy = axes[1];
  input.rawRx = axes[2];
  input.rawRy = axes[3];
  input.rawL2 = axes[4];
  input.rawR2 = axes[5];
  input.lx = fromRawAxisX(axes[0]);
  input.ly = fromRawAxisY(axes[1]);
  input.rx = fromRawAxisX(axes[2]);
  input.ry = fromRawAxisY(axes[3]);
  input.l2 = fromRawTrigger(axes[4]);
  input.r2 = fromRawTrigger(axes[5]);

  const uint8_t face = axes[7];
  const uint8_t shoulders = axes[8];
  const uint8_t system = axes[9];
  input.buttons = 0;
  setHat(input.buttons, static_cast<uint8_t>(face & 0x0F));
  if ((face & 0x10) != 0) {
    setButton(input.buttons, Button::Square);
  }
  if ((face & 0x20) != 0) {
    setButton(input.buttons, Button::Cross);
  }
  if ((face & 0x40) != 0) {
    setButton(input.buttons, Button::Circle);
  }
  if ((face & 0x80) != 0) {
    setButton(input.buttons, Button::Triangle);
  }
  if ((shoulders & 0x01) != 0) {
    setButton(input.buttons, Button::L1);
  }
  if ((shoulders & 0x02) != 0) {
    setButton(input.buttons, Button::R1);
  }
  if ((shoulders & 0x04) != 0) {
    setButton(input.buttons, Button::L2);
  }
  if ((shoulders & 0x08) != 0) {
    setButton(input.buttons, Button::R2);
  }
  if ((shoulders & 0x10) != 0) {
    setButton(input.buttons, Button::Create);
  }
  if ((shoulders & 0x20) != 0) {
    setButton(input.buttons, Button::Options);
  }
  if ((shoulders & 0x40) != 0) {
    setButton(input.buttons, Button::L3);
  }
  if ((shoulders & 0x80) != 0) {
    setButton(input.buttons, Button::R3);
  }
  if ((system & 0x01) != 0) {
    setButton(input.buttons, Button::Ps);
  }
  if ((system & 0x02) != 0) {
    setButton(input.buttons, Button::Touchpad);
  }
  if ((system & 0x04) != 0) {
    setButton(input.buttons, Button::Mute);
  }
  input.connected = true;
}

}  // namespace fc27
