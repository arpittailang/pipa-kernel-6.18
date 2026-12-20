#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

struct HdrConversionCapability final {
  Hdr sourceType = {};
  Hdr outputType = {};
  bool addsLatency = false;
};

}  // namespace aidl::android::hardware::graphics::common
