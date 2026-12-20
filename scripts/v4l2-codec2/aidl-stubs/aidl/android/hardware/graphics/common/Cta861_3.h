#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

struct Cta861_3 final {
  float maxContentLightLevel = 0.0f;
  float maxFrameAverageLightLevel = 0.0f;
};

}  // namespace aidl::android::hardware::graphics::common
