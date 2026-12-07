#pragma once

#include "core/Seqlock.hpp"
#include "core/Types.hpp"

#include <thread>

namespace fc27 {

class IoWorker {
 public:
  IoWorker();
  ~IoWorker();

  IoWorker(const IoWorker&) = delete;
  IoWorker& operator=(const IoWorker&) = delete;

  void publishProfile(const Profile& profile) noexcept;
  ControllerState telemetry() const noexcept;

 private:
  void threadMain(std::stop_token stop) noexcept;

  Seqlock<Profile> profiles_{makeDefaultProfile()};
  Seqlock<ControllerState> telemetry_{};
  std::jthread thread_;
};

}  // namespace fc27
