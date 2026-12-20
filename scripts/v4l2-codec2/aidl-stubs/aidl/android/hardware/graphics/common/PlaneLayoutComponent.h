#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <aidl/android/hardware/graphics/common/ExtendableType.h>

namespace aidl::android::hardware::graphics::common {

struct PlaneLayoutComponent final {
  ExtendableType type = {};
  int64_t offsetInBits = 0;
  int64_t sizeInBits = 0;
};

}  // namespace aidl::android::hardware::graphics::common
