#pragma once

#include "core/Types.hpp"
#include "profile/ProfileStore.hpp"

#include <string>
#include <vector>

namespace fc27 {

class Studio {
 public:
  void draw(const ControllerState& state, Profile& profile, ProfileStore& store, bool& resetLayout,
            bool buildInitialLayout);

 private:
  void save(Profile& profile, ProfileStore& store);
  void load(Profile& profile, ProfileStore& store, const std::string& name);

  int selectedMacro_ = 0;
  uint8_t turboButton_ = static_cast<uint8_t>(Button::Cross);
  int turboOnMs_ = 40;
  int turboOffMs_ = 40;
  bool listReady_ = false;
  bool requestDelete_ = false;
  std::string selectedFile_;
  std::string message_;
  std::vector<std::string> files_;
};

}  // namespace fc27
