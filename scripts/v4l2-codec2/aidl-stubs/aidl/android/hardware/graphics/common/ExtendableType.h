#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

struct ExtendableType final {
  std::string name = {};
  int64_t value = 0;
};

}  // namespace aidl::android::hardware::graphics::common
