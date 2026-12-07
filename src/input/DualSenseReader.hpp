#pragma once

#include "core/Types.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace fc27 {

// Reads Sony DualSense HID input reports (USB 0x01, and Bluetooth 0x31 when
// Windows exposes the same VID/PID). Enumeration allocates; the connected
// poll path only uses the overlapped buffer already owned by this object.
class DualSenseReader {
 public:
  DualSenseReader();
  ~DualSenseReader();

  DualSenseReader(const DualSenseReader&) = delete;
  DualSenseReader& operator=(const DualSenseReader&) = delete;

  // Leaves `input` unchanged when no new report is waiting.
  // Returns true when a report was parsed.
  bool poll(PhysicalInput& input);

  bool connected() const noexcept { return connected_; }
  const char* status() const noexcept { return status_; }

 private:
  bool tryConnect();
  void disconnect() noexcept;
  bool startRead() noexcept;
  void parse(DWORD size, PhysicalInput& input) const noexcept;

  HANDLE device_ = INVALID_HANDLE_VALUE;
  HANDLE event_ = nullptr;
  OVERLAPPED overlapped_{};
  uint8_t buffer_[128]{};
  bool pending_ = false;
  bool connected_ = false;
  bool syncReady_ = false;
  DWORD syncBytes_ = 0;
  int backoffMs_ = 0;
  char status_[96] = "DualSense not found";
};

}  // namespace fc27
