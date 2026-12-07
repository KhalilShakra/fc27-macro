#pragma once

#include <cstdint>

namespace fc27 {

class VirtualDs4 {
 public:
  VirtualDs4();
  ~VirtualDs4();

  VirtualDs4(const VirtualDs4&) = delete;
  VirtualDs4& operator=(const VirtualDs4&) = delete;

  void submit(float lx, float ly, float rx, float ry, float l2, float r2, uint32_t buttons) noexcept;
  bool connected() const noexcept { return connected_; }
  const char* status() const noexcept { return status_; }

 private:
  bool tryConnect() noexcept;
  void releaseTarget() noexcept;

  void* client_ = nullptr;
  void* target_ = nullptr;
  bool connected_ = false;
  int cooldownMs_ = 0;
  char status_[96] = "Virtual DS4 idle";
};

}  // namespace fc27
