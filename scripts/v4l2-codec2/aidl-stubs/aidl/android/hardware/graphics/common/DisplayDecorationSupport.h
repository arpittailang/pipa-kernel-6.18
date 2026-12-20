#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::common {

struct DisplayDecorationSupport final {
  PixelFormat format = {};
  AlphaInterpretation alphaInterpretation = {};
};

}  // namespace aidl::android::hardware::graphics::common
