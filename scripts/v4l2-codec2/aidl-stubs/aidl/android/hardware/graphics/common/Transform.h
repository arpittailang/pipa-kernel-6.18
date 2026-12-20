#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

enum class Transform : int32_t {
  NONE = 0,
  FLIP_H = 1 << 0,
  FLIP_V = 1 << 1,
  ROT_90 = 1 << 2,
  ROT_180 = FLIP_H | FLIP_V,
  ROT_270 = FLIP_H | FLIP_V | ROT_90,
};

}  // namespace aidl::android::hardware::graphics::common
