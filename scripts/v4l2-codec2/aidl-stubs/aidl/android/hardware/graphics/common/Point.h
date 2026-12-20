#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

struct Point final {
  int32_t x = 0;
  int32_t y = 0;
};

}  // namespace aidl::android::hardware::graphics::common
