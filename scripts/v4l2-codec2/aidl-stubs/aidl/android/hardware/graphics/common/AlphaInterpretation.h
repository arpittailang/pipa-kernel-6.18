#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

enum class AlphaInterpretation : int32_t {
  COVERAGE = 0,
  MASK = 1,
};

}  // namespace aidl::android::hardware::graphics::common
