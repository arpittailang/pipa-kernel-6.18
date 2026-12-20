#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

enum class Compression : int64_t {
  NONE = 0,
  DISPLAY_STREAM_COMPRESSION = 1,
};

}  // namespace aidl::android::hardware::graphics::common
