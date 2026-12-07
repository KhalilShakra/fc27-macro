#pragma once

#include "core/Types.hpp"

namespace fc27 {

class RemapEngine {
 public:
  // `suppress` removes physical buttons (macro owns them).
  // `added` is the virtual buttons a macro is currently holding.
  // A foreign digital binding to L2/R2 drives that trigger to full.
  // The physical analog trigger is left alone unless it is suppressed.
  static void apply(const Profile& profile, uint32_t physical, uint32_t suppress, uint32_t added, float& l2,
                    float& r2, uint32_t& virtualButtons) noexcept;
};

}  // namespace fc27
