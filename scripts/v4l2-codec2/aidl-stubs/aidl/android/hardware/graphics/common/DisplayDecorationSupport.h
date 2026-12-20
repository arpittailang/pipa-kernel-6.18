#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <aidl/android/hardware/graphics/common/AlphaInterpretation.h>
#include <aidl/android/hardware/graphics/common/PixelFormat.h>

namespace aidl::android::hardware::graphics::common {

struct DisplayDecorationSupport final {
  PixelFormat format = {};
  AlphaInterpretation alphaInterpretation = {};
};

}  // namespace aidl::android::hardware::graphics::common
