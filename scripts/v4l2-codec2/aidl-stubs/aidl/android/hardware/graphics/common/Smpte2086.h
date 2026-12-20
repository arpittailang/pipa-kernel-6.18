#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <aidl/android/hardware/graphics/common/XyColor.h>

namespace aidl::android::hardware::graphics::common {

struct Smpte2086 final {
  XyColor primaryRed = {};
  XyColor primaryGreen = {};
  XyColor primaryBlue = {};
  XyColor whitePoint = {};
  float maxLuminance = 0.0f;
  float minLuminance = 0.0f;
};

}  // namespace aidl::android::hardware::graphics::common
